# WYN GSQ-RCO MTP runtime — K8 identity control (64 tokens)

Date: 2026-12-13  
Hardware: MSI Thin 15 B12UC, RTX 3050 Laptop 4 GiB (SM86), i7-12650H, 14.8 GiB RAM.  
Runtime: isolated WYN build, Q4Lite geometry, Qwen4-35B-A3B GSQ-RCO IQ3_XXS trunk40, matched native Q4_K/Q4_K MTP artifact.  
Run directory: `~/logs/strata-wyn-mtp-gsq/mtp-control-k8-64-retry`

## Configuration

- `--moe-top-k 8`
- `--moe-topk-norm-calibration token_alpha`
- `STRATA_MTP_KEEP=1`
- `--draft mtp --suffix-draft 0 --mtp-max-t 2`
- `--spec 2 --max-context 512 --max-new 64`
- Same pack, native trunk, PLE table, expert profile and prompt as the K4 64-token runtime run.

## Result

**PASS**, process exit code 0. WYN explicitly reported identity at K=8 (training K=8). MTP loaded native Q4_K/Q4_K, 499 MiB (experts 432 MiB, dense 61 MiB); draft head covered 106,299 tokens (170.3 MiB).

- Verifier captured 1-token and 2-token windows successfully.
- 42 speculation rounds; 41 drafts proposed, 22 accepted (**53.7%**).
- 1.52 tokens per round.
- MTP drafting: 20.476 ms/round over 41 rounds; MTP prompt 33.5 ms.
- Decode: 64 tokens in 25,520.0 ms (**2.51 tok/s**).
- Prefill: 49 tokens in 6,221.8 ms (**7.88 tok/s**).

## Resource pressure and interpretation

The runtime reported only 0.39 GiB free for the expert cache after reservation, resulting in zero initial cache slots. The 397 MiB output head was moved to pinned host memory and read over PCIe for each logits row; cache was reduced to 128 slots. Prefill streamed 3,369 experts, with 4,857.6 ms host time.

This is a successful functional K8 MTP identity control, not a clean performance baseline. The K4 64-token run reported 23/40 accepted drafts (57.5%), 1.56 tokens/round, 19.862 ms/drafting round, 3.81 tok/s decode and 14.49 tok/s prefill. The K8 sample reports 22/41 (53.7%), 1.52 tokens/round and 20.476 ms/round. These are small samples; cache/I/O pressure and adaptive fetch state prevent attributing throughput differences to WYN or K.

## Limitations

- No controlled A/B speedup claim: GPU cache residency, host streaming and file/cache state were not normalized.
- Draft acceptance here measures functional MTP verification, not output quality.
- ADAPT_FETCH was active; it does not guarantee bit-for-bit deterministic output.
- `STRATA_MTP_KEEP=1` is an explicit constrained-VRAM workaround, not a proposed default change.

## Conclusion

The K8 identity control and K4 calibrated runtime both complete a 64-token explicit-MTP run with accepted drafts. The observed K4/K8 acceptance values are close (57.5% vs 53.7%) and do not establish a generalized acceptance advantage. Performance comparison remains inconclusive under the observed GPU-memory and host-I/O pressure.
