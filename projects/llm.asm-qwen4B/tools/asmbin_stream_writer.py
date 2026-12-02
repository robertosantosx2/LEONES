#!/usr/bin/env python3
"""Transactional, chunked Safetensors -> ASMBIN v1/v2 exporter."""
from __future__ import annotations

import argparse
import hashlib
import json
import math
import os
import resource
import subprocess
import sys
import tempfile
import time
from pathlib import Path
from typing import Any

import numpy as np

from asmbin_stream_tokenizer import write_tokenizer_section
from asmbin_tokenizer_check import check as check_tokenizer
from asmbin_validate import validate_file
from q8_stream_quantize import Q8_MAX_K, quantize_q8_rows_chunk
from safetensors_metadata_audit import MetadataError, expected_qwen3_shapes
from safetensors_stream_reader import SafetensorsStreamReader

HEADER_SIZE = 128
FLAG_TIED_EMB = 1
FLAG_QK_NORM = 2
FLAG_FP16_SCALES = 4
UPSTREAM_COMMIT = "48feccbfd57cb669440f31ff64958d95bb8b848e"
U32_MAX = (1 << 32) - 1
U64_MAX = (1 << 64) - 1


class ExportError(RuntimeError):
    """The checkpoint cannot be exported safely to the current ASMBIN contract."""


def align64(value: int) -> int:
    if value < 0 or value > U64_MAX - 63:
        raise ExportError("ASMBIN offset overflows uint64")
    return (value + 63) & ~63


def _pad64(stream) -> int:
    target = align64(stream.tell())
    if target > stream.tell():
        stream.write(b"\x00" * (target - stream.tell()))
    return target


def _sha256(path: Path) -> str:
    digest = hashlib.sha256()
    with path.open("rb") as source:
        while True:
            block = source.read(1024 * 1024)
            if not block:
                break
            digest.update(block)
    return digest.hexdigest()


def _peak_rss_bytes() -> int:
    value = resource.getrusage(resource.RUSAGE_SELF).ru_maxrss
    return int(value if sys.platform == "darwin" else value * 1024)


def _check_rss(limit_bytes: int, phase: str) -> int:
    peak = _peak_rss_bytes()
    if limit_bytes and peak > limit_bytes:
        raise ExportError(
            f"RSS limit exceeded during {phase}: {peak} > {limit_bytes} bytes"
        )
    return peak


def _tensor_shape(reader: SafetensorsStreamReader, name: str, expected: tuple[int, ...]) -> dict[str, Any]:
    meta = reader.tensor_info(name)
    if tuple(meta["shape"]) != expected:
        raise ExportError(f"{name}: shape {tuple(meta['shape'])} != expected {expected}")
    if meta["dtype"] not in ("BF16", "F16", "F32"):
        raise ExportError(f"{name}: unsupported source dtype {meta['dtype']}")
    return meta


def _write_norm(stream, reader: SafetensorsStreamReader, name: str, size: int) -> None:
    _tensor_shape(reader, name, (size,))
    try:
        values = reader.read_vector_f32(name)
    finally:
        reader.release_tensor(name)
    if values.shape != (size,) or not np.isfinite(values).all():
        raise ExportError(f"{name}: invalid norm vector")
    stream.write(values.astype("<f4", copy=False).tobytes())


def _verify_tied_embeddings(
    reader: SafetensorsStreamReader, vocab_size: int, dim: int, chunk_rows: int, limit_bytes: int
) -> None:
    if "lm_head.weight" not in reader.tensors:
        return
    _tensor_shape(reader, "model.embed_tokens.weight", (vocab_size, dim))
    _tensor_shape(reader, "lm_head.weight", (vocab_size, dim))
    left = reader.iter_rows("model.embed_tokens.weight", chunk_rows)
    right = reader.iter_rows("lm_head.weight", chunk_rows)
    try:
        for index, (a, b) in enumerate(zip(left, right)):
            try:
                _check_rss(limit_bytes, f"tied-embedding comparison chunk {index}")
                equal = np.array_equal(a, b)
            finally:
                del a, b
            if not equal:
                raise ExportError(f"tied embeddings differ in row chunk {index}")
    finally:
        try:
            left.close()
        finally:
            try:
                right.close()
            finally:
                reader.release_tensor("model.embed_tokens.weight")
                reader.release_tensor("lm_head.weight")


