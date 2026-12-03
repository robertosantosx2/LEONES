# Artifact manifest — Qwen3 batched-prefill + AVX-VNNI integration

| Artifact | Location / identity | Status |
|---|---|---|
| Integration source | `alesha-pro/llm.asm`, PR #112, commit `46228fcf8f64b2086ac08c90ff467e8ea2b49fcd` | GitHub |
| MSI validation script | `scripts/validate_avx_vnni_integration_msi.sh` in integration branch | GitHub |
| MSI validation output | `/home/ssantos/llm-asm-integration-20261203/artifacts/msi-avx-vnni-integration-20261203T211442Z/` | Local only |
| Consolidated validation log | `validation.log` in OUT above | Local only; not uploaded |
| Pair logs | `pair1-avx2.log`, `pair1-vnni.log`, `pair2-vnni.log`, `pair2-avx2.log`, `pair3-avx2.log`, `pair3-vnni.log` | Local only |
| Normalized outputs | Six `.normalized` files in OUT above | Local only |
| AVX2 executable | SHA-256 `4dbb183383f9699d12a335342d6b9ad4a433492c5a42fcf48500f563297b41fc` | Hash recorded; binary not uploaded |
| AVX-VNNI executable | SHA-256 `dab6c3df2d8841ea94b69e3491347d73acb96cb9ea6fea4aa88e0cc46f76c178` | Hash recorded; binary not uploaded |
| Qwen3-8B Q8_0 model | SHA-256 `7ec60f1784797259fad13e13339f342a9fb84881cc9dd6ac4513b7777d0a5c5f` | Hash recorded; model not uploaded |
| CI | [Run #47191877491](https://github.com/alesha-pro/llm.asm/actions/runs/47191877491) | Five jobs PASS |
| Integration PR | [alesha-pro/llm.asm #112](https://github.com/alesha-pro/llm.asm/pull/112) | Draft / pending upstream review |

**Evidence qualification:** the archived transcript is consolidated from user-provided terminal output and is not raw stdout/stderr. No model or executable payloads are committed. The hashes identify the exact local inputs/builds reported by the validation session.
