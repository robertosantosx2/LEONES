# KVarN mapped-pinned CUDA QSA runtime — native SM86 evidence

Date: 2026-12-16

Status: **PASS on physical MSI RTX 3050 Laptop (SM86)**.

## Reproduction

From the isolated worktree at `~/leones-kvarn-k4v2-validation`:

```sh
bash scripts/run_kvarn_cuda_qsa_pinned_runtime.sh
```

The worktree was created from `origin/research/strata-kvarn-k4v2-design-2026-12-14` at commit `14a9492341c40db7c6ef5ec209bcbf2d37713dd3`, the merge commit for PR #385. The original `~/leones-work/LEONES` checkout was not switched or modified; it contained unrelated TensorFold work.

## Observed terminal result

```text
nvcc: NVIDIA (R) Cuda compiler driver
Cuda compilation tools, release 13.4, V13.4.92
KVarN CUDA pinned tile runtime: PASS; bytes=65536; checksum=8355840
```

The runner compiles with `-std=c++17 -arch=sm_86` and executes the resulting binary. This is a successful device execution, not a compile-only CI result or the test's exit-77 SKIP path.

## What this evidence establishes

On the reference SM86 device, the test successfully exercised:
- real `cudaHostAllocMapped | cudaHostAllocPortable` allocation and `cudaHostGetDevicePointer` alias acquisition;
- a 64 KiB canonical record read through the mapped device alias;
- cross-stream ordering for canonical publication, refill, page-table visibility and attention;
- deterministic checksum verification (`8355840`);
- same-tile writer exclusion while a reader lease is active and writer admission after attention completion;
- cancellation/drain after refill submission but before its completion event is recorded.

## Explicit limits

This validates the LEONES eager-path CUDA adapter and its mapped-pinned event/lease composition. It does **not** establish integration with Strata's production CLOCK resolver, page-table or attention implementation; CUDA Graph capture/replay safety; multi-request concurrency; model quality; or performance. Those remain separate gates. The pinned KVarN upstream reference remains `9ae9c427b5e44bd1fc78161cf2a0ef4794ddb428`.

Related implementation: [PR #385](https://github.com/robertosantosx2/LEONES/pull/385).
