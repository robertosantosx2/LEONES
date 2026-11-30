#!/usr/bin/env python3
"""Metadata-only Hugging Face Safetensors header preflight using HTTP Range.

Only config.json, model.safetensors.index.json, the first 8 bytes of each
shard, and each shard's JSON header are transferred. Weight payload ranges are
never requested. Sparse local files let the existing metadata auditor validate
the real index/shard relationship and all declared tensor offsets.
"""
from __future__ import annotations

import argparse
import hashlib
import json
import re
import struct
import sys
import tempfile
import urllib.error
import urllib.parse
import urllib.request
from collections import Counter
from pathlib import Path
from typing import Callable

TOOLS = Path(__file__).resolve().parent
sys.path.insert(0, str(TOOLS))
from safetensors_metadata_audit import MetadataError, expected_qwen3_shapes, inspect_model  # noqa: E402
from asmbin_stream_tokenizer import write_tokenizer_section  # noqa: E402

MAX_HEADER_BYTES = 64 * 1024 * 1024
USER_AGENT = "llm-asm-qwen3-metadata-preflight/1.0"


class RemotePreflightError(RuntimeError):
    """The remote model metadata or HTTP range behavior is not safe to audit."""


def sha256_bytes(data: bytes) -> str:
    return hashlib.sha256(data).hexdigest()


def fetch_bytes(url: str, *, timeout: int = 45) -> bytes:
    request = urllib.request.Request(
        url, headers={"User-Agent": USER_AGENT, "Accept-Encoding": "identity"}
    )
    with urllib.request.urlopen(request, timeout=timeout) as response:
        if response.status != 200:
            raise RemotePreflightError(f"GET {url} returned HTTP {response.status}")
        return response.read()


def fetch_range(url: str, start: int, end: int, *, timeout: int = 45) -> tuple[bytes, int]:
    if start < 0 or end < start:
        raise RemotePreflightError("invalid HTTP byte range")
    request = urllib.request.Request(
        url,
        headers={
            "User-Agent": USER_AGENT,
            "Accept-Encoding": "identity",
            "Range": f"bytes={start}-{end}",
        },
    )
    with urllib.request.urlopen(request, timeout=timeout) as response:
        if response.status != 206:
            raise RemotePreflightError(
                f"server did not honor Range bytes={start}-{end} "
                f"(HTTP {response.status}); refusing a possible full-shard download"
            )
        content_range = response.headers.get("Content-Range", "")
        match = re.fullmatch(r"bytes (\d+)-(\d+)/(\d+)", content_range.strip())
        if not match:
            raise RemotePreflightError(f"invalid Content-Range header: {content_range!r}")
        actual_start, actual_end, total_size = map(int, match.groups())
        if (actual_start, actual_end) != (start, end) or total_size <= end:
            raise RemotePreflightError(
                f"unexpected Content-Range {content_range!r} for bytes={start}-{end}"
            )
        data = response.read(end - start + 1)
        if len(data) != end - start + 1:
            raise RemotePreflightError(
                f"short range response: got {len(data)}, expected {end - start + 1}"
            )
        return data, total_size


def write_sparse_shard(
    destination: Path,
    url: str,
    range_fetcher: Callable[[str, int, int], tuple[bytes, int]] = fetch_range,
) -> dict[str, int | str]:
    prefix, total_size = range_fetcher(url, 0, 7)
    if len(prefix) != 8:
        raise RemotePreflightError("Safetensors shard prefix must be exactly 8 bytes")
    header_size = struct.unpack("<Q", prefix)[0]
    if header_size <= 0 or header_size > MAX_HEADER_BYTES:
        raise RemotePreflightError(f"unreasonable Safetensors header length: {header_size}")
    if 8 + header_size > total_size:
        raise RemotePreflightError("Safetensors header extends beyond shard size")
    header, second_total = range_fetcher(url, 8, 7 + header_size)
    if second_total != total_size or len(header) != header_size:
        raise RemotePreflightError("shard size changed between header range requests")
    try:
        parsed = json.loads(header)
    except (UnicodeDecodeError, json.JSONDecodeError) as exc:
        raise RemotePreflightError(f"invalid Safetensors JSON header: {exc}") from exc
    if not isinstance(parsed, dict):
        raise RemotePreflightError("Safetensors header must be a JSON object")

    destination.parent.mkdir(parents=True, exist_ok=True)
    with destination.open("wb") as target:
        target.write(prefix)
        target.write(header)
        target.truncate(total_size)
    return {
        "file": destination.name,
        "size_bytes": total_size,
        "header_bytes": 8 + header_size,
        "header_sha256": sha256_bytes(prefix + header),
        "tensor_count": sum(1 for name in parsed if name != "__metadata__"),
        "dtype_counts": dict(sorted(Counter(
            item.get("dtype", "UNKNOWN")
            for name, item in parsed.items()
            if name != "__metadata__" and isinstance(item, dict)
        ).items())),
    }



