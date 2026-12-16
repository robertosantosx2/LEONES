# llm.asm — Batched prefill, UEFI/KVM validation and parallel PR research

**Archive date:** 2026-12-13; updated 2026-12-14  
**Project:** LEONES / llm.asm  
**Status:** PR #270 exact-head OVMF/KVM boot and inference PASS; three-run A/B benchmark of batch 32 vs batch 1 recorded.  
**Evidence rule:** distinguish source inspection, CI, native build/tests, artifact preparation and real UEFI runtime. Do not promote a pending gate to PASS.

## 1. Scope and outcome

This record consolidates the llm.asm work discussed in the 2026-12-12/13 session: the independent investigation tracks originating in PRs #181 and #164, their clean mainline ports and supporting PRs, the expert-offload port, and the Qwen3-4B bare-metal/UEFI validation setup on the MSI.

The work was intentionally separated:
- Batched prefill and blocked attention: PR #270, derived from the useful implementation in #181 and ported to current main.
- SM86 indexed-kernel scoreboard hazard: documentation-only audit PR #267 for issue #164; no speculative kernel patch.
- UEFI retry-cleanup extraction: PR #268.
- Qwen3.5 expert offload and exact VRAM reservation: PR #271, independently ported from #206.

No PR was merged as part of this work.

## 2. PR #270 — batched prefill mainline port

