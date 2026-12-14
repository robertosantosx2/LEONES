# KVarN K4V2 CPU reference — LEONES

**State (2026-12-14):** C++17 self-tests PASS on GCC and Clang. The pinned upstream fixture was generated successfully in [GitHub Actions run #21](https://github.com/robertosantosx2/LEONES/actions/runs/49240354295). Artifact: `kvarn-k4v2-upstream-golden` (ID `16729690009`, 598,200 bytes; expires 2027-01-13). NPZ SHA-256: `d72dc271bcf3ea81b2e1e0730a3510b436ab3567ac6cbe5df45b7b0fb2b29e4b`. **C++ versus upstream parity has not yet been tested.**  
**Preset:** `kvarn_k4v2_g128`, `D=256`, `G=128`, `K_BITS=4`, `V_BITS=2`, `sinkhorn_iters=8`.

## Files

- `kvarn_k4v2_reference.hpp`: tile-level K4V2 transform, packing, metadata and reconstruction.
- `kvarn_k4v2_reference_test.cpp`: deterministic synthetic tile, layout assertions, FP16 conversion tests, packing-order tests, deterministic serialization and reconstruction metrics.
- `CMakeLists.txt`: standalone C++17 test and golden-comparator targets.
- `kvarn_k4v2_golden_compare.cpp`: field-level C++ comparator against upstream golden arrays and serialized record.
- `compare_upstream_golden.py`: temporary binary bridge from NPZ to the C++ comparator.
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

1. An upstream golden fixture now exists, but no C++ comparison has been completed. The synthetic test remains internal consistency/layout coverage, not byte-for-byte upstream parity.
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

The NPZ contains raw and rotated K/V, Hadamard matrix, Sinkhorn-balanced tiles and scales, unpacked integer codes, FP16 metadata, and the final aligned storage record. A JSON manifest records shapes, dtypes, source commit, byte counts and SHA-256. The GitHub Actions `upstream-golden` job generates this fixture from the pinned source commit and uploads it as the `kvarn-k4v2-upstream-golden` artifact. Run #21 completed successfully. The artifact contains 20 arrays: raw K/V, FP16 Hadamard and rotated K/V, Sinkhorn balanced matrices and factors, unpacked K4/V2 codes, FP16 metadata, and the 32,768-byte aligned record. Manifest: D=256, G=128, K4/V2, 8 iterations, raw=26,880 bytes, aligned=32,768 bytes, CPU device. NPZ SHA-256: `d72dc271bcf3ea81b2e1e0730a3510b436ab3567ac6cbe5df45b7b0fb2b29e4b`.

## Next gate

Generate the upstream fixture and compare the C++ implementation field-by-field before CUDA work. Numerical tolerances must account for the upstream FP16 GEMM and backend reduction order; no arbitrary quality threshold is accepted.


## CI debugging record

- Run #18 exposed a shape/broadcasting bug: Sinkhorn returned scale tensors shaped `[N,1,C]` and `[N,R,1]`, but the batched store helpers expected `[N,C]` and `[N,R]`. Concatenation expanded metadata and produced 353,024 bytes instead of 26,880.
- The generator now explicitly squeezes those singleton dimensions before calling the K/V store helpers.
- Run #21 confirms the corrected generator produces the expected upstream record size and uploads the golden artifact. GCC and Clang jobs also pass in that run.
- This is fixture-generation success only. No parity claim is made until the C++ reference consumes the same fixture and compares intermediate tensors, metadata, packed codes and final bytes.


## C++ golden comparison

The comparator is built as `kvarn_k4v2_golden_compare` by the standalone CMake project. The Python bridge reads the NPZ and writes little-endian arrays into a temporary directory, then passes that directory to the C++ executable. It reports Hadamard and rotation differences, K/V Sinkhorn balanced tensors and factors, quantized-code mismatch count, per-field FP16 metadata mismatches, and final serialized-record byte mismatches (including aligned padding). The comparator gates numerical intermediates with explicit tolerances and requires exact equality for packed codes, metadata bit patterns, and the complete 32 KiB record. The GitHub Actions `upstream-golden` job now runs this comparison before uploading the fixture. The first comparator run revealed a test-harness orientation error: upstream's exposed rotated K tensor is `[G,D]`, whereas the K store contract is `[D,G]`. The comparator initially failed to transpose that fixture array; this made K rotation/Sinkhorn appear dramatically different while V rotation and all V Sinkhorn values matched. The comparator now transposes K explicitly before comparing and encoding. The corrected run is pending; no parity result is claimed yet.