def _write_matrix(
    stream,
    reader: SafetensorsStreamReader,
    name: str,
    expected: tuple[int, int],
    chunk_rows: int,
    scale_dtype: str,
    limit_bytes: int,
) -> int:
    _tensor_shape(reader, name, expected)
    total_rows = 0
    iterator = reader.iter_rows(name, chunk_rows)
    try:
        for chunk_index, chunk in enumerate(iterator):
            try:
                _check_rss(limit_bytes, f"{name} chunk {chunk_index}")
                if not np.isfinite(chunk).all():
                    raise ExportError(f"{name}: non-finite value in row chunk {chunk_index}")
                packed = quantize_q8_rows_chunk(chunk, scale_dtype=scale_dtype)
                stream.write(packed)
                total_rows += chunk.shape[0]
                del packed
            finally:
                del chunk
    finally:
        try:
            iterator.close()
        finally:
            reader.release_tensor(name)
    if total_rows != expected[0]:
        raise ExportError(f"{name}: streamed {total_rows} rows, expected {expected[0]}")
    return total_rows


def _expected_tensor_names(config: dict[str, Any]) -> set[str]:
    shapes, warnings = expected_qwen3_shapes(config)
    if warnings or not shapes:
        raise ExportError("Qwen3 configuration is incomplete: " + "; ".join(warnings))
    return set(shapes)


def _validate_checkpoint(reader: SafetensorsStreamReader, max_seq_len: int) -> dict[str, int | float]:
    cfg = reader.config
    if cfg.get("model_type") != "qwen3":
        raise ExportError(f"only dense Qwen3 is supported, got {cfg.get('model_type')!r}")
    tied_embeddings = cfg.get("tie_word_embeddings", True)
    if not isinstance(tied_embeddings, bool):
        raise ExportError("tie_word_embeddings must be an explicit boolean")
    shape_report = reader.report["shape_audit"]
    if not shape_report["checked"] or shape_report["mismatches"] or shape_report["missing"]:
        raise ExportError(
            f"Qwen3 tensor shape audit failed: missing={shape_report['missing'][:4]}, "
            f"mismatches={shape_report['mismatches'][:4]}"
        )
    shape_config = dict(cfg)
    shape_config["_tensor_names"] = sorted(reader.tensors)
    required = _expected_tensor_names(shape_config)
    actual = set(reader.tensors)
    extras = actual - required
    missing = required - actual
    if missing or extras:
        raise ExportError(f"tensor inventory mismatch: missing={sorted(missing)[:5]}, extras={sorted(extras)[:5]}")
    if max_seq_len <= 0 or max_seq_len > U32_MAX:
        raise ExportError("max_seq_len must be a positive uint32")
    model_limit = cfg.get("max_position_embeddings")
    if model_limit is not None and max_seq_len > int(model_limit):
        raise ExportError(f"max_seq_len {max_seq_len} exceeds model limit {model_limit}")

    dim = int(cfg["hidden_size"])
    hidden = int(cfg["intermediate_size"])
    layers = int(cfg["num_hidden_layers"])
    heads = int(cfg["num_attention_heads"])
    kv_heads = int(cfg["num_key_value_heads"])
    head_dim = int(cfg["head_dim"])
    vocab = int(cfg["vocab_size"])
    q_dim, kv_dim = heads * head_dim, kv_heads * head_dim
    for label, k in (("hidden_size", dim), ("q_dim", q_dim), ("hidden_dim", hidden)):
        if k <= 0 or k % 32 or k > Q8_MAX_K:
            raise ExportError(f"{label}={k} violates Q8_0 K contract (multiple of 32, <= {Q8_MAX_K})")
    if not (0 < dim <= U32_MAX and 0 < hidden <= U32_MAX and 0 < layers <= U32_MAX
            and 0 < heads <= U32_MAX and 0 < kv_heads <= U32_MAX and 0 < head_dim <= U32_MAX
            and 0 < vocab <= U32_MAX):
        raise ExportError("Qwen3 dimensions must fit positive uint32 values")
    eps, theta = float(cfg["rms_norm_eps"]), float(cfg["rope_theta"])
    if not math.isfinite(eps) or eps <= 0 or not math.isfinite(theta) or theta <= 0:
        raise ExportError("rms_norm_eps and rope_theta must be finite and positive")
    return {
        "dim": dim, "hidden_dim": hidden, "n_layers": layers,
        "n_heads": heads, "n_kv_heads": kv_heads, "head_dim": head_dim,
        "vocab_size": vocab, "rms_norm_eps": eps, "rope_theta": theta,
        "q_dim": q_dim, "kv_dim": kv_dim,
        "tied_embeddings": tied_embeddings,
    }


