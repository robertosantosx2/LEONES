# WYN + GSQ-RCO MTP Runtime Smoke — 2026-12-13

## Result

**PASS — functional MTP drafting and verifier acceptance observed with Watch Your Norms enabled at runtime K=4.**

This is the first confirmed runtime run in this workstream where the matched GSQ-RCO MTP drafter remained loaded and produced proposals accepted by the verifier. It is a short smoke test, not a performance benchmark.

## Configuration

- Runtime: Strata executable, CUDA SM86, NVIDIA RTX 3050 Laptop 4 GiB.
- Geometry/model: Q4Lite; Qwen4-35B-A3B GSQ-RCO IQ3_XXS trunk40, with matching PLE and expert profile.
- WYN: `--moe-top-k 4 --moe-topk-norm-calibration token_alpha` (training K=8).
- Draft source: `--mtp <mtp-rt-blk40> --draft mtp`.
- Prompt lookup disabled: `--suffix-draft 0`.
- MTP cap: `--mtp-max-t 2`; verifier window: `--spec 2`.
- Generation: 16 tokens; `STRATA_MTP_KEEP=1` was required to retain the draft layer under VRAM pressure.
- ADAPT_FETCH remained enabled. Strata explicitly warns this mode does not produce bit-for-bit identical text.

## Observed evidence

- Process exit code: 0.
- Log: `~/logs/strata-wyn-mtp-gsq/mtp-smoke-k4-keep/mtp-smoke.log`.
- MTP loaded: native Q4_K/Q4_K, 499 MiB VRAM (experts 432 MiB, dense 61 MiB).
- MTP draft head: 106,299 tokens, 170.3 MiB.
- Verifier successfully captured 1-token and 2-token windows.
- Speculation: 11 rounds; 10 drafts proposed; 6 accepted; acceptance 0.600; 1.55 tokens/round.
- MTP drafting cost: 19.278 ms/round over 10 rounds.
- Decode: 16 tokens in 5,256.5 ms (3.04 tok/s).
- Prefill: 49 tokens in 3,671.4 ms (13.35 tok/s).

## Resource constraint

The draft layer was retained, but the GPU remained memory-constrained. Strata moved the 397 MiB output head to pinned host memory and reported zero initial expert-cache slots, later reducing the cache to 130 slots. These conditions can affect throughput and must be considered in any performance comparison.

## Scope and limitations

This establishes functional integration of the recovered, matching MTP artifact with WYN runtime K=4 on this SM86 setup: MTP proposals were generated and accepted by the verifier. It does **not** establish a speedup, stable long-run acceptance, parity against K=8, or behavior on other Q4Lite paths. The 16-token sample is too short for performance conclusions. A longer run and a controlled K=8 identity comparison remain pending.

The prior run without `STRATA_MTP_KEEP=1` exited successfully but explicitly ran without the draft layer and reported 0/0 accepted drafts; it is not counted as an MTP validation.
