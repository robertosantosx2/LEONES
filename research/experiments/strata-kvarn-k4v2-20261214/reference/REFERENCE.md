# KVarN K4V2 CPU reference — LEONES

**State:** initial C++17 implementation; GCC and Clang builds/tests PASS in [GitHub Actions run #15](https://github.com/robertosantosx2/LEONES/actions/runs/49239228997). The workflow now also checks out the pinned Huawei source and generates a CPU-only upstream golden artifact. Numerical comparison is still pending.  
**Preset:** `kvarn_k4v2_g128`, `D=256`, `G=128`, `K_BITS=4`, `V_BITS=2`, `sinkhorn_iters=8`.

## Files

- `kvarn_k4v2_reference.hpp`: tile-level K4V2 transform, packing, metadata and reconstruction.
- `kvarn_k4v2_reference_test.cpp`: deterministic synthetic tile, layout assertions, FP16 conversion tests, packing-order tests, deterministic serialization and reconstruction metrics.
- `CMakeLists.txt`: standalone C++17 test target.
- `../../../../.github/workflows/kvarn-reference.yml`: GCC/Clang GitHub Actions job.

## Build and run

```sh
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build --parallel 2
ctest --test-dir build --output-on-failure
```

CPU-only; no CUDA, PyTorch, vLLM or Strata dependency.

## Implemented semantics

- Normalized Sylvester Hadamard matrix.
- Rotate-on-write: cast K/V and H to FP16, multiply by H, and round scratch output to FP16. K layout is `[D,G] = (K @ H).T`; V layout is `[G,D] = V @ H`.
- Log-domain Sinkhorn: alternating column/row sample-standard-deviation normalization, upstream clipping and best-so-far selection.
- K per-channel asymmetric RTN at 4 bits; V per-token asymmetric RTN at 2 bits.
- Upstream scale/zero-point absorption.
- K packing: two values per byte, even token in low nibble. V packing: four values per byte, first channel in the least-significant two bits.
- Little-endian IEEE binary16 metadata, exact field ordering, aligned tile allocation and inverse reconstruction.
- For `D=256,G=128`: 26,880 raw bytes and 32,768 aligned bytes per head/tile.

## Explicit limitations

1. No upstream golden fixture has been imported. The synthetic test is internal consistency/layout coverage, not byte-for-byte upstream parity.
2. CPU FP32 reductions and summation order may differ from PyTorch/Triton and cuBLAS, even though rotate-on-write models FP16 operands/output.
3. Optional `KVARN_RTN_QUANTILE` clipping is not implemented; default min/max RTN only.
4. Only K4V2 is implemented; do not infer general bit-width or arbitrary-shape support.
5. Sink/tail pools, partial tiles, QSA paging, CUDA Graphs, host/device coherence and model quality are outside this tile reference.

## Upstream golden fixture generator

`generate_upstream_golden.py` creates a deterministic NPZ fixture using the pinned KVarN/vLLM Python implementation. Run it in the dependency environment of the pinned KVarN checkout:

```sh
python research/experiments/strata-kvarn-k4v2-20261214/reference/generate_upstream_golden.py \
  --kvarn-root /path/to/KVarN \
  --device cpu \
  --output /tmp/kvarn_k4v2_golden.npz
```

The NPZ contains raw and rotated K/V, Hadamard matrix, Sinkhorn-balanced tiles and scales, unpacked integer codes, FP16 metadata, and the final aligned storage record. A JSON manifest records shapes, dtypes, source commit, byte counts and SHA-256. The GitHub Actions `upstream-golden` job generates this fixture from the pinned source commit and uploads it as the `kvarn-k4v2-upstream-golden` artifact. The artifact has not yet been compared against the C++ reference.

## Next gate

Generate the upstream fixture and compare the C++ implementation field-by-field before CUDA work. Numerical tolerances must account for the upstream FP16 GEMM and backend reduction order; no arbitrary quality threshold is accepted.