def export_model(
    model_dir: str | Path,
    out_path: str | Path,
    *,
    max_seq_len: int = 4096,
    scale_dtype: str = "fp16",
    chunk_rows: int = 64,
    max_rss_gib: float = 8.0,
    eos_1: int = 151645,
    eos_2: int = 151643,
    native_validator: str | Path | None = None,
) -> dict[str, Any]:
    if scale_dtype not in ("fp16", "fp32"):
        raise ExportError("scale_dtype must be fp16 or fp32")
    if isinstance(chunk_rows, bool) or not isinstance(chunk_rows, int) or chunk_rows <= 0:
        raise ExportError("chunk_rows must be a positive integer")
    if not math.isfinite(max_rss_gib) or max_rss_gib <= 0:
        raise ExportError("max_rss_gib must be finite and positive")

    root = Path(model_dir).resolve()
    destination = Path(out_path).expanduser().resolve()
    destination.parent.mkdir(parents=True, exist_ok=True)
    if destination == root or root in destination.parents:
        raise ExportError("output path must be outside the input checkpoint directory")
    limit_bytes = int(max_rss_gib * (1024 ** 3))
    version = 2 if scale_dtype == "fp16" else 1
    flags = FLAG_QK_NORM | (FLAG_FP16_SCALES if version == 2 else 0)
    started = time.monotonic()
    temp_path: Path | None = None
    manifest_temp: Path | None = None

    with SafetensorsStreamReader(root) as reader:
        dims = _validate_checkpoint(reader, max_seq_len)
        vocab, dim = int(dims["vocab_size"]), int(dims["dim"])
        if not (0 <= eos_1 < vocab and 0 <= eos_2 < vocab):
            raise ExportError("EOS token IDs must be inside vocabulary; pass explicit IDs for non-Qwen3 fixtures")
        tied_embeddings = bool(dims["tied_embeddings"])
        if tied_embeddings:
            _verify_tied_embeddings(reader, vocab, dim, chunk_rows, limit_bytes)
        if tied_embeddings:
            flags |= FLAG_TIED_EMB

        fd, temp_name = tempfile.mkstemp(prefix=f".{destination.name}.tmp.", dir=destination.parent)
        temp_path = Path(temp_name)
        try:
            with os.fdopen(fd, "w+b") as output:
                output.write(b"\x00" * HEADER_SIZE)
                off_tokenizer = _pad64(output)
                tokenizer_report = write_tokenizer_section(
                    output, root / "tokenizer.json", vocab, max_probe_limit=1024
                )
                _check_rss(limit_bytes, "tokenizer construction")

                off_embed = _pad64(output)
                _write_matrix(
                    output, reader, "model.embed_tokens.weight", (vocab, dim),
                    chunk_rows, scale_dtype, limit_bytes,
                )

                off_layers = _pad64(output)
                layer_stride = 0
                n_layers = int(dims["n_layers"])
                for layer in range(n_layers):
                    layer_start = _pad64(output)
                    prefix = f"model.layers.{layer}"
                    _write_norm(output, reader, f"{prefix}.input_layernorm.weight", dim)
                    _write_norm(output, reader, f"{prefix}.self_attn.q_norm.weight", int(dims["head_dim"]))
                    _write_norm(output, reader, f"{prefix}.self_attn.k_norm.weight", int(dims["head_dim"]))
                    _write_norm(output, reader, f"{prefix}.post_attention_layernorm.weight", dim)

                    specs = (
                        (f"{prefix}.self_attn.q_proj.weight", (int(dims["q_dim"]), dim)),
                        (f"{prefix}.self_attn.k_proj.weight", (int(dims["kv_dim"]), dim)),
                        (f"{prefix}.self_attn.v_proj.weight", (int(dims["kv_dim"]), dim)),
                        (f"{prefix}.self_attn.o_proj.weight", (dim, int(dims["q_dim"]))),
                        (f"{prefix}.mlp.gate_proj.weight", (int(dims["hidden_dim"]), dim)),
                        (f"{prefix}.mlp.up_proj.weight", (int(dims["hidden_dim"]), dim)),
                        (f"{prefix}.mlp.down_proj.weight", (dim, int(dims["hidden_dim"]))),
                    )
                    for name, shape in specs:
                        _pad64(output)
                        _write_matrix(output, reader, name, shape, chunk_rows, scale_dtype, limit_bytes)

                    layer_end = _pad64(output)
                    current_stride = layer_end - layer_start
                    if layer == 0:
                        layer_stride = current_stride
                    elif current_stride != layer_stride:
                        raise ExportError(
                            f"layer {layer} stride {current_stride} != first-layer stride {layer_stride}"
                        )

                off_final_norm = _pad64(output)
                _write_norm(output, reader, "model.norm.weight", dim)
                off_lm_head = 0
                lm_head_bytes = 0
                if not tied_embeddings:
                    off_lm_head = _pad64(output)
                    _write_matrix(
                        output, reader, "lm_head.weight", (vocab, dim),
                        chunk_rows, scale_dtype, limit_bytes,
                    )
                    scale_bytes = 2 if version == 2 else 4
                    lm_head_bytes = vocab * (dim + (dim // 32) * scale_bytes)
                file_size = _pad64(output)
                dims["off_lm_head"] = off_lm_head
                dims["lm_head_bytes"] = lm_head_bytes
                header = __import__("struct").pack(
                    "<4sIIIIIIIIIffIIIIQQQQQQQ8s",
                    b"ASML", version,
                    dim, int(dims["hidden_dim"]), n_layers,
                    int(dims["n_heads"]), int(dims["n_kv_heads"]), int(dims["head_dim"]),
                    vocab, max_seq_len,
                    float(dims["rms_norm_eps"]), float(dims["rope_theta"]),
                    eos_1, eos_2, (1 << 19) - 1, flags,
                    off_tokenizer, off_embed, off_layers, layer_stride,
                    off_final_norm, file_size, off_lm_head, b"\x00" * 8,
                )
                if len(header) != HEADER_SIZE:
                    raise ExportError(f"internal header size is {len(header)}, expected {HEADER_SIZE}")
                output.seek(0)
                output.write(header)
                output.flush()
                os.fsync(output.fileno())

            validate_file(str(temp_path))
            tokenizer_check = check_tokenizer(str(temp_path), str(root / "tokenizer.json"))
            if tokenizer_check["max_displaced_probes"] > 1024:
                raise ExportError("tokenizer probe displacement exceeds 1024")
            if native_validator is not None:
                result = subprocess.run(
                    [str(Path(native_validator).resolve()), str(temp_path)],
                    check=False, capture_output=True, text=True,
                )
                if result.returncode != 0:
                    raise ExportError(
                        f"native NASM validator rejected temporary ASMBIN: "
                        f"{result.stdout.strip()} {result.stderr.strip()}"
                    )

            input_paths = [root / "config.json", root / "tokenizer.json"]
            index_path = root / "model.safetensors.index.json"
            if index_path.is_file():
                input_paths.append(index_path)
            input_paths.extend(sorted(set(reader.shard_paths.values())))
            input_hashes = {
                str(path.relative_to(root)): _sha256(path) for path in input_paths
            }
            output_hash = _sha256(temp_path)
            _check_rss(limit_bytes, "input/output hashing and final validation")
            manifest = {
                "schema_version": 1,
                "upstream_commit": UPSTREAM_COMMIT,
                "format": f"ASMBIN v{version}",
                "scale_dtype": scale_dtype,
                "chunk_rows": chunk_rows,
                "max_rss_limit_gib": max_rss_gib,
                "peak_rss_bytes": _peak_rss_bytes(),
                "elapsed_seconds": round(time.monotonic() - started, 3),
                "dimensions": dims,
                "tokenizer": tokenizer_report,
                "tokenizer_check": tokenizer_check,
                "inputs": input_hashes,
                "output": {"file": destination.name, "bytes": temp_path.stat().st_size,
                           "sha256": output_hash},
                "native_validator": str(native_validator) if native_validator else None,
            }
            manifest_path = destination.with_name(destination.name + ".manifest.json")
            mfd, manifest_name = tempfile.mkstemp(
                prefix=f".{manifest_path.name}.tmp.", dir=destination.parent
            )
            manifest_temp = Path(manifest_name)
            with os.fdopen(mfd, "w", encoding="utf-8") as mf:
                json.dump(manifest, mf, indent=2, sort_keys=True)
                mf.write("\n")
                mf.flush()
                os.fsync(mf.fileno())

            os.replace(temp_path, destination)
            temp_path = None
            os.replace(manifest_temp, manifest_path)
            manifest_temp = None
            dir_fd = os.open(destination.parent, os.O_RDONLY)
            try:
                os.fsync(dir_fd)
            finally:
                os.close(dir_fd)
            return manifest
        except Exception:
            if temp_path is not None:
                try:
                    temp_path.unlink()
                except FileNotFoundError:
                    pass
            if manifest_temp is not None:
                try:
                    manifest_temp.unlink()
                except FileNotFoundError:
                    pass
            raise


def main(argv: list[str] | None = None) -> int:
    parser = argparse.ArgumentParser(description="Export Qwen3 Safetensors to transactional chunked ASMBIN")
    parser.add_argument("model_dir")
    parser.add_argument("--out", required=True)
    parser.add_argument("--max-seq-len", type=int, default=4096)
    parser.add_argument("--scale-dtype", choices=("fp16", "fp32"), default="fp16")
    parser.add_argument("--chunk-rows", type=int, default=64)
    parser.add_argument("--max-rss-gib", type=float, default=8.0)
    parser.add_argument("--eos-1", type=int, default=151645)
    parser.add_argument("--eos-2", type=int, default=151643)
    parser.add_argument("--native-validator", help="optional path to the NASM ASMBIN CLI")
    args = parser.parse_args(argv)
    try:
        report = export_model(
            args.model_dir, args.out, max_seq_len=args.max_seq_len,
            scale_dtype=args.scale_dtype, chunk_rows=args.chunk_rows,
            max_rss_gib=args.max_rss_gib, eos_1=args.eos_1, eos_2=args.eos_2,
            native_validator=args.native_validator,
        )
    except (ExportError, MetadataError, OSError, ValueError) as exc:
        print(f"ASMBIN_EXPORT_FAILED: {exc}", file=sys.stderr)
        return 2
    print(json.dumps(report, indent=2, sort_keys=True))
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