def validate_lm_head_inventory(config: dict, weight_map: dict[str, str]) -> bool:
    """Require explicit tying metadata and a separate head for untied models."""
    tied = config.get("tie_word_embeddings")
    if not isinstance(tied, bool):
        raise RemotePreflightError("config must declare tie_word_embeddings as a boolean")
    present = "lm_head.weight" in weight_map
    if not tied and not present:
        raise RemotePreflightError(
            "tie_word_embeddings=false requires an independent lm_head.weight tensor"
        )
    return present


def audit_repository(repo_id: str = "Qwen/Qwen3-4B", revision: str | None = None) -> dict:
    api_url = f"https://huggingface.co/api/models/{urllib.parse.quote(repo_id, safe='/')}"
    api = json.loads(fetch_bytes(api_url))
    resolved_revision = revision or api.get("sha")
    if not isinstance(resolved_revision, str) or not re.fullmatch(r"[0-9a-f]{40}", resolved_revision):
        raise RemotePreflightError("Hugging Face API did not provide a full 40-character revision SHA")

    base = (
        f"https://huggingface.co/{urllib.parse.quote(repo_id, safe='/')}"
        f"/resolve/{resolved_revision}/"
    )
    config_bytes = fetch_bytes(base + "config.json")
    index_bytes = fetch_bytes(base + "model.safetensors.index.json")
    tokenizer_bytes = fetch_bytes(base + "tokenizer.json")
    try:
        config = json.loads(config_bytes)
        index = json.loads(index_bytes)
    except (UnicodeDecodeError, json.JSONDecodeError) as exc:
        raise RemotePreflightError(f"invalid config/index JSON: {exc}") from exc

    weight_map = index.get("weight_map") if isinstance(index, dict) else None
    if not isinstance(weight_map, dict) or not weight_map:
        raise RemotePreflightError("Safetensors index has no non-empty weight_map")
    if any(not isinstance(name, str) or not isinstance(shard, str) for name, shard in weight_map.items()):
        raise RemotePreflightError("index weight_map must map tensor names to shard paths")
    shard_names = sorted(set(weight_map.values()))
    if not 1 <= len(shard_names) <= 64:
        raise RemotePreflightError(f"unexpected shard count: {len(shard_names)}")
    if any(
        not isinstance(name, str) or Path(name).name != name or name in ("", ".", "..")
        for name in shard_names
    ):
        raise RemotePreflightError("index contains an unsafe shard path")

    with tempfile.TemporaryDirectory(prefix="qwen3-hf-header-preflight-") as tmp:
        root = Path(tmp)
        (root / "config.json").write_bytes(config_bytes)
        (root / "model.safetensors.index.json").write_bytes(index_bytes)
        tokenizer_path = root / "tokenizer.json"
        tokenizer_path.write_bytes(tokenizer_bytes)
        shard_reports = []
        downloaded_header_bytes = 0
        for name in shard_names:
            url = base + urllib.parse.quote(name, safe="/")
            report = write_sparse_shard(root / name, url)
            downloaded_header_bytes += int(report["header_bytes"])
            shard_reports.append(report)

        try:
            audit = inspect_model(root)
        except (MetadataError, OSError) as exc:
            raise RemotePreflightError(f"local metadata audit rejected remote headers: {exc}") from exc

        shape_audit = audit["shape_audit"]
        if audit["model_type"] != "qwen3":
            raise RemotePreflightError(f"expected model_type=qwen3, got {audit['model_type']!r}")
        lm_head_present = validate_lm_head_inventory(config, weight_map)
        if not shape_audit["checked"] or shape_audit["missing"] or shape_audit["mismatches"]:
            raise RemotePreflightError(
                f"Qwen3 shape audit failed: missing={shape_audit['missing'][:5]}, "
                f"mismatches={shape_audit['mismatches'][:5]}"
            )
        qconfig = dict(config)
        qconfig["_tensor_names"] = sorted(weight_map)
        expected_shapes, config_warnings = expected_qwen3_shapes(qconfig)
        if config_warnings or set(expected_shapes) != set(weight_map):
            raise RemotePreflightError(
                f"tensor inventory differs from Qwen3 architecture: "
                f"warnings={config_warnings}, expected={len(expected_shapes)}, actual={len(weight_map)}"
            )
        with tempfile.TemporaryFile(mode="w+b") as tokenizer_stream:
            tokenizer_stream.write(b"\x00" * 128)
            tokenizer_report = write_tokenizer_section(
                tokenizer_stream, tokenizer_path, int(config["vocab_size"]), max_probe_limit=1024
            )
        dtype_counts = Counter()
        for shard in shard_reports:
            dtype_counts.update(shard["dtype_counts"])
        if config.get("torch_dtype") == "bfloat16" and set(dtype_counts) != {"BF16"}:
            raise RemotePreflightError(f"expected BF16 tensor payloads, got {dict(dtype_counts)}")
        metadata_total = index.get("metadata", {}).get("total_size")
        if metadata_total is not None and int(metadata_total) != audit["tensor_payload_bytes"]:
            raise RemotePreflightError(
                f"index total_size {metadata_total} != header tensor bytes {audit['tensor_payload_bytes']}"
            )

        return {
            "status": "PASS",
            "repo_id": repo_id,
            "revision": resolved_revision,
            "model_type": audit["model_type"],
            "config": audit["config"],
            "config_sha256": sha256_bytes(config_bytes),
            "index_sha256": sha256_bytes(index_bytes),
            "tokenizer_sha256": sha256_bytes(tokenizer_bytes),
            "shard_count": len(shard_reports),
            "shards": shard_reports,
            "tensor_count": audit["tensor_count"],
            "expected_tensor_count": len(expected_shapes),
            "tensor_payload_bytes": audit["tensor_payload_bytes"],
            "dtype_counts": dict(sorted(dtype_counts.items())),
            "shape_audit": shape_audit,
            "tokenizer": tokenizer_report,
            "lm_head_present": lm_head_present,
            "metadata_only": True,
            "weight_payload_bytes_downloaded": 0,
            "header_bytes_downloaded": downloaded_header_bytes,
            "config_and_index_bytes_downloaded": len(config_bytes) + len(index_bytes),
            "tokenizer_bytes_downloaded": len(tokenizer_bytes),
        }


