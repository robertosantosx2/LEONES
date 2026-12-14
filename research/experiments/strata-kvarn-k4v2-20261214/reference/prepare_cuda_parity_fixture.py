#!/usr/bin/env python3
"""Export the pinned upstream NPZ into raw files consumed by the CUDA parity harness."""
from __future__ import annotations
import argparse
from pathlib import Path
import numpy as np

PAGES = (0, 1, 15, 30, 31)
D, G, HEADS = 256, 128, 2
OFF = {"k_packed":0, "k_s_col":16384, "k_zp":16896, "k_s_row":17408,
       "v_packed":17664, "v_s_col":25856, "v_s_row":26368, "v_zp":26624}
RECORD_BYTES = 32768

def write(path: Path, array: np.ndarray) -> None:
    np.asarray(array).tofile(path)

def main() -> int:
    ap=argparse.ArgumentParser()
    ap.add_argument("--npz",type=Path,required=True)
    ap.add_argument("--output-dir",type=Path,required=True)
    a=ap.parse_args()
    a.output_dir.mkdir(parents=True,exist_ok=True)
    with np.load(a.npz) as z:
        write(a.output_dir/"k_input_f16.bin",z["k_raw_f32"].astype("<f2"))
        write(a.output_dir/"v_input_f16.bin",z["v_raw_f32"].astype("<f2"))
        write(a.output_dir/"k_expected_f16.bin",z["k_rot_f16"].astype("<f2"))
        write(a.output_dir/"v_expected_f16.bin",z["v_rot_f16"].astype("<f2"))
        record=np.asarray(z["record_u8"],dtype=np.uint8).reshape(-1)
    if record.size != RECORD_BYTES:
        raise RuntimeError(f"expected {RECORD_BYTES} record bytes, got {record.size}")
    write(a.output_dir/"records_2heads.bin",np.tile(record,(HEADS,1)))
    def half(field: str, count: int) -> np.ndarray:
        return np.frombuffer(record, dtype="<f2", count=count, offset=OFF[field]).astype(np.float32)
    k_sc=half("k_s_col",D); k_zp=half("k_zp",D); k_sr=half("k_s_row",G)
    v_sc=half("v_s_col",D); v_sr=half("v_s_row",G); v_zp=half("v_zp",G)
    kpack=record[OFF["k_packed"]:OFF["k_s_col"]]
    vpack=record[OFF["v_packed"]:OFF["v_s_col"]]
    for page in PAGES:
        expected_k=np.empty((HEADS,4,D),dtype="<f2")
        expected_v=np.empty((HEADS,4,D),dtype="<f2")
        for h in range(HEADS):
            for local in range(4):
                t=page*4+local
                for d in range(D):
                    kb=int(kpack[d*(G//2)+t//2])
                    kq=(kb >> (4 if t&1 else 0)) & 15
                    expected_k[h,local,d]=np.float16(np.float32((np.float32(kq)*k_sc[d]+k_zp[d])*k_sr[t]))
                    vb=int(vpack[t*(D//4)+d//4])
                    vq=(vb >> ((d&3)*2)) & 3
                    expected_v[h,local,d]=np.float16(np.float32((np.float32(vq)*v_sr[t]+v_zp[t])*v_sc[d]))
        write(a.output_dir/f"page_{page}_k_expected_f16.bin",expected_k)
        write(a.output_dir/f"page_{page}_v_expected_f16.bin",expected_v)
    print(f"exported FWHT inputs/expectations and {len(PAGES)} selected pages x {HEADS} heads")
    return 0
if __name__=="__main__":
    raise SystemExit(main())
