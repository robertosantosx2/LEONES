# Strata PR #9539 — RTX 3050 DMA and zero-copy validation

**Date:** 2026-12-12  
**Repository under test:** `Niko1221/Strata`  
**PR:** https://github.com/Niko1221/Strata/pull/9539  
**Audited head:** `b3ac1eb37f697aeb4928dab2a84b634c8472b424`  
**Parent:** `7db50583baa0cb355bcb156cd51651260c771546`

## Scope

This record covers an isolated build and selected regression tests for the PR's two opt-in features:

- `STRATA_ADAPT_FETCH_DMA=1`: adaptive expert fetch uses the DMA-backed path, including direct writes to eligible cache slots via `dst2`.
- `STRATA_ZERO_COPY_COMBINE=1`: the combine kernel may read CPU-miss rows from pinned/mapped host memory rather than first copying them into a device-side `parts_out` buffer.

Zero-copy does not eliminate data movement: GPU reads from mapped host memory still traverse the host/device interconnect. Benefit depends on PCIe behavior, batch width, and CPU-miss rows.

## Hardware and build

- MSI Thin 15 B12UC
- NVIDIA GeForce RTX 3050 Laptop, 4 GB, GA107M, compute capability `sm_86`
- CUDA toolkit 13.4.92; driver 580.196.07
- GNU 15.2; CMake/Ninja; Release; CUDA architecture 86
- Isolated worktree: `~/Strata-pr9539-sm86`
- Isolated build directory: `~/Strata-pr9539-sm86/build-msi-sm86-pr9539`
- Exact audited HEAD above; detached worktree clean during validation

CMake configure passed. The build completed **993/993 targets**, exit code 0. The optional expert arena load test was not registered because `pack/full/experts.bin` was absent.

## Selected CTest results

| Configuration | Tests | Result |
|---|---:|---|
| Both flags OFF | 8 | PASS |
| DMA ON, zero-copy OFF | 7 | PASS |
| DMA OFF, zero-copy ON | 7 | PASS |
| Both flags ON | 7 | PASS |

Logs were retained under:

- `~/logs/pr9539-tests-off`
- `~/logs/pr9539-tests-dma-on`
- `~/logs/pr9539-tests-zero-copy-on`
- `~/logs/pr9539-tests-both-on`

These are selected subsets, not the complete 506-test CTest suite. Passing them demonstrates build/regression compatibility for the selected tests; it does not prove that the new runtime branches were entered, end-to-end inference parity, or a performance gain.

## Test-coverage limitation

The existing `engine/tests/core/dma_batch_parity.cu` exercises `copy_expert_blobs()` with synthetic pinned buffers. It does **not** call `Verifier::fetch_dma()` and therefore does not cover the direct-`dst2` submission loop or its mixed direct/staging behavior.

Likewise, the selected grouped/native and verification tests do not by themselves prove that the mapped-host zero-copy combine branch was entered.

## Code-review finding: unchecked immediate DMA submission result

In `engine/src/core/verify.cpp`, within `Verifier::fetch_dma()`, the `batch_mode == 0 || has_admit` branch submits uploads using:

```cpp
cudaMemcpyAsync(dst, src[i], bytes, cudaMemcpyHostToDevice, v->copy_);
```

The returned `cudaError_t` is not checked before execution proceeds to:

```cpp
v->raise_flag_b_ordered(want);
```

This is a concrete concern for an **immediate submission error**: if a copy is rejected synchronously and is not queued, the code may still publish flag B. A consumer could then observe a slot that was not populated by that submission. The concern also applies to batches mixing direct `dst2` and staging uploads.

The nearby `copy_expert_blobs()` path checks its returned status, which makes the missing check in this loop notable.

This finding is deliberately narrow: it does not assert that every asynchronous execution failure follows the same path.

### Recommended remediation and tests

1. Check every immediate `cudaMemcpyAsync()` return value.
2. Fail closed before publishing flag B if any submission fails.
3. Ensure slot validity is not published after a failed transfer.
4. Add injectable submission-failure tests for:
   - ordinary staging uploads;
   - direct `dst2` uploads;
   - mixed direct and staging batches;
   - proof that flag B is not published after a failed submission.
5. Add runtime-path tests that prove the mapped-host zero-copy combine branch is entered and verify output parity for CPU-miss plus GPU-hit cases.

## Recommendation

Keep both optimizations opt-in until the submission failure path is handled and tested, the new runtime paths are explicitly exercised, and end-to-end inference parity and controlled performance measurements are available.

No performance claim is made by this report. No inference-quality or throughput result was measured.

## Source references

- PR: https://github.com/Niko1221/Strata/pull/9539
- Audited `verify.cpp`: https://github.com/Niko1221/Strata/blob/b3ac1eb37f697aeb4928dab2a84b634c8472b424/engine/src/core/verify.cpp#L5720-L5748
- DMA parity test: https://github.com/Niko1221/Strata/blob/b3ac1eb37f697aeb4928dab2a84b634c8472b424/engine/tests/core/dma_batch_parity.cu
- Native CUDA MoE kernels: https://github.com/Niko1221/Strata/blob/b3ac1eb37f697aeb4928dab2a84b634c8472b424/engine/src/kernels/cuda/native_moe.cu
- Adaptive fetch configuration: https://github.com/Niko1221/Strata/blob/b3ac1eb37f697aeb4928dab2a84b634c8472b424/engine/src/program/generate.cpp
