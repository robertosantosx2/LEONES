"""Chunk-bounded Q8_0 row quantizer matching the pinned llm.asm exporter."""
from __future__ import annotations

import numpy as np

Q8_MAX_K = 16384


def quantize_q8_rows_chunk(matrix: np.ndarray, scale_dtype: str = "fp16") -> bytes:
    """Quantize one bounded [rows, K] FP32 chunk to the upstream row-split layout.

    The caller owns chunking and source conversion. This function never receives
    a whole model tensor unless the caller deliberately chooses that chunk size.
    """
    if not isinstance(matrix, np.ndarray) or matrix.ndim != 2:
        raise ValueError("matrix chunk must be a 2D NumPy array")
    if matrix.dtype != np.float32:
        raise ValueError("matrix chunk must already be FP32")
    rows, k = matrix.shape
    if rows <= 0 or k <= 0 or k % 32:
        raise ValueError("matrix chunk must have rows > 0 and K a positive multiple of 32")
    if k > Q8_MAX_K:
        raise ValueError(f"K={k} exceeds Q8_MAX_K={Q8_MAX_K}")
    if scale_dtype not in ("fp16", "fp32"):
        raise ValueError(f"unsupported scale_dtype: {scale_dtype}")

    blocks = matrix.reshape(rows, k // 32, 32)
    amax = np.max(np.abs(blocks), axis=2)
    scale_f32 = np.where(
        amax > 0.0, amax / np.float32(127.0), np.float32(0.0)
    ).astype(np.float32)

    if scale_dtype == "fp16":
        scale_f16 = scale_f32.astype(np.float16)
        scale_eff = scale_f16.astype(np.float32)
        inv_scale = np.where(
            scale_eff > 0.0, np.float32(1.0) / scale_eff, np.float32(0.0)
        ).astype(np.float32)
        quantized = np.clip(
            np.rint(blocks * inv_scale[:, :, None]), -127, 127
        ).astype(np.int8)
        scale_bytes = scale_f16.astype("<f2").view(np.uint8).reshape(rows, (k // 32) * 2)
    else:
        inv_scale = np.where(
            scale_f32 > 0.0, np.float32(1.0) / scale_f32, np.float32(0.0)
        ).astype(np.float32)
        quantized = np.clip(
            np.rint(blocks * inv_scale[:, :, None]), -127, 127
        ).astype(np.int8)
        scale_bytes = scale_f32.astype("<f4").view(np.uint8).reshape(rows, (k // 32) * 4)

    packed = np.concatenate(
        [quantized.reshape(rows, k).view(np.uint8), scale_bytes], axis=1
    )
    return packed.tobytes()
