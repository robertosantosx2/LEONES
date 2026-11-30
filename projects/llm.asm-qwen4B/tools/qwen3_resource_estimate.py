#!/usr/bin/env python3
"""Conservative Qwen3/ASMBIN size and runtime-buffer estimator.

This is arithmetic over config.json only. It does not read weights, claim
exportability, estimate exporter peak RSS, or equate mapped file size with RSS.
"""
from __future__ import annotations

import argparse
import json
import sys
from pathlib import Path
from typing import Any

from safetensors_metadata_audit import (
    MAX_QWEN_LAYERS, MetadataError, expected_qwen3_shapes,
)

Q8_MAX_K = 16384
HASH_TABLE_BYTES = 524288 * 16
HEADER_BYTES = 128
TOKENIZER_HEADER_BYTES = 64
BYTE_TO_TOKEN_BYTES = 256 * 4
U64_MAX = (1 << 64) - 1


def align64(value: int) -> int:
    if value < 0 or value > U64_MAX - 63:
        raise MetadataError("64-byte alignment overflows uint64")
    return (value + 63) & ~63


def checked_add(total: int, amount: int, label: str) -> int:
    if amount < 0 or total > U64_MAX - amount:
        raise MetadataError(f"{label} overflows uint64")
    return total + amount


def checked_mul(*values: int, label: str) -> int:
    result = 1
    for value in values:
        if value < 0 or (value and result > U64_MAX // value):
            raise MetadataError(f"{label} overflows uint64")
        result *= value
    return result


def row_bytes(k: int, scale_dtype: str) -> int:
    if k <= 0 or k % 32:
        raise MetadataError(f"Q8_0 K={k} is not a positive multiple of 32")
    if k > Q8_MAX_K:
        raise MetadataError(f"Q8_0 K={k} exceeds engine Q8_MAX_K={Q8_MAX_K}")
    scale_bytes = 2 if scale_dtype == "fp16" else 4
    return k + (k // 32) * scale_bytes


def estimate(config: dict[str, Any], context: int = 512, scale_dtype: str = "fp16") -> dict[str, Any]:
    if not isinstance(config, dict) or config.get("model_type") != "qwen3":
        raise MetadataError("only dense model_type='qwen3' is covered by this estimator")
    if scale_dtype not in ("fp16", "fp32"):
        raise MetadataError("scale_dtype must be fp16 or fp32")
    if isinstance(context, bool) or not isinstance(context, int) or context <= 0:
        raise MetadataError("context must be a positive integer")

    expected, warnings = expected_qwen3_shapes(config)
    if warnings or not expected:
        raise MetadataError("; ".join(warnings) or "Qwen3 architecture metadata is incomplete")
    tied_embeddings = config.get("tie_word_embeddings", True)
    if not isinstance(tied_embeddings, bool):
        raise MetadataError("tie_word_embeddings must be an explicit boolean")


    dim = config["hidden_size"]
    hidden = config["intermediate_size"]
    layers = config["num_hidden_layers"]
    heads = config["num_attention_heads"]
    kv_heads = config["num_key_value_heads"]
    head_dim = config["head_dim"]
    vocab = config["vocab_size"]
    q_dim = heads * head_dim
    kv_dim = kv_heads * head_dim
    max_context = config.get("max_position_embeddings")
    if max_context is not None and context > max_context:
        raise MetadataError(
            f"requested context {context} exceeds config max_position_embeddings={max_context}"
        )
    if layers > MAX_QWEN_LAYERS:
        raise MetadataError(f"layer count exceeds estimator cap {MAX_QWEN_LAYERS}")

    k_checks = {"dim": dim, "q_dim": q_dim, "hidden_dim": hidden}
    row_sizes = {name: row_bytes(value, scale_dtype) for name, value in k_checks.items()}

    embedding_bytes = checked_mul(vocab, row_sizes["dim"], label="embedding Q8 bytes")
    # Untied Qwen3 checkpoints store a second, independent output matrix.
    # This is size accounting only; its eventual ASMBIN placement is governed
    # by the separately versioned binary-format contract.
    lm_head_bytes = 0 if tied_embeddings else checked_mul(
        vocab, row_sizes["dim"], label="independent lm_head Q8 bytes"
    )
    matrix_specs = [
        ("q_proj", q_dim, dim),
        ("k_proj", kv_dim, dim),
        ("v_proj", kv_dim, dim),
        ("o_proj", dim, q_dim),
        ("gate_proj", hidden, dim),
        ("up_proj", hidden, dim),
        ("down_proj", dim, hidden),
    ]
    matrix_bytes = {}
    layer_cursor = checked_mul(2 * dim + 2 * head_dim, 4, label="layer norm bytes")
    for name, rows, k in matrix_specs:
        layer_cursor = align64(layer_cursor)
        size = checked_mul(rows, row_sizes["dim"] if k == dim else
                           row_sizes["q_dim"] if k == q_dim else
                           row_sizes["hidden_dim"], label=f"{name} bytes")
        matrix_bytes[name] = size
        layer_cursor = checked_add(layer_cursor, size, f"{name} layer cursor")
    layer_stride = align64(layer_cursor)
    layer_total = checked_mul(layers, layer_stride, label="all layer bytes")
    final_norm_bytes = checked_mul(dim, 4, label="final norm bytes")

    # Minimum tokenizer layout: token byte strings are unknown without tokenizer.json.
    off_b2t = TOKENIZER_HEADER_BYTES
    off_offsets = align64(off_b2t + BYTE_TO_TOKEN_BYTES)
    off_token_bytes = align64(checked_add(
        off_offsets, checked_mul(vocab + 1, 4, label="token offsets"), "token offsets end"
    ))
    off_hash = align64(off_token_bytes)
    tokenizer_min_bytes = align64(checked_add(off_hash, HASH_TABLE_BYTES, "tokenizer minimum"))

    off_embed = align64(HEADER_BYTES + tokenizer_min_bytes)
    off_layers = align64(checked_add(off_embed, embedding_bytes, "embedding end"))
    off_final = align64(checked_add(off_layers, layer_total, "layers end"))
    file_size_after_norm = align64(checked_add(off_final, final_norm_bytes, "final norm end"))
    # Model the independent matrix after final_norm for conservative size
    # accounting, without asserting a header offset or finalized file layout.
    file_size_lower = align64(checked_add(
        file_size_after_norm, lm_head_bytes, "independent lm_head end"
    ))

    kv_cache = checked_mul(2, layers, context, kv_heads, head_dim, 4, label="FP32 KV cache")
    attention_scores = checked_mul(heads, context, 4, label="attention score buffer")
    logits = checked_mul(vocab, 4, label="FP32 logits buffer")
    q8_weights = checked_add(
        checked_add(
            checked_add(embedding_bytes, lm_head_bytes, "embedding plus lm_head"),
            layer_total, "Q8 weights"
        ),
        final_norm_bytes, "Q8 weights plus final norm"
    )
    known_buffers = checked_add(
        checked_add(kv_cache, attention_scores, "KV plus attention scores"),
        logits, "known runtime buffers"
    )

    return {
        "model_type": "qwen3",
        "scale_dtype": scale_dtype,
        "context": context,
        "tied_word_embeddings": tied_embeddings,
        "architecture": {
            "hidden_size": dim, "intermediate_size": hidden,
            "num_hidden_layers": layers, "num_attention_heads": heads,
            "num_key_value_heads": kv_heads, "head_dim": head_dim,
            "vocab_size": vocab,
        },
        "q8_kernel": {
            "max_k": Q8_MAX_K,
            "k_dimensions": k_checks,
            "row_bytes": row_sizes,
            "compatible_for_all_checked_k": True,
        },
        "asmbin_estimate": {
            "embedding_q8_bytes": embedding_bytes,
            "independent_lm_head_q8_bytes": lm_head_bytes,
            "lm_head_layout_note": (
                "Zero for tied embeddings. For untied embeddings this is an "
                "independent Q8 matrix included in size totals; its final ASMBIN "
                "offset and header semantics remain subject to the binary-format contract."
            ),
            "layer_norms_and_matrices_bytes_per_layer": layer_stride,
            "layer_matrices_bytes_per_layer": matrix_bytes,
            "all_layers_bytes": layer_total,
            "final_norm_bytes": final_norm_bytes,
            "q8_weights_and_norms_bytes": q8_weights,
            "tokenizer_minimum_bytes_excluding_token_strings": tokenizer_min_bytes,
            "file_size_lower_bound_excluding_token_strings": file_size_lower,
            "token_string_bytes": None,
        },
        "runtime_estimate": {
            "kv_cache_fp32_bytes": kv_cache,
            "attention_scores_fp32_bytes": attention_scores,
            "logits_fp32_bytes": logits,
            "known_buffers_lower_bound_excluding_weights_bytes": known_buffers,
            "weights_plus_known_buffers_lower_bound_bytes": checked_add(
                q8_weights, known_buffers, "weights plus known buffers"
            ),
        },
        "exporter_peak_ram_bytes": None,
        "exporter_peak_ram_note": (
            "Not inferable from config metadata. The pinned upstream exporter materializes "
            "full tensors and multiple NumPy temporaries; measure or redesign streaming "
            "export before running it on a large checkpoint."
        ),
        "limitations": [
            "Estimates use the current ASMBIN Q8 row layout and current FP32 KV-cache layout.",
            "Tokenizer byte-string size is unknown; file size is a lower bound.",
            "Runtime lower bound excludes activations, RoPE tables, allocator overhead, stacks, OS and process memory.",
            "Mapped weight file size is not resident RSS.",
            "No checkpoint tensor metadata or payload has been inspected by this estimator.",
            "This is not a compatibility, exportability, or inference validation result.",
        ],
    }


def main() -> int:
    parser = argparse.ArgumentParser(description="Estimate Qwen3 ASMBIN and runtime memory from config.json")
    parser.add_argument("config_json", help="Path to Qwen3 config.json")
    parser.add_argument("--context", type=int, default=512)
    parser.add_argument("--scale-dtype", choices=("fp16", "fp32"), default="fp16")
    parser.add_argument("--json", action="store_true")
    args = parser.parse_args()
    try:
        config = json.loads(Path(args.config_json).read_text(encoding="utf-8"))
        report = estimate(config, args.context, args.scale_dtype)
    except (OSError, UnicodeDecodeError, json.JSONDecodeError, MetadataError) as exc:
        print(f"ESTIMATE_UNAVAILABLE: {exc}", file=sys.stderr)
        return 2
    if args.json:
        print(json.dumps(report, indent=2, sort_keys=True))
    else:
        a, r = report["asmbin_estimate"], report["runtime_estimate"]
        print("QWEN3_RESOURCE_ESTIMATE (not a validation result)")
        print(f"ASMBIN lower bound: {a['file_size_lower_bound_excluding_token_strings']} bytes")
        print(f"Q8 weights + norms: {a['q8_weights_and_norms_bytes']} bytes")
        print(f"FP32 KV cache: {r['kv_cache_fp32_bytes']} bytes at context={args.context}")
        print(f"Known buffers lower bound: {r['weights_plus_known_buffers_lower_bound_bytes']} bytes")
        print("Exporter peak RAM: unknown; streaming redesign/measurement required")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
