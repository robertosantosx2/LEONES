# Independent audit — Qwen3-8B batched prefill MSI campaign (2026-12-02)

## Scope and inputs

This audit independently recalculates the paired prefill statistics from the 20 measured rows in `evidence/msi-20261202/results.tsv` (10 `batch32` and 10 `tokenwise` executions). It does not rerun inference and does not modify the original MSI archive.

Pinned experiment:
- Model: Qwen3-8B Q8_0, SHA-256 `7ec60f1784797259fad13e13339f342a9fb84881cc9dd6ac4513b7777d0a5c5f`
- Upstream merge #80: `3acd9ddcb2a930165bd14ff3a8e678315a519977`
- MSI: Intel Core i7-12650H, CPU-only, 4 threads on CPUs 4–7, context 2048
- 10 paired rounds; each run has prompts of 130 and 84 tokens.

## Recalculation method

For each run, total prefill time is `prefill1_ms + prefill2_ms`. For each paired round:

`difference = tokenwise_total_prefill_ms - batch32_total_prefill_ms`

Positive values favor batch32. The 95% confidence interval is the two-sided paired Student-t interval with 9 degrees of freedom (critical value 2.262157), computed from the 10 paired differences.

Aggregate throughput is total prompt tokens (214 × 10 runs per variant) divided by the sum of the two prefill times across that variant.

## Independently reproduced results

| Metric | batch32 | tokenwise |
|---|---:|---:|
| Aggregate prefill throughput | 8.695985 tok/s (8.6960 displayed) | 4.967358 tok/s (4.9674 displayed) |
| Median prefill time per run | 24,625.610 ms | 41,806.370 ms |
| Maximum process elapsed time | 27.40 s | 7,078.07 s |
| Maximum RSS | 7,941,992 KiB | 7,936,076 KiB |
| Swap-in pages | 190,621 | 408,325 |
| Swap-out pages | 0 | 44,416 |

Paired difference (tokenwise − batch32):
- Mean: **18,472.194 ms**
- 95% paired t interval: **[15,526.593, 21,417.795] ms**
- Pairs favoring batch32: **10/10**
- Pairs favoring tokenwise: **0/10**
- p-value: **not computed**

The interval is strictly positive and excludes zero. The statistically correct interpretation is therefore:

`PAIRED_95CI_EXCLUDES_ZERO_BATCH32_FASTER`

This supports a lower prefill time for batch32 in this specific test configuration. It is not evidence of a decode improvement and does not establish generalization to other models, CPUs, contexts, or workloads.

## Discrepancies and evidence handling

1. **Stale interpretation in the original campaign summary.** The original MSI `summary.txt` included `INTERPRETATION=CI_INCLUDES_ZERO_MEANS_NO_CONCLUSIVE_PAIRED_TIME_DIFFERENCE`. That string contradicts its own positive interval. It was a fixed-text logic defect, not a sign error in the reported mean or confidence limits. The corrected repository summary uses `PAIRED_95CI_EXCLUDES_ZERO_BATCH32_FASTER`. The original tar.gz is retained unchanged as historical evidence; its embedded summary must be read as the original output, not the corrected interpretation.
2. **Speedup rounding.** The displayed aggregate throughputs (8.6960 and 4.9674 tok/s) imply **+75.061%** when the ratio is calculated from those four-decimal displayed values. Recomputing directly from the TSV's two-decimal millisecond values gives **+75.063%** when rounded to three decimal percentage points. This tiny discrepancy is attributable to reporting precision. The robust headline is **approximately +75.06%**.
3. **ROUND-09 tokenwise elapsed anomaly.** The total process elapsed time is 7,078.07 s, while its two prefill measurements are 30,599.20 ms and 16,515.56 ms. The prefill measurements remain in the paired and aggregate prefill analysis; the anomalous process elapsed time is separately reported and is not substituted for prefill time.
4. **Swap imbalance.** Tokenwise accumulated more swap-in and swap-out pages. This is a relevant confounder; this experiment does not isolate the kernel's causal contribution from memory-pressure effects.

## Audit conclusion

The TSV arithmetic reproduces the reported aggregate throughput, medians, paired mean, confidence interval, and 10/10 pair direction. The interpretation field in the original run summary was wrong and is corrected in the repository's normalized `summary.txt` and experiment README. No raw run data or archived tarball has been rewritten.

The complete original MSI evidence archive is preserved at:
`evidence/msi-20261202/qwen3-8b-batched-prefill-evidence-20261202.tar.gz`

Archive SHA-256:
`c82ce98c02ea5acd01b204ee991800391757ac4c142a582aee23f2898e02d241`
