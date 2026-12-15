#!/usr/bin/env python3
"""Export upstream Sinkhorn outputs and canonical record for CUDA pack parity."""
from __future__ import annotations
import argparse
from pathlib import Path
import numpy as np

def write(path: Path, value: np.ndarray) -> None:
    np.asarray(value).tofile(path)

def main() -> int:
    ap = argparse.ArgumentParser()
    ap.add_argument("--npz", type=Path, required=True)
    ap.add_argument("--output-dir", type=Path, required=True)
    args = ap.parse_args()
    args.output_dir.mkdir(parents=True, exist_ok=True)
    with np.load(args.npz) as z:
        fields = {
            "k_balanced_f32.bin": z["k_bal_f32"],
            "k_s_col_f32.bin": z["k_sinkhorn_s_col_f32"],
            "k_s_row_f32.bin": z["k_sinkhorn_s_row_f32"],
            "v_balanced_f32.bin": z["v_bal_f32"],
            "v_s_col_f32.bin": z["v_sinkhorn_s_col_f32"],
            "v_s_row_f32.bin": z["v_sinkhorn_s_row_f32"],
        }
        record = np.asarray(z["record_u8"], dtype=np.uint8).reshape(-1)
    for name, value in fields.items():
        write(args.output_dir / name, np.asarray(value, dtype="<f4"))
    if record.size != 32768:
        raise RuntimeError(f"expected 32768-byte record, got {record.size}")
    write(args.output_dir / "record_expected_u8.bin", record)
    print("exported upstream balanced K/V tensors, Sinkhorn factors and 32768-byte record")
    return 0

if __name__ == "__main__":
    raise SystemExit(main())
