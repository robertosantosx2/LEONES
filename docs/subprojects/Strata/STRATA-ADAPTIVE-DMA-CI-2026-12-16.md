# Strata Adaptive DMA CI gate (2026-12-16)

The LEONES workflow `.github/workflows/strata-adaptive-dma-check.yml` checks out the Strata fork branch `research/adaptive-gguf-mmap-impl-20261214` (fork PR #12 head) and performs:

1. Negative configuration checks for CPU-only, SYCL and HIP.
2. CUDA 13.0 configuration for SM86 with `STRATA_PR9539_CUDA_FILE_PIN=ON`.
3. Verification of the feature status and compile definition.
4. Compilation of the Strata engine and `dma_batch_parity`.

This is a hosted compile/configuration gate only. It does not execute the parity binary and does not prove a GPU runtime path, event completion, GGUF inference, or performance improvement.

The workflow is triggered by changes to the KVarN source-audit/reference paths on the LEONES KVarN integration branch after the workflow is merged into LEONES main. The fork's own Actions currently return no workflow runs for PRs #9–#12, so LEONES is the hosted CI control plane for this lane.

Related:
- LEONES execution issue #413.
- Strata fork PRs #9–#12.
- Upstream PR #9675 (PR9539 implementation line).


The hosted gate uses an ubuntu-24.04 runner with Docker and runs the CUDA toolkit container explicitly. It is compile/configuration-only and must not be reported as a GPU runtime pass.


PR #431 triggers the post-merge CUDA 13.0 / SM86 compile gate against the pinned Strata fork PR #12 head.
