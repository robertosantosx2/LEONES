# Strata / Watch Your Norms — runtime smoke evidence (2026-12-13)

**Repository:** `robertosantosx2/LEONES`  
**Related audit:** [WATCH-YOUR-NORMS-AUDIT-AND-IMPLEMENTATION-PLAN-2026-12-12.md](WATCH-YOUR-NORMS-AUDIT-AND-IMPLEMENTATION-PLAN-2026-12-12.md)  
**Scope:** runtime evidence on the MSI Thin 15 B12UC / RTX 3050 Laptop 4 GiB (SM86), using the Qwen4-35B-A3B GSQ-RCO IQ3_XXS model family.

## 1. Artifact identity

- Native trunk: `~/qwen4-gsq/Qwen4-35B-A3B-GSQ-RCO-IQ3_XXS-trunk40.gguf`
- Native pack: `~/packs/qwen4-gsq-iq3xxs`
- PLE: `~/qwen4-gsq/ngram/Qwen4-35B-A3B-ngram-IQ4_NL.gguf`
- Expert profile: `~/qwen4-gsq/expert-profile-40x256.bin`
- Prompt tokens: `~/logs/strata-qwen4-chat/prompt.tokens`

These runs used the main `strata` executable and the same model/pack/PLE/profile family. They are short functional runs, not a controlled performance benchmark.

## 2. WYN K=4 functional run — 2026-12-12

**Evidence log:** `~/logs/qwen4-oracle-trace-20261212/capture-oracle.log`

| Metric | Observed |
|---|---:|
| Prompt | 49 tokens |
| Prefill | 6,577.1 ms |
| Prefill throughput | 7.45 tok/s |
| TTFT | 7,596.5 ms |
| Generated output | 96 tokens |
| Decode | 35,609 ms |
| Decode throughput | 2.70 tok/s |
| Runtime K | 4 |
| Calibration | `token_alpha` |

The invocation used `--pool-workers 4 --prefill 128 --spec 2 --max-context 512 --max-new 96 --moe-top-k 4 --moe-topk-norm-calibration token_alpha`.

This is functional evidence that the GSQ-RCO IQ3_XXS model generated 96 tokens through Strata with WYN K=4. It does not establish a speedup or quality improvement.

## 3. Non-WYN smoke — 2026-12-13

**Evidence log:** `~/logs/qwen4-oracle-smoke-20261213/smoke.log`

| Metric | Observed |
|---|---:|
| Prompt | 49 tokens |
| Prefill | 8,314.1 ms |
| Prefill throughput | 5.89 tok/s |
| TTFT | 9,610.8 ms |
| Generated output | 2 tokens |
| Decode | 954 ms |
| Decode throughput | 2.10 tok/s |
| PLE | Loaded |

The run used the same model artifact family and a short two-token generation without WYN CLI options. The log showed CUDA verification initialized successfully. An explicit process exit code and the expected trace artifact were not preserved in the evidence available for this report; classify this as a successful generation smoke based on the log, not as a fully archived benchmark.

## 4. Important correction: the K=4/K=8 tests did not activate MTP

The separate 2026-12-13 WYN K=4 and K=8, 16-token smokes recorded in section 17 of the main audit were launched with `--spec 2`, but **neither command supplied `--mtp` or `--draft`**. The build's suffix/prompt lookup drafter is enabled by the `--spec` / `--suffix-draft` path. Consequently:

- The K=8 counter `suffix drafts 3 windows, drafts accepted 4 of 6` refers to suffix/prompt lookup drafts, not MTP.
- K=4's `drafts accepted 0 of 0` means that no suffix lookup proposals were accepted in that short run; it says nothing about MTP.
- Neither run validates MTP loading, MTP draft generation, MTP acceptance, or propagation of WYN into an actual MTP drafter.
- Any earlier wording in section 17 that calls the 4/6 result “MTP acceptance” is superseded by this correction.

A matched Qwen4-35B-A3B GSQ-RCO MTP runtime artifact has not been identified. The available Inkling MTP is for a different model; the OMP-v3 MTP belongs to a different trunk/adapter lineage. Neither is valid evidence for matched GSQ-RCO MTP and neither should be loaded as though it were.

## 5. Interpretation and remaining gaps

- Functional inference with WYN K=4 is demonstrated for a 96-token generation.
- The two short runs in sections 2 and 3 are not a valid A/B comparison: generation lengths, settings and runtime conditions differ.
- The 16-token K=4/K=8 smokes are also not performance-comparable; ADAPT_FETCH and file-tier/I/O variation were active.
- Do not claim a WYN performance gain, quality gain, or MTP benefit from these results.
- The post-verifier full CTest invocation registered 525 tests and exited 8 because this partial build lacked many executables. Five WYN-focused/dependency tests passed; the global suite is incomplete, not green.
- Remaining work: identify a GSQ-RCO-matched MTP artifact; validate explicit MTP loading and draft/verify behavior; repeat a controlled K=8 baseline / K=8 identity / K=4 / K=16 comparison with fixed settings and recorded logs; complete CUDA Graph replay and sanitizer coverage.

**Evidence classification:** functional runtime smoke PASS (WYN K=4, 96 tokens); non-WYN generation smoke observed; controlled A/B NOT RUN; matched MTP NOT RUN; global CTest INCOMPLETE.