- Repository: [alesha-pro/llm.asm](https://github.com/alesha-pro/llm.asm)
- PR: [#270](https://github.com/alesha-pro/llm.asm/pull/270)
- Branch: `research/batched-prefill-mainline-port-20261213`
- Head: `87a6b372b397556f89ddc789379a4b9d8cbc2576`
- Base: `910ebef7cd2355b09780663d5f295f63bc9479fb`
- State at archive: open, draft, mergeable.

### Implementation recorded

The mainline port includes:
- `tp_run(fn,n)` backed by Linux/bare-metal thread pools.
- Batched Qwen3 transformer prefill path.
- Blocked causal attention over paged KV blocks.
- Scratch ownership correction and caller-owned `dst_c`.
- Test-only allocation-failure injection `TEST_BB_FAIL_ALLOC=1|2|3` and `make test-bb-failures`.
- GitHub Actions coverage for the allocation-failure target.
- UEFI batched-prefill preflight sizing needed by this port (the separate retry-cleanup work is tracked in #268).

### Regression and parity coverage

`scripts/test_q1.py` was extended to compare scalar and batched prefill:
- Q8_0 and Q1_0 at 8/9, 32/33 and 128/129 tokens.
- Odd GQA fixture: 9 query heads / 3 KV heads, at 9, 33 and 129 tokens.
- Fixture maximum sequence length extended to 256.
- Tied and untied output cases; 3-thread bit-identical checks; Q8 batched and `--no-batch`; Q1 default and no-batch.
- 22 invalid Q1_0 header cases.

An initial test extension exposed a harness-only variable-shadowing bug (`tokens`); it was corrected by renaming the regex match variable to `token_match`. The recorded head is the corrected commit `87a6b372...`.

### GitHub automation evidence

On head `87a6b372...`:
- CI run `49040877274`: success.
- CodeQL run `49040877256`: success.

### Native MSI evidence

A separate MSI checkout was used:
- Checkout: `~/llm.asm-pr270-87a6b37`
- HEAD confirmed: `87a6b372b397556f89ddc789379a4b9d8cbc2576`

Recorded results:
- `make -j4 all`: PASS.
- `make check-all`: PASS; the chained command proceeded to the next target.
- `make test-bb-failures`: PASS.
- All exercised Q8/Q1 scalar-vs-batched, boundary, odd-GQA, invalid-header and forced-allocation-failure scenarios reported PASS.

### UEFI loader build evidence

The loader was assembled from this checkout with NASM:
```sh
nasm -f bin -w+all -I02-baremetal-os/ -Ishared/ \
  02-baremetal-os/uefi_loader.asm -o build/uefi/BOOTX64.EFI
```
- Output identified as PE32+ EFI x86-64, 3 sections, approximately 24 KiB.
- SHA-256: `0c046bab753d86057d8802b93d58580052fb502fd7f43600569504036e9d9a2d`.
- NASM emitted `32-bit absolute section-crossing relocation [-w+reloc-abs-dword]` warnings at source lines 96, 111, 112, 118, 119, 127, 132, 138, 144 and 1654. Assembly succeeded; these warnings are not evidence of runtime correctness.

### Qwen3-4B model and ESP preparation

Model:
- `~/models/qwen3-4b-q8_0.asmbin`
- Size: 4,284,422,336 bytes.
- SHA-256: `8d93d50192f834d592b3ac97ad333472d054b38aee9d609356eb57dd050bf7bc`.
- Header: dim 2560, hidden dim 9728, 36 layers, 32 query heads / 8 KV heads, head dim 128, vocabulary 151936, native max sequence 4096.

UEFI loader contract checked against the PR source:
```text
EFI/BOOT/BOOTX64.EFI
LLM/KERNEL.ELF
LLM/MODEL.000
LLM/CMDLINE.TXT   (optional)
```
The loader's default context is 2048; its command-line parser accepts `ctx=N`, with `ctx=0` meaning the model header maximum. The kernel also accepts `ctx=N`. For this MSI test, `ctx=1024` was deliberately selected to reduce memory demand.

Prepared image:
- Run directory: `~/logs/llm270-ovmf-87a6b37`
- ESP: `esp.img`, 5 GiB FAT32, label `LLMASM`.
- `EFI/BOOT/BOOTX64.EFI`: 24,576 bytes.
- `LLM/KERNEL.ELF`: 71,536 bytes.
- `LLM/MODEL.000`: 4,284,422,336 bytes.
- `LLM/CMDLINE.TXT`: 9 bytes, contents `ctx=1024\n`.
- FAT32 free space after copying: 1,073,659,904 bytes.
- ESP SHA-256 recorded in the MSI run directory at preparation time: `a8a3019b74e30e28ec586d43b1275e60f8dbc60800cf58cc8ae9738fc892e177`.
- Preparation completed at `2026-12-13T01:01:46+01:00`; CMDLINE was recopied at approximately 01:02.

### Initial MSI preflight snapshot — historical; superseded by the 2026-12-14 runtime result

The latest user-provided host inspection:
- RAM: 14 GiB total, 10 GiB used, 937 MiB free, 4.2 GiB buff/cache, 4.0 GiB available.
- Swap: 31 GiB total, 5.6 GiB used, 26 GiB free.
- `/dev/kvm`: present.
- QEMU: 10.2.1.
- OVMF files present: `/usr/share/OVMF/OVMF_CODE_4M.fd` and `OVMF_VARS_4M.fd`.
- No other QEMU process was listed.
- ESP exists at 5.0 GiB; its SHA-256 was displayed and recorded above.

Largest RSS processes in the follow-up snapshot:
- Chrome processes: approximately 1.16 GiB, 1.01 GiB, 828 MiB, 744 MiB, 578 MiB, 567 MiB, 507 MiB, 308 MiB, 303 MiB and smaller.
- `cicc`: approximately 409 MiB (left untouched because it may belong to an active compilation).

**Historical decision at archive time:** QEMU was not launched with only 4.0 GiB host MemAvailable. This was subsequently superseded after host memory became sufficient; see the 2026-12-14 exact-head runtime and A/B results addendum below.

Suggested minimal recheck:
```sh
free -h
ps -eo pid,comm,rss --sort=-rss | head -12
ps -p 72825 -o pid,stat,etime,cmd
```

The next action is therefore a host-memory recheck, followed by a detached QEMU/KVM launch using a private copy of OVMF VARS, serial log, status file and exit-code file. No #270 UEFI runtime result exists yet. Do not reuse earlier OVMF results from the old #181 head as evidence for #270.

## 3. PR #267 — issue #164 SM86 indexed-kernel scoreboard audit

- Issue: [#164](https://github.com/alesha-pro/llm.asm/issues/164)
- Documentation PR: [#267](https://github.com/alesha-pro/llm.asm/pull/267)
- Branch: `research/sm86-indexed-scoreboard-audit-164`
- Head: `117c8a8272e9c12d4fe9d9852005e7f48b2cff5a`
- State: open, mergeable; documentation-only.

The audit records a hypothesis and a reproducible validation plan; it does not claim a demonstrated SM86 race and does not change kernel source.

Current-main static recheck:
- File: `00-engine/kernels/sm86/dense/q4k/kernels_q4k_sm86.asm`
- Blob SHA-1: `206bad9116010608efe692669cfb89b605735f1c`.
- Q4 indexed path: index `S_LDG_E` R14 scoreboard 2 at line 1136; idle-warp branch at 1143; active-path `CTRL_WAIT(4, 6)` at 1149; R14 overwrite with `CTRL_WAIT(WB120(4), 1)` at 1196.
- Q6 indexed path: corresponding lines 1247, 1254, 1256 and 1312.
- Both reductions converge at `S_BAR_SYNC` before R14 overwrite and subsequent reduction.

Interpretation: the static pattern exists on current main, but this alone does not prove a race observable on SM86. No MSI GPU/kernel execution was performed. A patch remains gated on actual SM86 evidence: packed-kernel/SASS hash, driver, launch geometry, repeated outputs and timing. If the NVIDIA kernel path is unavailable, retain the audit without speculative synchronization changes.

GitHub automation on #267 head:
- CI run `49036500948`: success.
- CodeQL run `49036500949`: success.

## 4. PR #268 — UEFI retry-cleanup extraction

- PR: [#268](https://github.com/alesha-pro/llm.asm/pull/268)
- Branch: `research/uefi-retry-cleanup`
- Head: `bb49ffde71d85bc608357ba9685d2b66b47d3759`
- Base: `910ebef7cd2355b09780663d5f295f63bc9479fb`
- State: open, draft, mergeable.

The PR extracts 107 lines of UEFI retry-cleanup logic from the original #181 work. CI explicitly assembles `BOOTX64.EFI`. An initial CI failure was due to a malformed shell line continuation in the workflow; it was corrected by placing the NASM invocation on one line.

On head `bb49ffde...`:
- CI: success, including `Assemble UEFI loader (BOOTX64.EFI)`.
- CodeQL: success.

Runtime validation of the extracted retry-cleanup behavior under OVMF is still pending. The #270 UEFI build/runtime work must not be presented as proof of the distinct #268 retry-cleanup behavior.

## 5. PR #271 — Qwen3.5 expert offload mainline port

- PR: [#271](https://github.com/alesha-pro/llm.asm/pull/271)
- Branch: `research/expert-offload-mainline-port-20261213`
- Head: `26b5da604d9e4be330b8ddc0c150a44b31f56a7c`
- Base: `910ebef7cd2355b09780663d5f295f63bc9479fb`
- State: open, draft, mergeable.

The port carries the expert-offload implementation from #206 onto current main, with the VRAM reservation corrected to use exact IMMA weight bytes rather than the earlier approximate fixed 1.43 GiB estimate.

The reservation is calculated from the same predicate and byte sum used by `prepare_imma_weights`, plus model-family activation allowance (260 MiB Qwen3.5 / 320 MiB Qwen4), KV bytes/token `4 * kvwidth * (nlayer - nlinear + mtp_ready)`, target KV of 2K or 32K and 128 MiB slack. The dynamic reserve is used for no-offload decisions, optional cache fill and subsequent context sizing. Additional cached-chunk byte accounting was corrected.

CI adds the normal Qwen3.5 bare-metal bridge build and an `offload-test` target that clean-rebuilds with `-DBM_OFFLOAD_ALL_TEST`.

On head `26b5da6...`:
- CI run `49039107202`: success, including both Qwen3.5 bridge and `BM_OFFLOAD_ALL_TEST` placement builds.
- CodeQL: success.

Runtime gates still open:
1. Full-model fit without extra copies.
2. Zero-cache chunks.
3. `BM_OFFLOAD_ALL_TEST` runtime/parity.
4. Hardware parity/throughput and planner logs.

Do not reuse RTX 3070/VFIO figures from the original #206 as validation of #271's new reservation logic.

## 6. Original PR #181 and source separation

- Original PR: [#181](https://github.com/alesha-pro/llm.asm/pull/181)
- Branch: `research/batched-attention-tp-run-2026-12-06`
- Head: `fbeec17f3ef8143b1400f96bb3fd57d362b95b8e)
- State: open, not mergeable due to upstream divergence.

The original PR contains historical UEFI cleanup in its diff. That cleanup was extracted into #268; the batched-prefill work was reconstructed as a clean current-main port in #270. The original branch was not rebased or force-pushed. Keep #181 as historical context until #270 is reviewed/accepted; do not merge the independent tracks together.

## 7. Earlier Qwen3-4B bare-metal/KVM baseline (different source revision)

Earlier work on the older #181-derived checkout demonstrated end-to-end Qwen3-4B inference under QEMU/KVM on the MSI. These figures are historical baseline only and are **not** #270 runtime evidence:
- 2 vCPU: 13-token Hola output; prefill 18.14 tok/s, decode 7.47 tok/s.
- 4 vCPU: prefill 28.77 tok/s, decode 9.57 tok/s.
- 8 vCPU: prefill 41.75 tok/s, decode 10.01 tok/s.
- Long prompt, 181 input tokens / 128 generated, 3 runs:
  - 2 vCPU: prefill 16.09 ± 0.91; decode 7.37 ± 0.04 tok/s.
  - 4 vCPU: prefill 21.50 ± 1.79; decode 9.58 ± 0.14 tok/s.
  - 8 vCPU: prefill 22.74 ± 1.25; decode 9.19 ± 0.48 tok/s.
- Earlier 4-vCPU vs 2-vCPU long-prompt result: +33.6% prefill and +30.1% decode; 8 vs 2: +41.3% prefill and +24.8% decode; 8 vs 4: +5.8% prefill and -4.1% decode.
- Thermal snapshot reached package 95°C and ACPI zone 97°C; no throttle counters or continuous thermal trace were captured, so throttling was not established.

The older consolidated report remains available at [INFORME_CONSOLIDADO_LLMASM_QWEN3_4B_MSI_2026-12-12.md](https://github.com/robertosantosx2/LEONES/blob/research/llm-asm-qwen4b-2026-11-26/projects/llm.asm-qwen4B/docs/INFORME_CONSOLIDADO_LLMASM_QWEN3_4B_MSI_2026-12-12.md), commit `ec24cc065c22b12008c18219fb73702fda5b8fea`.

## 8. Operational constraints and next gates

- GitHub-first workflow: research, documentation, branch work and CI before MSI.
- MSI reserved for validations requiring the actual host, CPU, GPU or firmware environment.
- Do not change the NVIDIA driver blindly.
- Do not add CUDA as a dependency to the CPU-only engine path.
- Do not merge PRs without explicit human direction.
- Do not claim a CI, native test, runtime or hardware result unless its exact evidence is checked.
- Keep #181/#164 research streams separate; do not mix changes from #267, #268, #270 or #271.

Immediate next action:
1. Close unnecessary Chrome sessions gracefully and recheck `MemAvailable`; do not kill the `cicc` process without identifying its owner.
2. If memory is sufficient (operational target >=7 GiB available), launch the #270 ESP under KVM/OVMF detached with private VARS, serial log, status and exit-code files.
3. Record the full boot log and classify the outcome: firmware discovery, loader, model load, memory preflight, kernel startup, prompt/inference, clean exit.
4. Only then update #270/LEONES with the actual OVMF runtime result.

---
This archive is a session record, not an assertion that all listed PRs are accepted or all runtime gates are closed.


## 9. 2026-12-14 addendum — exact-head OVMF/KVM runtime and batch A/B

This addendum supersedes the earlier "runtime NOT started" status for PR #270. It records user-provided MSI serial-console output from the isolated checkout `~/llm.asm-pr270-87a6b37`, with HEAD confirmed earlier as `87a6b372b397556f89ddc789379a4b9d8cbc2576`.

### Exact-head UEFI/KVM runtime

- Firmware: OVMF 4M, QEMU 10.2.1, KVM.
- Guest: 8 GiB configured, 2 vCPU; kernel reported 4094 MiB RAM.
- Model: Qwen3-4B Q8_0, 4,284,422,336 bytes, loaded with `magic OK`.
- Kernel reached `ExitBootServices`, brought both vCPUs online, initialized the arena and reached the interactive prompt.
- Reported boot time: 118.81 ms in the first run; 119.33 ms in the second run.
- `/status`: `ready=true`, `cores=2`, `context_capacity=1024`.
- End-to-end Spanish inference completed coherently: 22 input tokens, prefill 18.47 tok/s; 128 generated tokens, decode 8.30 tok/s.
- `/bench` also completed repeatedly.
- VM exited cleanly via `/quit` (console reported "Powering off bare-metal VM...").

This is runtime evidence for the exact #270 head, not merely a successful EFI assembly or artifact-preparation result.

### Controlled three-run A/B benchmark

Same model, kernel, KVM host, 2 vCPU and `ctx=1024`; only the prefill batch setting changed. Each `/bench` uses the fixed built-in benchmark prompt (25 input tokens) and generates 64 tokens.

| Mode | Prefill run 1 | Prefill run 2 | Prefill run 3 | Mean |
|---|---:|---:|---:|---:|
| `batch=32` (default) | 18.57 | 18.79 | 18.70 | **18.69 tok/s** |
| `batch=1` | 9.53 | 9.58 | 9.56 | **9.56 tok/s** |

| Mode | Decode run 1 | Decode run 2 | Decode run 3 | Mean |
|---|---:|---:|---:|---:|
| `batch=32` (default) | 8.02 | 8.46 | 8.46 | **8.31 tok/s** |
| `batch=1` | 8.48 | 8.48 | 8.47 | **8.48 tok/s** |

Derived from the six user-provided measurements per metric:
- Mean prefill: 18.6867 vs 9.5567 tok/s; batch 32 is **+95.5%** over batch 1 (approximately 1.95x).
- Mean decode: 8.3133 vs 8.4767 tok/s; batch 32 is **-1.9%** relative to batch 1. This small difference is not evidence of a meaningful decode regression or gain.
- Within-mode spread is small across the three repetitions. The prefill result is a strong practical signal on this workload, but the benchmark is short (25 prompt tokens) and only tests 2 vCPU / ctx 1024. Longer prompts and additional vCPU counts remain useful follow-up coverage.

### Interpretation and status

The measured result supports retaining `batch=32` as the default: it nearly doubles prefill throughput on this MSI/KVM setup while decode remains effectively unchanged. It does not establish a universal speedup for every prompt length, model, or CPU count.

The exact-head OVMF/KVM runtime gate is now **PASS** for model loading, kernel startup, prompt inference and repeated `/bench` execution. This does not close unrelated #268 retry-cleanup runtime validation or #271 expert-offload hardware/runtime gates.

No source code was changed by this benchmark. PR #270 remains open and draft; no merge was performed.


## 10. 2026-12-14 addendum — reconciled current-main PR #298 exact-head runtime and A/B

This section is separate from Section 9: **all measurements below belong to PR #298 head `207033f2365c681ffcdc9cf2278add06f3ce6080`, not the earlier PR #270 head `87a6b372...`.** The PR #270 measurements above remain historical evidence for that older source revision.

### Exact source and validation identity

- Repository: [alesha-pro/llm.asm](https://github.com/alesha-pro/llm.asm)
- PR: [#298](https://github.com/alesha-pro/llm.asm/pull/298)
- Branch: `robertosantosx2:research/batched-prefill-mainline-reconcile-20261214`
- Head: `207033f2365c681ffcdc9cf2278add06f3ce6080`
- Base: current `main`, `a0c042172bed5c029fd616431b9a9932c68e557c`
- GitHub CI and CodeQL: completed successfully on this exact head.
- Native MSI validation on this exact head: `make -j4 all`, `make check-all` and `make test-bb-failures` passed. The test target covered tied/untied parity, Q8/Q1 batch boundaries, forced allocation failures, odd-GQA ratio 3 and invalid Q1_0 headers.
- UEFI artifact SHA-256: `0c046bab753d86057d8802b93d58580052fb502fd7f43600569504036e9d9a2d`.
- Runtime ESP and serial boot evidence were isolated under `~/logs/llm298-ovmf-207033f`; the interactive A/B run used `~/logs/llm298-ovmf-207033f-interactive`.

### Exact-head OVMF/KVM boot and model load

- Host: MSI Thin 15 B12UC, Intel Core i7-12650H (AVX2+FMA).
- Firmware/runtime: OVMF 4M, QEMU/KVM, 8 GiB configured guest RAM, 2 vCPU.
- Model: Qwen3-4B Q8_0, 4,284,422,336 bytes, 36 layers.
- Context: 1024.
- The UEFI loader found the model, validated the `.asmbin` header, loaded it, and transferred control through `ExitBootServices`.
- Kernel reported both vCPUs online (2/2), 4094 MiB guest RAM, 19 MiB arena and reached the interactive chat prompt.
- `/status` returned `ready=true`, `cores=2`, `context_capacity=1024`.
- The interactive VM was shut down with `/quit`; QEMU exit code was 0 and no QEMU process remained.

### Reconciled-head batch=1 vs batch=32 benchmark

The same exact #298 EFI/kernel/model/host/2-vCPU/context setup was used. The benchmark prompt was 25 tokens and each run generated 64 tokens. The batch=1 results are the four comparable repetitions from the earlier #298 session; one additional earlier run had a different 15-token/31-token workload and is excluded from the controlled mean. The batch=32 configuration was run six times, all with the same 25/64 token counts.

| Mode | Prefill tok/s (runs) | Mean prefill | Decode tok/s (runs) | Mean decode |
|---|---|---:|---|---:|
| `batch=1` | 9.35, 9.51, 9.48, 9.21 | **9.39** | 8.45, 8.45, 8.06, 8.20 | **8.29** |
| `batch=32` | 17.55, 18.79, 16.59, 18.66, 18.64, 18.51 | **18.12** | 8.24, 8.21, 8.35, 8.35, 8.35, 8.34 | **8.31** |

Derived comparison:
- Prefill: `batch=32` improved mean throughput by **93.1%** (18.12 vs 9.39 tok/s).
- Decode: mean throughput changed by **+0.2%** (8.31 vs 8.29 tok/s), effectively unchanged at this measurement resolution.
- All six batch=32 runs used 25 prompt tokens and 64 generated tokens. The full terminal transcript was saved as `batch32.typescript` (4.3 KiB); its final line records script exit code 0. The QEMU wrapper's `kvm.exit` also contains 0.

### Interpretation and limitations

This exact-head result independently reproduces the main behavior on the reconciled current-main commit: batch 32 nearly doubles short-prompt prefill throughput while leaving decode throughput effectively unchanged. It is not a universal performance claim. The benchmark covers one Qwen3-4B Q8_0 model, one MSI CPU, 2 vCPU, context 1024 and a short fixed prompt. Longer prompts, additional vCPU counts, other models and thermal/frequency-controlled repetitions remain unmeasured.

No source code was changed by the runtime benchmark. PR #298 remains open; no merge was performed. These results must not be attributed to PR #270's old head, and the historical #270 measurements must not be substituted for #298 evidence.


## 11. 2026-12-14 addendum — current-main + Q4_0 reconciliation PR #313 CI

This section records CI evidence for the new reconciliation head only. It must not be conflated with the #298 MSI/OVMF runtime and benchmark evidence in Section 10.

### Exact source and workflow identity

- Repository: [alesha-pro/llm.asm](https://github.com/alesha-pro/llm.asm)
- PR: [#313](https://github.com/alesha-pro/llm.asm/pull/313)
- Head branch: `robertosantosx2:research/batched-prefill-mainline-reconcile-20261214-v2`
- Exact head: `90b72e68cced610d7d057941ae696cef57e93aa3`
- Base: `main`, `1e322b3a3b0780cc1bc49f193e1e9db949b05888`
- CI run: [49247212966](https://github.com/alesha-pro/llm.asm/actions/runs/49247212966) — completed with **failure: 16/17 jobs passed**.
- CodeQL run: [49247212842](https://github.com/alesha-pro/llm.asm/actions/runs/49247212842) — **success**.

### Passing coverage

- `build (all phases)`: PASS, including `make check-all`, `make test-bb-failures` and `make test-q8r`.
- QEMU smoke tests: Qwen3-0.6B Q4_0, Q4_K and Q8_0: all PASS.
- AVX1 and SSE2 build/ISA/boot checks: PASS.
- ARMv8-A token parity and math/Q8_0 QEMU checks: PASS.
- gfx1032 and SM37 toolchain/ISA checks: PASS.
- Both GB202 BM-B QEMU/OVMF simulation suites: PASS.
- Parser fuzzers (replay + short): PASS.
- QEMU/KVM comparative benchmark: PASS.

### CI benchmark (runner only; not MSI evidence)

The CI benchmark used Qwen3-0.6B, 2 GiB guest RAM, 4 vCPU, 3 rounds and 64 decode tokens on an AMD EPYC 7763 runner. Median results:

| Format | Prefill tok/s | Decode tok/s | File size |
|---|---:|---:|---:|
| Q8_0 | 121.07 | 58.60 | 614 MiB |
| Q4_0 | 157.90 | 72.71 | 404 MiB |
| Q4_K | 114.50 | 73.75 | 404 MiB |

These figures are environment-specific CI measurements, not a controlled comparison on the MSI and not a substitute for the #298 exact-head batch=1/batch=32 experiment.

### Sole failing job: external package-repository failure

- Job: `00-engine (Linux x86-64)`.
- It failed during `Install toolchain`, before compilation began.
- `sudo apt-get update` received HTTP `403 Forbidden` from `https://packages.microsoft.com/ubuntu/26.04/prod`; apt then exited with code 100.
- The Ubuntu archive sources were reachable. The failure is an external runner/package-feed availability issue, not a compiler or source diagnostic.
- An integration-triggered rerun was denied by GitHub permissions (`Resource not accessible by integration`); a maintainer/manual rerun may be needed.

### Status and limits

PR #313 remains **Draft and open**. The branch has not been built or run on the MSI; no new OVMF/KVM runtime or hardware performance claim is made for commit `90b72e68`. The #298 results in Section 10 remain tied exclusively to `207033f`. Do not mark the new head fully green until the failed toolchain job is rerun successfully and exact-head functional validation is completed.


## 12. 2026-12-15 addendum — PR #313 exact-head MSI native build, UEFI and inference

This section records the user-provided MSI terminal output for the exact PR #313 head. It supersedes the earlier Section 11 statement that MSI runtime validation was pending. It does **not** replace the outstanding GitHub CI infrastructure rerun and does not claim a controlled batched-prefill performance comparison.

### Source identity and native validation

- Repository: [alesha-pro/llm.asm](https://github.com/alesha-pro/llm.asm)
- PR: [#313](https://github.com/alesha-pro/llm.asm/pull/313)
- Exact checkout: `~/llm-asm-pr313-validation`
- HEAD verified before validation: `90b72e68cced610d7d057941ae696cef57e93aa3`
- `make -j4 all`: PASS.
- `make -j2 check-all`: PASS.
- `make test-bb-failures`: PASS, including Q8_0/Q1_0 batch boundaries 8/9, 32/33 and 128/129, odd GQA ratio 3, forced allocation failures 1/2/3, Q1/Q8 parity and 22 invalid Q1_0 headers. Greedy tokens/logit rows were bit-identical.
- The only worktree status entries after tests were the three untracked `build-bb-fail-1/`, `build-bb-fail-2/`, and `build-bb-fail-3/` evidence build directories; the checked-out source HEAD remained unchanged.

### Native UEFI image and artifact checks

- Kernel: `build/os/asm-llm-os.elf64`, ELF64 x86-64.
- Loader: `build/uefi/BOOTX64.EFI`, PE32+ EFI application for x86-64 (24,576 bytes).
- Image builder: `scripts/mkuefi.sh` plus `scripts/mkuefi_img.py`; the shell script was invoked with Bash. The initial mistaken Python invocation failed immediately with a SyntaxError and did not produce an image; the corrected Bash invocation completed with exit code 0.
- Disk image: `~/logs/llm-pr313-native/uefi-qwen4b-313.img`, approximately 4.0 GiB.
- FAT32 ESP was inspected at its MBR partition offset (1 MiB). It contained:
  - `EFI/BOOT/BOOTX64.EFI`: 24,576 bytes.
  - `LLM/KERNEL.ELF`: 73,968 bytes.
  - `LLM/MODEL.000`: 2,147,483,648 bytes.
  - `LLM/MODEL.001`: 2,136,938,688 bytes.
- Combined model payload: 4,284,422,336 bytes. Both chunks were enumerated by the FAT32 inspection and by the UEFI loader.

### Exact-head OVMF/KVM boot and model load

- Host: MSI Thin 15 B12UC, Intel Core i7-12650H (AVX2+FMA).
- Firmware: OVMF 4M; QEMU 10.2.1 with KVM.
- Guest configuration: 8 GiB configured, 2 vCPU; bare-metal kernel reported 4094 MiB RAM and 2/2 cores online.
- Model: Qwen3-4B Q8_0, 4086 MiB, 36 layers, 32 query heads / 8 KV heads.
- UEFI loader recognized both model chunks, validated the .asmbin header and reported `memory check : OK`.
- Loader completed `reading model`, reported `model loaded : magic OK`, then transferred control through `ExitBootServices`.
- Kernel initialized and reached the interactive bare-metal chat prompt.
- Reported boot time: 161.11 ms; arena: 19 MiB; context capacity: 2048 tokens.

### Functional inference

A virtual keyboard prompt was sent through the QEMU monitor using `sendkey` (COM1 output was captured to a file). The guest received the prompt and generated a coherent answer:

```text
asm-llm> hi
Hello! How can I assist you today? 😊
prefill: 13 tok in 1266.65 ms (10.26 tok/s)
decode : 11 tok in 1314.58 ms (7.61 tok/s, cores=2) ctx=26/2048
```

This confirms model execution and token generation on the exact PR #313 source head in the native UEFI/bare-metal path under OVMF/KVM. The reported throughput is specific to this 2-vCPU QEMU/KVM run; it is not native-host throughput, not an RTX/CUDA result, and not a controlled batch=1 versus batch=32 comparison. Do not compare it directly with the earlier #298 benchmark.

### Evidence files and status

Run directory: `~/logs/llm-pr313-native/ovmf-qwen4b-313/`
- `serial.log`: UEFI loader, model load, kernel startup and inference transcript.
- `qemu.log`: QEMU launcher output.
- `OVMF_VARS.fd`: private writable OVMF variable store.
- Monitor socket: `monitor.sock` while the VM is running.

The guest was still running after the inference check (`VM status: running`). A clean guest shutdown and confirmation that QEMU exited remain operational cleanup steps; preserve the serial log and image.

### Updated gate assessment

- Exact-head native build and checks: PASS.
- Exact-head UEFI image construction and FAT32 contents: PASS.
- Exact-head OVMF/KVM boot, full model load and kernel startup: PASS.
- Exact-head functional Qwen3-4B inference: PASS.
- Controlled MSI performance A/B for the new head: NOT RUN.
- CI: still 16/17 jobs passed, with the single Linux x86-64 toolchain job blocked before compilation by the external Microsoft package feed HTTP 403; CodeQL passed. A maintainer/manual rerun remains outstanding.

PR #313 remains open and Draft; no merge was performed.
