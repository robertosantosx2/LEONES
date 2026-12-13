# llm.asm — Batched prefill, UEFI/KVM validation and parallel PR research

**Archive date:** 2026-12-13  
**Project:** LEONES / llm.asm  
**Status:** Research and software gates recorded; the latest MSI OVMF/KVM run is prepared but not yet launched.  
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

### Latest MSI preflight snapshot — runtime NOT started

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

**Decision:** do not launch QEMU with only 4.0 GiB host MemAvailable. Close unneeded Chrome sessions gracefully, leave the compiler/system processes alone, and recheck `free -h`. Target at least 7 GiB MemAvailable before choosing guest RAM and starting a detached KVM run. This is a conservative operational threshold, not a guarantee of zero memory pressure.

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
