#!/usr/bin/env python3
"""Generate a deterministic KVarN K4V2 golden fixture from a KVarN checkout.

Run in an environment where the pinned KVarN/vLLM tree and its Python
dependencies are importable. The output is a compressed NPZ plus SHA-256.
"""
from __future__ import annotations

import argparse
import hashlib
import importlib.util
import json
import math
import os
import sys
import types
from pathlib import Path

import numpy as np
import torch


def hadamard(d: int, device: torch.device) -> torch.Tensor:
    h = torch.ones((1, 1), dtype=torch.float32)
    while h.shape[0] < d:
        h = torch.cat(
            [torch.cat([h, h], dim=1), torch.cat([h, -h], dim=1)], dim=0
        )
    return (h / math.sqrt(d)).to(device=device, dtype=torch.float16).contiguous()


def unpack_lowbit(packed: torch.Tensor, width: int, bits: int) -> torch.Tensor:
    per_byte = 8 // bits
    shifts = torch.arange(per_byte, device=packed.device, dtype=torch.int64) * bits
    values = ((packed.to(torch.int64).unsqueeze(-1) >> shifts) & ((1 << bits) - 1))
    return values.reshape(*packed.shape[:-1], width).to(torch.uint8)


def as_numpy(t: torch.Tensor) -> np.ndarray:
    return t.detach().contiguous().cpu().numpy()


