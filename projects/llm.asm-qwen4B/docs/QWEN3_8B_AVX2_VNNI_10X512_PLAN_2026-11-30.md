# Qwen3-8B CPU-only AVX2 vs AVX-VNNI — 10x512 paired campaign

**Date:** 2026-11-30  
**Status:** prepared in GitHub; awaiting CI and then one controlled MSI run  
**Branch:** `research/llm-asm-qwen8b-2026-11-30`

## Objective

Repeat the Qwen3-4B paired AVX2 / AVX-VNNI methodology on the real Qwen3-8B Q8_0 ASMBIN, expanding the context capacity from 2,048 to **4,096 tokens**. This is a CPU-only experiment. No GPU, CUDA, cuBLAS, or accelerator path is permitted.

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
| Context capacity | **4,096 tokens** |
| Threads | 4 |
| CPU affinity | `taskset -c 4-7` |
| Per-process timeout | 1,200 seconds |
| Execution priority | detached, `nice 10`, `ionice -c 2 -n 7` |

The two Spanish prompts retain the structure of the Qwen3-4B campaign, updated to ask about Qwen3-8B. Each variant receives the same `chat.input`, including the two turns and final `/quit`. The 4,096 value is the runtime context capacity, not a claim that every turn fills all 4,096 positions; actual prompt-token counts are captured per turn so occupancy is visible in the evidence.

Pair order alternates to reduce systematic order and thermal bias:

- Odd pairs: AVX2, then VNNI.
- Even pairs: VNNI, then AVX2.

The campaign is sequential; AVX2 and VNNI are never run concurrently.

## Why context 4,096

Qwen3-8B has 36 layers, 8 KV heads, head dimension 128, and BF16 KV elements. The theoretical K+V cache allocation at 4,096 tokens is:

`36 × 8 × 128 × 2 bytes × 2 (K and V) × 4,096 = 603,979,776 bytes`

That is approximately **576 MiB**. At 2,048 tokens it is approximately 288 MiB. The expansion therefore adds about 288 MiB of KV-cache capacity over the previous 4B protocol's context setting.

The prior Qwen3-8B functional inference at context 512 observed peak RSS of 7,891,476 KiB. Context 4,096 is a deliberate stress increase, not a claim that the 8B model has already passed this configuration.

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

- Prompt token counts and generated token counts.
- Prefill milliseconds and tokens/second.
- Decode milliseconds and tokens/second.
- Wall-clock elapsed seconds.
- Peak RSS.
- Major and minor page faults.
- Exit status.

Artifacts:

- `chat.input` and its SHA-256.
- AVX2 and VNNI binaries and their hashes.
- One directory per warmup and measured run, with stdout, stderr, and `time.txt`.
- `results.tsv`: 20 measured rows.
- `paired.tsv`: 10 paired elapsed-time comparisons.
- `summary.txt`: means, medians, standard deviations, CV, effective total throughput, prefill/decode rates, paired difference, 95% confidence interval, and pair wins.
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

