# WYN GSQ-RCO MTP Artifact Recovery — 2026-12-13

## Result

The matched Qwen4-35B-A3B GSQ-RCO IQ3_XXS MTP artifact was recovered from the in-file `blk.40` in the original model shard and converted successfully into the Strata WYN runtime-pack format.

This is an artifact/conversion milestone only. It does **not** yet establish successful MTP runtime loading, draft acceptance, verifier integration, or speedup on the MSI RTX 3050.

## Source preservation and patch verification

- Original source: `Qwen4-35B-A3B-GSQ-RCO-IQ3_XXS-00001-of-00002.gguf`.
- Original SHA-256 before processing: `187f5736fdbb6e5a9446ac3b84f3f161a5c031fb29ebd0d413d62b7ed3d5457d`.
- The official `mtp-patch-20261207` was applied to an isolated copy, not the original shard.
- The patch tool replaced 30 MTP tensors.
- Patched-copy SHA-256: `6c9edd5ee7913f23bb57160408b0f9c7acf9d92354b84dcaba7bdbc0a0e5b033`, reported by the patcher as matching the Hub.
- The original shard was hashed again after processing; its SHA-256 remained identical.

## Strata runtime conversion

Converter: `terminal/tools/qwen4_mtp_rt.py` from the WYN checkout, invoked against the patched original shard with `--experts native`.

Output directory: `~/logs/strata-wyn-mtp-gsq/mtp-rt-blk40`.

| Artifact | Size |
|---|---:|
| `dense.bin` | 67,713,024 B |
| `experts.bin` | 452,984,832 B |
| `draft_vocab.bin` | 425,196 B (reported as 416 KiB) |
| `dense.txt` | generated |
| `experts.txt` | generated |

The converter reported: `blk.40 -> experts.bin 452984832 B [native Q4_K/Q4_K], dense.bin 67713024 B (26 tensors)`.

The runtime vocabulary file was copied from `terminal/data/draft_vocab.bin`. The recovery script completed with `status=PASS`.

## Next validation gates

1. Inspect the exact CLI contract for `--mtp` and `--suffix-draft`; use explicit MTP and disable suffix drafting for an MTP-only experiment.
2. Check host RAM, swap, and GPU memory before loading the draft runtime. The expert blob is approximately 433 MiB, in addition to the dense tensors and existing GSQ-RCO runtime.
3. Run a short, explicit MTP smoke on the existing isolated WYN build, preserving the original checkout, model shard, trunk-only GGUF, pack, and build.
4. Record loader success, draft proposal/acceptance counters, verifier captures, exit status, and resource peaks separately. Do not infer MTP acceptance from suffix/prompt lookup counters.
5. Only after a stable functional run, design a controlled K=8 identity vs calibrated runtime-K comparison with identical suffix/MTP settings and fetch/cache conditions.

## Scope and limitations

- No OMP-v3 cross-trunk MTP was used.
- No full model was downloaded; the source MTP was already embedded in shard 1.
- The original shard remained unchanged.
- No GPU MTP runtime test or performance claim is made in this report.