def main(argv: list[str] | None = None) -> int:
    parser = argparse.ArgumentParser(
        description="Audit public Safetensors shard headers using HTTP Range; never fetch weights"
    )
    parser.add_argument("--repo-id", default="Qwen/Qwen3-4B")
    parser.add_argument("--revision", help="optional pinned 40-character HF commit SHA")
    parser.add_argument(
        "--output-json",
        help="optional path to write the complete metadata-only report as JSON",
    )
    args = parser.parse_args(argv)
    try:
        report = audit_repository(args.repo_id, args.revision)
    except (
        RemotePreflightError, urllib.error.URLError, TimeoutError,
        OSError, ValueError, json.JSONDecodeError,
    ) as exc:
        print(f"HF_HEADER_PREFLIGHT_FAILED: {exc}", file=sys.stderr)
        return 2
    report_json = json.dumps(report, indent=2, sort_keys=True)
    if args.output_json:
        output_path = Path(args.output_json)
        output_path.parent.mkdir(parents=True, exist_ok=True)
        output_path.write_text(report_json + "\\n", encoding="utf-8")
    print(report_json)
    print(
        "HF_HEADER_PREFLIGHT_PASS "
        f"revision={report['revision']} shards={report['shard_count']} "
        f"tensors={report['tensor_count']} payload_downloaded=0"
    )
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
