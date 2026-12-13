# Watch Your Norms — post-rebase MTP validation (2026-12-13)

## Scope

Validation of the WYN branch after rebasing its nine feature commits onto `Niko1221/Strata:main`.

- Rebased feature HEAD: `6ab68f146` (short SHA as observed locally).
- Rebase base / mainstream HEAD: `68d642db54d4e41054f74ff09d9d173dbcaa446d`.
- Diff integrity: `git diff --check mainstream/main...HEAD` passed.
- Diff scope: 22 files, 456 insertions, 80 deletions.
- Build: `cmake --build ~/build-strata-wyn-sm86 --target strata watch_your_norms_test router_top10_parity native_expert_parity native_grouped_parity native_expert_down_ref_test shared_expert_parity -j2` passed.
- Focused CTest: 6/6 passed in 26.29 s:
  - native_grouped_parity
  - native_expert_down_ref_test
  - shared_expert_parity
  - watch_your_norms_test
  - router_top10_parity
  - native_expert_parity_q4ista_iq3_xxs_iq3_xxs

The compiler emitted a pre-existing `generate.cpp:1487` printf-format warning. `git blame` attributes the line to upstream commit `afb43ae350`; it is unchanged by the WYN diff and was not modified.

## Runtime artifacts

Both runs used the rebuilt CUDA SM86 `strata` binary, the recovered matched GSQ-RCO IQ3_XXS MTP runtime artifacts (native Q4_K/Q4_K, 499 MiB), the same Qwen4 GSQ-RCO model, PLE, expert profile, prompt, and 64-token generation limit. MTP was explicitly enabled (`--draft mtp`, `--mtp-max-t 2`); suffix drafting was disabled.

Evidence directory on the test host:
`~/logs/strata-wyn-post-rebase-mtp-20261213`

## Results

| Metric | Runtime K=4, token_alpha | Runtime K=8, identity |
|---|---:|---:|
| Process exit | 0 | 0 |
| Generated tokens | 64 | 64 |
| Speculation rounds | 41 | 39 |
| Drafts proposed | 40 | 38 |
| Drafts accepted | 23 | 25 |
| Acceptance | 57.5% | 65.8% |
| Tokens per round | 1.56 | 1.64 |
| MTP drafting cost | 19.867 ms/round | 20.240 ms/round |
| Prefill | 8.95 tok/s | 6.86 tok/s |
| Decode | 3.07 tok/s | 2.92 tok/s |
| Verifier capture | 1-token and 2-token windows passed | 1-token and 2-token windows passed |

WYN startup behavior was correct in both cases:
- K=4: `Watch Your Norms token_alpha enabled (runtime K=4, training K=8)`.
- K=8: `Watch Your Norms token_alpha is identity at K=8 (training K=8)`.

## Interpretation and limitations

This establishes post-rebase build/test success and functional integration of the calibrated runtime-K=4 route with actual MTP drafting and verifier capture. The K=8 run confirms the identity control path.

The two runtime runs are **not a controlled A/B performance comparison**. Resource behavior differed:
- K=4: 0.39 GiB initially free for expert cache, zero initial cache slots, 130 slots after the output head was moved to pinned host memory; file tier and `STRATA_ADAPT_FETCH=2` active; no resident CPU expert complement.
- K=8: 0.46 GiB resident RAM expert complement, 153 GPU cache slots, 46 CPU experts during prefill; adaptive fetch was not used in resident-RAM mode.
- Both runs moved the 397 MiB output head to pinned host memory and read it over PCIe for logits.

The observed decode rates (3.07 vs 2.92 tok/s) must not be attributed to WYN. K=4 had lower MTP draft acceptance than K=8 (57.5% vs 65.8%). These runs do not establish output-quality equivalence, a speedup, or a quality improvement.

## Status

**PASS:** post-rebase CUDA SM86 build, six focused tests, K=4 WYN + MTP runtime, and K=8 identity + MTP control runtime.

Still outstanding: a resource-matched controlled A/B benchmark, broader CI/platform coverage (including Metal and SYCL), and review/merge by upstream maintainers.
