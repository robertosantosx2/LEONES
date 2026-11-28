#!/usr/bin/env python3
"""Read-only Safetensors inventory and Qwen3 tensor-shape auditor.

Only Safetensors headers, config.json and the optional shard index are read.
Tensor payloads are never loaded or memory-mapped.
"""
from __future__ import annotations

import argparse
import json
import os
import struct
import sys
from pathlib import Path
from typing import Any

MAX_HEADER_BYTES = 128 * 1024 * 1024
MAX_QWEN_LAYERS = 4096
U32_MAX = (1 << 32) - 1
DTYPE_BYTES = {
    "BOOL": 1, "U8": 1, "I8": 1, "F8_E4M3": 1, "F8_E5M2": 1,
    "F8_E4M3FN": 1, "F8_E4M3FNUZ": 1, "F8_E5M2FNUZ": 1, "F8_E8M0": 1,
    "U16": 2, "I16": 2, "F16": 2, "BF16": 2,
    "U32": 4, "I32": 4, "F32": 4,
    "U64": 8, "I64": 8, "F64": 8,
}


class MetadataError(ValueError):
    """Malformed or inconsistent model metadata."""


def _unique_object(pairs: list[tuple[str, Any]]) -> dict[str, Any]:
    result: dict[str, Any] = {}
    for key, value in pairs:
        if key in result:
            raise MetadataError(f"duplicate JSON key: {key}")
        result[key] = value
    return result


def _integer(value: Any, label: str, minimum: int = 0) -> int:
    if isinstance(value, bool) or not isinstance(value, int) or value < minimum:
        raise MetadataError(f"{label}: expected integer >= {minimum}")
    return value


def _safe_shard_path(root: Path, name: str) -> Path:
    if not isinstance(name, str) or not name or Path(name).is_absolute():
        raise MetadataError(f"invalid shard path: {name!r}")
    candidate = (root / name).resolve()
    try:
        candidate.relative_to(root.resolve())
    except ValueError as exc:
        raise MetadataError(f"shard path escapes model directory: {name}") from exc
    if not candidate.is_file():
        raise MetadataError(f"missing Safetensors shard: {name}")
    return candidate


def read_safetensors_header(path: Path) -> dict[str, dict[str, Any]]:
    """Read and validate metadata only; never read the tensor data section."""
    size = path.stat().st_size
    if size < 8:
        raise MetadataError(f"{path.name}: truncated Safetensors prefix")
    with path.open("rb") as stream:
        prefix = stream.read(8)
        if len(prefix) != 8:
            raise MetadataError(f"{path.name}: truncated Safetensors prefix")
        header_len = struct.unpack("<Q", prefix)[0]
        if header_len == 0 or header_len > MAX_HEADER_BYTES:
            raise MetadataError(f"{path.name}: invalid/oversized header length {header_len}")
        if header_len > size - 8:
            raise MetadataError(f"{path.name}: header extends beyond file")
        raw = stream.read(header_len)
        if len(raw) != header_len:
            raise MetadataError(f"{path.name}: incomplete header")
    try:
        header = json.loads(raw, object_pairs_hook=_unique_object)
    except (UnicodeDecodeError, json.JSONDecodeError) as exc:
        raise MetadataError(f"{path.name}: invalid header JSON: {exc}") from exc
    if not isinstance(header, dict):
        raise MetadataError(f"{path.name}: header must be a JSON object")

    data_size = size - 8 - header_len
    tensors: dict[str, dict[str, Any]] = {}
    ranges: list[tuple[int, int, str]] = []
    for name, meta in header.items():
        if name == "__metadata__":
            if not isinstance(meta, dict) or any(
                not isinstance(k, str) or not isinstance(v, str) for k, v in meta.items()
            ):
                raise MetadataError(f"{path.name}: __metadata__ must map strings to strings")
            continue
        if not isinstance(name, str) or not name or not isinstance(meta, dict):
            raise MetadataError(f"{path.name}: malformed tensor entry")
        dtype = meta.get("dtype")
        if not isinstance(dtype, str) or dtype not in DTYPE_BYTES:
            raise MetadataError(f"{path.name}:{name}: unsupported dtype {dtype!r}")
        shape = meta.get("shape")
        if not isinstance(shape, list):
            raise MetadataError(f"{path.name}:{name}: shape must be an array")
        elements = 1
        for axis, value in enumerate(shape):
            value = _integer(value, f"{path.name}:{name}: shape[{axis}]")
            elements *= value
        offsets = meta.get("data_offsets")
        if not isinstance(offsets, list) or len(offsets) != 2:
            raise MetadataError(f"{path.name}:{name}: data_offsets must contain [start,end]")
        start = _integer(offsets[0], f"{path.name}:{name}: start")
        end = _integer(offsets[1], f"{path.name}:{name}: end")
        if end < start or end > data_size:
            raise MetadataError(f"{path.name}:{name}: data range outside payload")
        expected = elements * DTYPE_BYTES[dtype]
        if end - start != expected:
            raise MetadataError(
                f"{path.name}:{name}: byte length {end-start} != shape/dtype size {expected}"
            )
        if end > start:
            ranges.append((start, end, name))
        tensors[name] = {
            "dtype": dtype, "shape": shape, "data_offsets": [start, end],
            "data_start": 8 + header_len, "nbytes": expected, "shard": path.name,
        }

    ranges.sort()
    for previous, current in zip(ranges, ranges[1:]):
        if current[0] < previous[1]:
            raise MetadataError(
                f"{path.name}: overlapping tensors {previous[2]!r} and {current[2]!r}"
            )
    return tensors


