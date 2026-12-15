#!/usr/bin/env python3
"""Export rotated FP16 tiles and pinned upstream Sinkhorn outputs for CUDA parity."""
from __future__ import annotations
import argparse
from pathlib import Path
import numpy as np

def put(root: Path, name: str, value: np.ndarray) -> None:
    np.asarray(value, dtype="<f4").tofile(root / name)

def main() -> int:
    ap=argparse.ArgumentParser()
    ap.add_argument("--npz",type=Path,required=True)
    ap.add_argument("--output-dir",type=Path,required=True)
    a=ap.parse_args()
    a.output_dir.mkdir(parents=True,exist_ok=True)
    with np.load(a.npz) as z:
        # Upstream fixture exposes K rotation as [G,D]; the K store consumes [D,G].
        put(a.output_dir,"k_input_f32.bin",z["k_rot_f16"].T.astype(np.float32))
        put(a.output_dir,"k_balanced_expected_f32.bin",z["k_bal_f32"])
        put(a.output_dir,"k_s_col_expected_f32.bin",z["k_sinkhorn_s_col_f32"])
        put(a.output_dir,"k_s_row_expected_f32.bin",z["k_sinkhorn_s_row_f32"])
        put(a.output_dir,"v_input_f32.bin",z["v_rot_f16"].astype(np.float32))
        put(a.output_dir,"v_balanced_expected_f32.bin",z["v_bal_f32"])
        put(a.output_dir,"v_s_col_expected_f32.bin",z["v_sinkhorn_s_col_f32"])
        put(a.output_dir,"v_s_row_expected_f32.bin",z["v_sinkhorn_s_row_f32"])
    print("exported K[256,128] and V[128,256] rotated inputs plus upstream Sinkhorn outputs")
    return 0
if __name__=="__main__":
    raise SystemExit(main())
