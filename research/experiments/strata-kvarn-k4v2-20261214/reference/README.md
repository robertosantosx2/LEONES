# KVarN K4V2 CPU reference — LEONES

**State:** initial implementation; source reviewed, compilation and execution not yet performed.  
**Target preset:** `kvarn_k4v2_g128`, `D=256`, `G=128`, `K_BITS=4`, `V_BITS=2`, `sinkhorn_iters=8`.

## Files

- `kvarn_k4v2_reference.hpp`: standalone C++17 reference for the tile-level K/V transforms, packed record layout, FP16 metadata conversion, and reconstruction.
- `kvarn_k4v2_reference_test.cpp`: deterministic synthetic tile, layout/offset assertions, binary16 rounding checks, packing-order checks, deterministic serialization, finite reconstruction metrics.
- `CMakeLists.txt`: minimal standalone test target.

## Build and run

```sh
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build --parallel 2
ctest --test-dir build --output-on-failure
```

This is a low-resource CPU-only target. No CUDA, PyTorch, vLLM, or Strata dependency is required.

## Implemented semantics

- Inputs are expected to be **already Hadamard-rotated**. The upstream rotation is an external GEMM and is deliberately not approximated here.
- K input layout is row-major `[D,G]`; V input layout is row-major `[G,D]`.
- Sinkhorn follows the upstream log-domain alternating column/row sample-standard-deviation normalization, clipping and best-so-far selection.
- K performs per-channel RTN at 4 bits; V performs per-token RTN at 2 bits.
- Scale and zero-point absorption follows the upstream batched store equations.
- K codes are packed two per byte (even token in low nibble); V codes are packed four per byte (first channel in least-significant two bits).
- Metadata is serialized as little-endian IEEE binary16 in the upstream field order.
- Dequantization reconstructs the rotated values using the upstream K and V equations.
- For `D=256,G=128`, raw tile bytes are 26,880; aligned allocation is 32,768 bytes.

## Explicit limitations — do not treat as upstream parity yet

1. **No upstream golden fixture has been imported.** Passing this test would establish internal consistency and layout assertions, not byte-for-byte equivalence with the Python/Triton implementation.
2. The external Hadamard/GEMM and its exact matrix/sign convention are not implemented.
3. The optional `KVARN_RTN_QUANTILE` percentile clipping path is not implemented. This reference covers the upstream default min/max path only.
4. Floating-point reduction order may differ from PyTorch/Triton. Compare intermediate scales, normalized tiles, quantized integers and FP16 metadata against pinned upstream golden vectors before claiming numerical parity.
5. The reference currently supports the K4V2 preset only. Do not infer general bit-width or arbitrary-shape support from the layout helper.
6. Sink/tail pools, incomplete tiles, QSA paging, CUDA Graphs, host/device coherence and model-level quality are not part of this tile reference.

## Required next gate

Generate deterministic fixtures from the pinned upstream KVarN revision for the exact batched K4V2 path, including:
- rotated input K/V tensors;
- balanced K/V tensors;
- Sinkhorn scales;
- integer quantized K/V values before packing;
- packed K/V bytes;
- FP16 metadata;
- reconstructed rotated K/V.

Then add fixture-driven C++ tests. Do not start CUDA kernels until these comparisons pass or any unavoidable FP32 reduction-order tolerances are documented.