def load_config(root: Path) -> dict[str, Any]:
    path = root / "config.json"
    if not path.is_file():
        raise MetadataError("missing config.json")
    try:
        config = json.loads(path.read_text(encoding="utf-8"), object_pairs_hook=_unique_object)
    except (OSError, UnicodeDecodeError, json.JSONDecodeError) as exc:
        raise MetadataError(f"invalid config.json: {exc}") from exc
    if not isinstance(config, dict):
        raise MetadataError("config.json must contain an object")
    return config


def expected_qwen3_shapes(config: dict[str, Any]) -> tuple[dict[str, list[int]], list[str]]:
    required = (
        "hidden_size", "intermediate_size", "num_hidden_layers",
        "num_attention_heads", "num_key_value_heads", "vocab_size", "head_dim",
    )
    missing = [key for key in required if key not in config]
    if missing:
        return {}, [f"config missing required fields: {', '.join(missing)}"]
    values = {key: _integer(config[key], f"config.{key}", 1) for key in required}
    if any(value > U32_MAX for value in values.values()):
        raise MetadataError("Qwen3 config dimensions must fit uint32")
    dim, hidden = values["hidden_size"], values["intermediate_size"]
    layers, heads = values["num_hidden_layers"], values["num_attention_heads"]
    if layers > MAX_QWEN_LAYERS:
        raise MetadataError(f"config.num_hidden_layers exceeds audit cap {MAX_QWEN_LAYERS}")
    kv_heads, vocab, head_dim = (
        values["num_key_value_heads"], values["vocab_size"], values["head_dim"]
    )
    if heads % kv_heads:
        raise MetadataError("config.num_attention_heads must be divisible by num_key_value_heads")
    # Qwen3 permits head_dim to be independent of hidden_size / num_attention_heads.
    # q_proj and o_proj therefore use q_dim = num_attention_heads * head_dim.
    shapes: dict[str, list[int]] = {
        "model.embed_tokens.weight": [vocab, dim],
        "model.norm.weight": [dim],
    }
    if "lm_head.weight" in config.get("_tensor_names", []):
        shapes["lm_head.weight"] = [vocab, dim]
    for layer in range(layers):
        p = f"model.layers.{layer}"
        shapes.update({
            f"{p}.input_layernorm.weight": [dim],
            f"{p}.self_attn.q_norm.weight": [head_dim],
            f"{p}.self_attn.k_norm.weight": [head_dim],
            f"{p}.post_attention_layernorm.weight": [dim],
            f"{p}.self_attn.q_proj.weight": [heads * head_dim, dim],
            f"{p}.self_attn.k_proj.weight": [kv_heads * head_dim, dim],
            f"{p}.self_attn.v_proj.weight": [kv_heads * head_dim, dim],
            f"{p}.self_attn.o_proj.weight": [dim, heads * head_dim],
            f"{p}.mlp.gate_proj.weight": [hidden, dim],
            f"{p}.mlp.up_proj.weight": [hidden, dim],
            f"{p}.mlp.down_proj.weight": [dim, hidden],
        })
    return shapes, []