def main() -> int:
    ap = argparse.ArgumentParser()
    ap.add_argument("--kvarn-root", type=Path, required=True)
    ap.add_argument("--output", type=Path, default=Path("kvarn_k4v2_golden.npz"))
    ap.add_argument("--device", default="cpu", choices=("cpu", "cuda"))
    ap.add_argument("--head-dim", type=int, default=256)
    ap.add_argument("--group", type=int, default=128)
    ap.add_argument("--iterations", type=int, default=8)
    ap.add_argument("--source-commit", default="9ae9c427b5e44bd1fc78161cf2a0ef4794ddb428")
    args = ap.parse_args()

    # Load the three pinned, pure-Python upstream modules by file path.
    # This deliberately avoids importing vLLM's top-level package (and its
    # CUDA/runtime dependencies) in this CPU-only reference job.
    root = args.kvarn_root.resolve()
    package_names = (
        "vllm",
        "vllm.model_executor",
        "vllm.model_executor.layers",
        "vllm.model_executor.layers.quantization",
        "vllm.model_executor.layers.quantization.kvarn",
        "vllm.v1",
        "vllm.v1.attention",
        "vllm.v1.attention.ops",
    )
    for name in package_names:
        package = types.ModuleType(name)
        package.__path__ = []
        sys.modules.setdefault(name, package)

    def load_upstream_module(name: str, relative_path: str):
        spec = importlib.util.spec_from_file_location(name, root / relative_path)
        if spec is None or spec.loader is None:
            raise RuntimeError(f"Cannot load upstream module: {relative_path}")
        module = importlib.util.module_from_spec(spec)
        sys.modules[name] = module
        spec.loader.exec_module(module)
        return module

    config_module = load_upstream_module(
        "vllm.model_executor.layers.quantization.kvarn.config",
        "vllm/model_executor/layers/quantization/kvarn/config.py",
    )
    load_upstream_module(
        "vllm.model_executor.layers.quantization.kvarn.sinkhorn",
        "vllm/model_executor/layers/quantization/kvarn/sinkhorn.py",
    )
    store_module = load_upstream_module(
        "vllm.v1.attention.ops.kvarn_store",
        "vllm/v1/attention/ops/kvarn_store.py",
    )
    KVarNConfig = config_module.KVarNConfig
    variance_normalize_batched = sys.modules[
        "vllm.model_executor.layers.quantization.kvarn.sinkhorn"
    ].variance_normalize_batched
    kvarn_store_tile_k_batch_from_sinkhorn = (
        store_module.kvarn_store_tile_k_batch_from_sinkhorn
    )
    kvarn_store_tile_v_batch_from_sinkhorn = (
        store_module.kvarn_store_tile_v_batch_from_sinkhorn
    )

    # Keep the golden profile on upstream's default min/max RTN path.
    os.environ.pop("KVARN_RTN_QUANTILE", None)

    d, g = args.head_dim, args.group
    device = torch.device(args.device)
    if d != 256 or g != 128:
        raise SystemExit("This fixture profile is intentionally pinned to D=256,G=128.")

    # Keep formula and operation ordering aligned with the C++ synthetic test.
    di = torch.arange(d, device=device, dtype=torch.float32).view(1, d)
    ti = torch.arange(g, device=device, dtype=torch.float32).view(g, 1)
    xk = di * 17.0 + ti * 13.0
    xv = ti * 19.0 + di * 7.0
    k_raw = 0.7 * torch.sin(xk * 0.013) + 0.2 * torch.cos(xk * 0.031)
    k_raw = k_raw + 0.001 * ((di.to(torch.int64) % 11).float() - 5.0)
    v_raw = 0.6 * torch.cos(xv * 0.017) - 0.15 * torch.sin(xv * 0.043)
    v_raw = v_raw + 0.002 * ((ti.to(torch.int64) % 9).float() - 4.0)

    h = hadamard(d, device)
    # Upstream do_kv_cache_update casts operands and H to FP16 and stores
    # FP16 rotation scratch before the batched flush converts it to FP32.
    k_rot = torch.matmul(k_raw.to(torch.float16), h)
    v_rot = torch.matmul(v_raw.to(torch.float16), h)
    k_tiles = k_rot.transpose(0, 1).contiguous().unsqueeze(0).float()
    v_tiles = v_rot.contiguous().unsqueeze(0).float()

    k_bal, k_sc, k_sr = variance_normalize_batched(k_tiles, iterations=args.iterations)
    v_bal, v_sc, v_sr = variance_normalize_batched(v_tiles, iterations=args.iterations)
    k_out = kvarn_store_tile_k_batch_from_sinkhorn(k_bal, k_sc, k_sr, bits=4)
    v_out = kvarn_store_tile_v_batch_from_sinkhorn(v_bal, v_sc, v_sr, bits=2)

    cfg = KVarNConfig(
        head_dim=d, group=g, key_bits=4, value_bits=2,
        sinkhorn_iters=args.iterations,
    )
    fields = [
        k_out["q_packed_uint8"].reshape(1, -1),
        k_out["s_col_K"].contiguous().view(torch.uint8).reshape(1, -1),
        k_out["zp_K"].contiguous().view(torch.uint8).reshape(1, -1),
        k_out["s_row_K"].contiguous().view(torch.uint8).reshape(1, -1),
        v_out["q_packed_uint8"].reshape(1, -1),
        v_out["s_col_V"].contiguous().view(torch.uint8).reshape(1, -1),
        v_out["s_row_V"].contiguous().view(torch.uint8).reshape(1, -1),
        v_out["zp_V"].contiguous().view(torch.uint8).reshape(1, -1),
    ]
    print("upstream field sizes:", {
        name: {"shape": list(t.shape), "dtype": str(t.dtype), "numel": t.numel()}
        for name, t in zip(
            ("k_packed", "k_s_col", "k_zp", "k_s_row",
             "v_packed", "v_s_col", "v_s_row", "v_zp"),
            fields,
        )
    })
    record = torch.cat(fields, dim=1).squeeze(0)
    if record.numel() != cfg.tile_bytes:
        raise RuntimeError(f"record size mismatch: {record.numel()} != {cfg.tile_bytes}")
    if cfg.tile_bytes_aligned > cfg.tile_bytes:
        record = torch.nn.functional.pad(record, (0, cfg.tile_bytes_aligned - cfg.tile_bytes))

    arrays = {
        "k_raw_f32": as_numpy(k_raw),
        "v_raw_f32": as_numpy(v_raw),
        "hadamard_f16": as_numpy(h),
        "k_rot_f16": as_numpy(k_rot),
        "v_rot_f16": as_numpy(v_rot),
        "k_bal_f32": as_numpy(k_bal[0]),
        "k_sinkhorn_s_col_f32": as_numpy(k_sc[0, 0]),
        "k_sinkhorn_s_row_f32": as_numpy(k_sr[0, :, 0]),
        "v_bal_f32": as_numpy(v_bal[0]),
        "v_sinkhorn_s_col_f32": as_numpy(v_sc[0, 0]),
        "v_sinkhorn_s_row_f32": as_numpy(v_sr[0, :, 0]),
        "k_codes_u8": as_numpy(unpack_lowbit(k_out["q_packed_uint8"][0], g, 4)),
        "v_codes_u8": as_numpy(unpack_lowbit(v_out["q_packed_uint8"][0], d, 2)),
        "k_s_col_f16": as_numpy(k_out["s_col_K"][0]),
        "k_zp_f16": as_numpy(k_out["zp_K"][0]),
        "k_s_row_f16": as_numpy(k_out["s_row_K"][0]),
        "v_s_col_f16": as_numpy(v_out["s_col_V"][0]),
        "v_s_row_f16": as_numpy(v_out["s_row_V"][0]),
        "v_zp_f16": as_numpy(v_out["zp_V"][0]),
        "record_u8": as_numpy(record),
    }
    args.output.parent.mkdir(parents=True, exist_ok=True)
    np.savez_compressed(args.output, **arrays)
    digest = hashlib.sha256(args.output.read_bytes()).hexdigest()
    manifest = {
        "source_commit": args.source_commit,
        "head_dim": d,
        "group": g,
        "key_bits": 4,
        "value_bits": 2,
        "sinkhorn_iters": args.iterations,
        "raw_tile_bytes": cfg.tile_bytes,
        "aligned_tile_bytes": cfg.tile_bytes_aligned,
        "device": str(device),
        "fixture": args.output.name,
        "sha256": digest,
        "arrays": {name: {"shape": list(value.shape), "dtype": str(value.dtype)}
                   for name, value in arrays.items()},
    }
    manifest_path = args.output.with_suffix(args.output.suffix + ".json")
    manifest_path.write_text(json.dumps(manifest, indent=2) + "\n")
    print(json.dumps(manifest, indent=2))
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
