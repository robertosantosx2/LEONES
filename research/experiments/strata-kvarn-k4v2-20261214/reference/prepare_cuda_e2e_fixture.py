#!/usr/bin/env python3
"""Export raw K/V and canonical record from the pinned upstream golden NPZ."""
from __future__ import annotations
import argparse
from pathlib import Path
import numpy as np

def main() -> int:
    ap = argparse.ArgumentParser()
    ap.add_argument("--npz", type=Path, required=True)
    ap.add_argument("--output-dir", type=Path, required=True)
    args = ap.parse_args()
    args.output_dir.mkdir(parents=True, exist_ok=True)
    with np.load(args.npz) as z:
        k = np.asarray(z["k_raw_f32"], dtype="<f2")
        v = np.asarray(z["v_raw_f32"], dtype="<f2")
        record = np.asarray(z["record_u8"], dtype=np.uint8).reshape(-1)
    expected_shape = (128, 256)
    if k.shape != expected_shape or v.shape != expected_shape:
        raise RuntimeError(f"expected raw K/V shape {expected_shape}, got K={k.shape}, V={v.shape}")
    if not np.isfinite(k).all() or not np.isfinite(v).all():
        raise RuntimeError("raw K/V fixture contains non-finite values")
    if record.size != 32768:
        raise RuntimeError(f"expected 32768-byte record, got {record.size}")
    k.tofile(args.output_dir / "k_raw_f16.bin")
    v.tofile(args.output_dir / "v_raw_f16.bin")
    record.tofile(args.output_dir / "record_expected_u8.bin")
    print("exported raw K/V [128,256] FP16 inputs and canonical 32768-byte record")
    return 0

if __name__ == "__main__":
    raise SystemExit(main())