def inspect_model(model_dir: str | Path) -> dict[str, Any]:
    root = Path(model_dir).resolve()
    if not root.is_dir():
        raise MetadataError(f"model directory does not exist: {root}")
    config = load_config(root)
    index_path = root / "model.safetensors.index.json"
    if index_path.is_file():
        try:
            index = json.loads(index_path.read_text(encoding="utf-8"), object_pairs_hook=_unique_object)
        except (OSError, UnicodeDecodeError, json.JSONDecodeError) as exc:
            raise MetadataError(f"invalid shard index: {exc}") from exc
        weight_map = index.get("weight_map") if isinstance(index, dict) else None
        if not isinstance(weight_map, dict) or not weight_map:
            raise MetadataError("shard index must contain a non-empty weight_map")
        if any(not isinstance(k, str) or not isinstance(v, str) for k, v in weight_map.items()):
            raise MetadataError("shard index weight_map must map tensor names to shard paths")
        shard_names = sorted(set(weight_map.values()))
        shard_paths = [_safe_shard_path(root, name) for name in shard_names]
    else:
        single = root / "model.safetensors"
        if not single.is_file():
            raise MetadataError("expected model.safetensors or model.safetensors.index.json")
        weight_map = None
        shard_paths = [single]

    tensors: dict[str, dict[str, Any]] = {}
    shard_summaries = []
    for shard in shard_paths:
        shard_tensors = read_safetensors_header(shard)
        overlap = set(tensors).intersection(shard_tensors)
        if overlap:
            raise MetadataError(f"duplicate tensor names across shards: {sorted(overlap)[:5]}")
        tensors.update(shard_tensors)
        shard_summaries.append({
            "file": shard.name, "bytes": shard.stat().st_size,
            "tensor_count": len(shard_tensors),
        })

    if weight_map is not None:
        if any(not isinstance(k, str) or not isinstance(v, str) for k, v in weight_map.items()):
            raise MetadataError("shard index weight_map must map tensor names to shard paths")
        actual = set(tensors)
        indexed = set(weight_map)
        if actual != indexed:
            missing = sorted(indexed - actual)
            extra = sorted(actual - indexed)
            raise MetadataError(
                f"shard index mismatch: missing tensors={missing[:5]}, unindexed tensors={extra[:5]}"
            )
        for name, meta in tensors.items():
            if meta["shard"] != Path(weight_map[name]).name:
                raise MetadataError(f"shard index points {name} to the wrong shard")

    total_tensor_bytes = sum(item["nbytes"] for item in tensors.values())
    tensor_names = set(tensors)
    arch = config.get("model_type")
    shape_report: dict[str, Any] = {"checked": False, "mismatches": [], "missing": []}
    warnings: list[str] = []
    if arch == "qwen3":
        qconfig = dict(config)
        qconfig["_tensor_names"] = sorted(tensor_names)
        expected, config_warnings = expected_qwen3_shapes(qconfig)
        warnings.extend(config_warnings)
        if expected:
            shape_report["checked"] = True
            for name, shape in expected.items():
                if name not in tensors:
                    shape_report["missing"].append(name)
                elif tensors[name]["shape"] != shape:
                    shape_report["mismatches"].append({
                        "tensor": name, "expected": shape, "actual": tensors[name]["shape"],
                    })
            if config.get("tie_word_embeddings") is False and "lm_head.weight" not in tensors:
                shape_report["missing"].append("lm_head.weight (untied embeddings required)")
    else:
        warnings.append(f"model_type {arch!r} is not covered by the Qwen3 shape rules")

    return {
        "model_dir": str(root),
        "model_type": arch,
        "architectures": config.get("architectures"),
        "config": {k: config.get(k) for k in (
            "hidden_size", "intermediate_size", "num_hidden_layers",
            "num_attention_heads", "num_key_value_heads", "head_dim",
            "vocab_size", "tie_word_embeddings", "max_position_embeddings",
        ) if k in config},
        "shards": shard_summaries,
        "tensor_count": len(tensors),
        "tensor_payload_bytes": total_tensor_bytes,
        "tensor_payload_gib": round(total_tensor_bytes / (1024 ** 3), 4),
        "shape_audit": shape_report,
        "warnings": warnings,
        "metadata_only": True,
    }


def main() -> int:
    parser = argparse.ArgumentParser(
        description="Inspect Safetensors metadata without reading model weights"
    )
    parser.add_argument("model_dir", help="Directory containing config.json and Safetensors")
    parser.add_argument("--json", action="store_true", help="Emit machine-readable JSON")
    args = parser.parse_args()
    try:
        report = inspect_model(args.model_dir)
    except (MetadataError, OSError) as exc:
        print(f"SAFETENSORS_INVALID: {exc}", file=sys.stderr)
        return 2
    if args.json:
        print(json.dumps(report, indent=2, sort_keys=True))
    else:
        print(f"SAFETENSORS_METADATA_VALID model_type={report['model_type']!r}")
        print(f"shards={len(report['shards'])} tensors={report['tensor_count']}")
        print(f"tensor_payload={report['tensor_payload_bytes']} bytes ({report['tensor_payload_gib']} GiB)")
        print(f"shape_audit_checked={report['shape_audit']['checked']}")
        print(f"shape_mismatches={len(report['shape_audit']['mismatches'])}")
        print(f"missing_tensors={len(report['shape_audit']['missing'])}")
        for warning in report["warnings"]:
            print(f"WARNING: {warning}")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
