# Qwen3-8B bounded functional CPU inference — 2026-11-30

## Purpose

Move beyond the one-token loader smoke to a bounded natural-language generation using the real Qwen3-8B Q8_0 ASMBIN artifact. This remains a Linux x86-64 CPU-only test. No GPU, CUDA, or accelerator path is permitted.

## Fixed test

- Prompt: Spanish request to explain the main functions of an operating-system kernel, in concise points.
- Context: 512 tokens.
- Generation cap: 64 tokens.
- CPU threads: 4.
- Build: `make inference FAST_Q8=0`.
- Timeout: 1,800 seconds.
- Detached low-priority worker: `nice 10`, `ionice -c 2 -n 7`.
- Resource gate before launch: at least 5 GiB MemAvailable and 8 GiB free swap.
- Runtime success requires exit code 0, nonempty stdout, at least 8 generated token IDs, and unchanged model SHA-256.
- Captures stdout, stderr, token IDs, elapsed time, major faults, peak RSS, exact source commits and a SHA-256 summary.

## Interpretation

A PASS establishes a bounded natural-language generation through the provisional untied-LM-head Linux runtime. It does not establish reference-logit parity, semantic quality beyond manual inspection of this single response, sustained throughput, upstream format compatibility, or bare-metal loading above 4 GiB.

The ASMBIN byte-112 `off_lm_head` contract remains provisional and must be explicitly acknowledged when launching the runner. The profile remains planned; this test alone does not promote support status.

## Runner

`tools/run_qwen3_8b_cpu_inference_msi.sh`

The runner fetches the exact LEONES branch and pinned upstream commit, reapplies the reviewed runtime patches, builds CPU-only inference, validates the local artifact/manifest and runs detached. It does not download model weights or overwrite the model.
