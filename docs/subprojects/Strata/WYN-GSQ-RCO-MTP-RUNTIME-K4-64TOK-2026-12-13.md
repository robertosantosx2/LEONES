# WYN + GSQ-RCO MTP Extended Runtime Smoke — 2026-12-13

## Result

**PASS — 64-token runtime smoke completed with WYN runtime K=4 and the matched GSQ-RCO MTP drafter active.** This extends the earlier 16-token functional smoke. It remains a functional/stability sample, not a controlled performance benchmark.

## Configuration

Same Strata SM86 build and Qwen4-35B-A3B GSQ-RCO IQ3_XXS trunk40, Q4Lite pack, matching PLE and expert profile as the 16-token report. WYN was enabled with `--moe-top-k 4 --moe-topk-norm-calibration token_alpha` (training K=8). MTP used `--draft mtp --suffix-draft 0 --mtp-max-t 2`, verifier `--spec 2`, and `STRATA_MTP_KEEP=1`. Generation target: 64 tokens. ADAPT_FETCH remained enabled.

## Observed evidence

- Process exit code: 0.
- Log: `~/logs/strata-wyn-mtp-gsq/mtp-smoke-k4-64/mtp-smoke.log`.
- MTP loaded: native Q4_K/Q4_K, 499 MiB VRAM (experts 432 MiB, dense 61 MiB).
- MTP draft head: 106,299 tokens, 170.3 MiB.
- Verifier successfully captured 1-token and 2-token windows.
- Speculation: 41 rounds; 40 drafts proposed; 23 accepted; acceptance 0.575; 1.56 tokens/round.
- MTP drafting cost: 19.862 ms/round over 40 rounds.
- Decode: 64 tokens in 16,781.2 ms (3.81 tok/s).
- Prefill: 49 tokens in 3,381.3 ms (14.49 tok/s).

## Resource constraint

The draft layer remained loaded, but GPU memory was constrained. Strata moved the 397 MiB output head to pinned host memory and reported zero initial expert-cache slots, later reducing the cache to 130 slots. The log also reported only 3.2 GiB free system RAM and did not arm CPU prefill share by default. These conditions can affect throughput.

## Interpretation and limitations

This confirms that the MTP + verifier path remained functional over a 64-token generation with WYN K=4: 40 proposals were made and 23 were accepted. The acceptance fraction (57.5%) is a sample statistic for this prompt/configuration, not a general expected acceptance rate. It does not establish a speedup or a K=4 vs K=8 quality/performance comparison. ADAPT_FETCH was enabled and explicitly does not guarantee bit-for-bit identical text.

The earlier 16-token run is documented separately in [WYN-GSQ-RCO-MTP-RUNTIME-K4-2026-12-13.md](WYN-GSQ-RCO-MTP-RUNTIME-K4-2026-12-13.md). The first attempt without `STRATA_MTP_KEEP=1` did not retain the draft layer and is not counted as an MTP runtime validation.
