# Qwen3-8B CPU-only AVX2 vs AVX-VNNI — 10x512 paired campaign

**Date:** 2026-11-30  
**Status:** prepared in GitHub; awaiting CI and then one controlled MSI run  
**Branch:** `research/llm-asm-qwen8b-2026-11-30`

## Objective

Repeat the Qwen3-4B paired AVX2 / AVX-VNNI methodology on the real Qwen3-8B Q8_0 ASMBIN, keeping the exact **2,048-token context** used by the Qwen3-4B 10x512 campaign. This is a CPU-only experiment. No GPU, CUDA, cuBLAS, or accelerator path is permitted.

The comparison isolates the AVX2 baseline from the AVX-VNNI kernel while holding model, prompt, context, thread count, FAST_Q8 mode, and runtime patches constant.

## Fixed campaign protocol

| Parameter | Value |
|---|---:|
| Model | Qwen3-8B Q8_0 ASMBIN v2 |
| Model SHA-256 | `7ec60f1784797259fad13e13339f342a9fb84881cc9dd6ac4513b7777d0a5c5f` |
| Upstream source | `48feccbfd57cb669440f31ff64958d95bb8b848e` |
| Variants | AVX2 vs AVX-VNNI |
| Build mode | `FAST_Q8=1` for both |
| Measured design | 10 paired rounds = 10 AVX2 + 10 VNNI |
| Warmups | 1 AVX2 + 1 VNNI, excluded |
| Turns per process | 2 |
| Generation cap | 512 tokens per turn |
| Generated tokens | 1,024 per process; 20,480 across the 20 measured processes |
| Context capacity | **2,048 tokens (same as Qwen3-4B)** |
| Threads | 4 |
| CPU affinity | `taskset -c 4-7` |
| Per-process timeout | 1,200 seconds |
| Execution priority | detached, `nice 10`, `ionice -c 2 -n 7` |

The two Spanish prompts reproduce the exact Qwen3-4B campaign wording, changing only `4.000 millones` to `8.000 millones` and `Qwen3-4B` to `Qwen3-8B`. Each variant receives the same `chat.input`, including both turns and final `/quit`. The expected prompt token counts are captured and checked per run.

Pair order alternates to reduce systematic order and thermal bias:

- Odd pairs: AVX2, then VNNI.
- Even pairs: VNNI, then AVX2.

The campaign is sequential; AVX2 and VNNI are never run concurrently.

## Exact workload parity with Qwen3-4B

The 8B campaign reproduces the Qwen3-4B `qwen3-4b-vnni-ab-10x512-r2` workload: 10 paired rounds, two chat turns, 512 generated tokens per turn, context 2,048, four threads and CPU affinity 4–7. The two prompts are the same Spanish prompts from the 4B `chat.input`; only the explicit model-size/model-name references change from 4B to 8B. The prompt wording, order, task, and `/quit` terminator remain unchanged.

The 4B reference input is archived at `benchmarks/evidence/qwen3-4b-vnni-ab-10x512-r2/chat.input`. This preserves a controlled comparison rather than introducing a new 4,096-token stress workload. Qwen3-8B's greater memory demand remains a preflight/runtime risk; the campaign stops if its resource floors are crossed.

## Build and variant provenance

Both binaries are built from the same pinned upstream source and receive the same two LEONES runtime patches:

1. ASMBIN structural validation before model initialization.
2. Independent untied LM-head pointer resolution.

The AVX2 binary uses the original upstream `shared/matmul.asm` and `shared/threads.asm`.

The AVX-VNNI binary substitutes the reviewed integration sources from the Qwen3-4B AVX-VNNI evidence bundle. Their Git blob identities are pinned by the runner:

- `matmul.asm`: `32b3ff6346491cbb249daeea27d1da671a33bc32`
- `threads.asm`: `405329b6c197e1a9f287bfe34aed5b20b8a9a37f`

The AVX2 and VNNI builds both use `FAST_Q8=1`. This is important: the comparison is AVX2 Q8 activation quantization against AVX-VNNI Q8 activation quantization, not FAST_Q8=0 versus FAST_Q8=1. The VNNI source retains the AVX2 fallback and performs runtime CPU-feature detection.

The Qwen3-8B byte-112 `off_lm_head` format contract remains provisional. The runner therefore requires explicit `ALLOW_PROVISIONAL_LM_HEAD_CONTRACT=1` opt-in. The independent LM-head runtime path is the same in both variants.

## Safety and preflight gates

Before creating the detached worker, the runner verifies:

- Exact ASMBIN byte size and SHA-256.
- ASMBIN v2 manifest, tokenizer validity, and nonzero independent LM-head offset/extent.
- CPU exposes `avx_vnni`.
- CPU affinity 4–7 is available.
- At least 6 GiB `MemAvailable`.
- At least 8 GiB free swap.
- Exact pinned upstream commit.
- Exact VNNI integration source blobs.
- No GPU visibility: `CUDA_VISIBLE_DEVICES=""`, `NVIDIA_VISIBLE_DEVICES=void`.

Before and after every run it checks a runtime floor of 2 GiB available memory and 2 GiB free swap. The model SHA is checked after each run and at campaign end. Each process has a 20-minute timeout. Any failed build, malformed token marker, incomplete 512-token turn, memory-floor breach, or model-hash change stops the campaign and leaves the failure evidence in place.

## Captured measurements

Per process and per turn:

- Prompt token counts (required to match the 4B reference: 130 and 84) and generated token counts.
- Prefill milliseconds and tokens/second.
- Decode milliseconds and tokens/second.
- Wall-clock elapsed seconds.
- Peak RSS.
- Major and minor page faults.
- Swap-in and swap-out page deltas.
- Exit status.

Artifacts:

- `chat.input` and its SHA-256.
- AVX2 and VNNI binaries and their hashes.
- One directory per warmup and measured run, with stdout, stderr, and `time.txt`.
- `results.tsv`: 20 measured rows, retaining the Qwen3-4B column layout including swap-in/out pages.
- `paired.tsv`: 10 paired decode, prefill, and elapsed-time comparisons.
- `summary.txt`: means, medians, standard deviations, CV, aggregate prefill/decode throughput, paired differences, 95% confidence intervals, pair wins, swap activity, and the same no-win-if-CI-includes-zero interpretation rule.
- `run.state`, `run.log`, `run.pid`, and `SHA256SUMS`.

The effective total throughput is explicitly defined as 1,024 generated tokens divided by whole-process elapsed time. It is not mislabeled as decode-only throughput.

## Interpretation boundaries

A successful campaign can establish a repeatable, paired end-to-end difference between these two experimental CPU binaries under this exact model, context, and workload. It does not by itself establish upstream acceptance, universal AVX-VNNI gains, logits parity, general answer quality, bare-metal compatibility, or validity of the provisional byte-112 format contract.

The prior 8B functional inference was built with `FAST_Q8=0`; this campaign uses `FAST_Q8=1` in both variants. Results must be reported as a new configuration, not as a direct speedup over the earlier 3.33 tok/s decode observation.

## Runner

`tools/run_qwen3_8b_avx2_vnni_ab_10x512_msi.sh`

The runner prepares both binaries from GitHub sources, validates the local model, then launches the campaign detached at low priority. It does not download, rewrite, or quantize model weights.

## MSI handoff gate

Do not start the long campaign until GitHub Actions has passed the shell syntax check and AVX-VNNI FAST_Q8=1 build step. After that, the only required MSI action is to download this runner from the branch and launch it with the explicit provisional-contract acknowledgement. The script prints the PID, job directory, log, and state paths immediately.

