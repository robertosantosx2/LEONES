# llm.asm — Master Plan for Upstream Contributions

**Date:** 2026-12-16  
**Target upstream:** [alesha-pro/llm.asm](https://github.com/alesha-pro/llm.asm)  
**Coordination repository:** [robertosantosx2/LEONES](https://github.com/robertosantosx2/LEONES)  
**Working fork:** [robertosantosx2/llm.asm](https://github.com/robertosantosx2/llm.asm)  
**Program branch:** `research/llm-asm-upstream-contribution-master-plan-2026-12-16`  
**Status:** Portfolio discovery and routing plan; implementation gates not yet closed.

---

## 1. Mission and scope

Organize **all worthwhile contributions we can make to llm.asm** into a coherent, maintainer-friendly upstream program. The destination is the upstream repository maintained by SuperAlesha. LEONES is the research, planning, evidence and coordination authority; the fork is the integration/workbench; upstream PRs are the delivery mechanism.

This is not a Strata integration project. Strata, TensorFold, NEPENTHES and other LEONES work may provide evidence, ideas or isolated reusable algorithms, but no dependency or code port is assumed. Every candidate must be redesigned to respect llm.asm's own architecture, constraints and maintainer direction.

### Mandatory sequence

1. **Identify** existing and potential contributions.
2. **Trace** each candidate's full route: upstream issue, upstream PR history, fork branches/PRs, dependencies, reviews, evidence and current status.
3. **Simplify**: remove duplicate paths, split unrelated concerns, reduce patch size, establish one canonical branch per deliverable and select the least risky upstream route.
4. **Execute**: implement, validate, open or update upstream PRs, answer reviews, rebase as needed and record merge/closure outcomes.
5. **Consolidate**: close superseded work, preserve useful evidence, and maintain a clean fork checkpoint.

No contribution is considered complete merely because it has a branch, a local test, or a draft PR. Code correctness, CI, hardware evidence where relevant, upstream acceptance and post-merge reconciliation are separate states.

## 2. Engineering rules

- Follow LEONES HDAE: human-directed scope, explicit invariants, bounded autonomous iteration, evidence-backed gates and durable checkpoints.
- GitHub-first. Use the MSI only for validation that requires the actual CPU/GPU, firmware or physical device.
- Preserve upstream conventions: NASM, static/no-libc Linux paths, UEFI/bare-metal constraints, existing target architecture, fallback paths and maintainability.
- Prefer a small, single-purpose PR over a large feature bundle. Stack PRs only when the dependency is real and explain the stack explicitly.
- Do not port Strata CUDA/C++ or external runtime dependencies into llm.asm merely because an algorithm is useful.
- Never claim measured performance from source inspection, synthetic tests or a different commit.
- Keep baseline/fallback behavior and exact differential tests for optimized kernels.
- A maintainer RFC or issue should precede broad architectural work (new GPU backend, ARM64, persistence, compiler/JIT, etc.).
- Do not close or rewrite upstream PRs without checking current reviews, CI and maintainer discussion first.

## 3. Portfolio inventory — existing work

### 3.1 Upstream PRs already submitted by our account

Snapshot from the upstream PR search on 2026-12-16. These are the known active/history records to reconcile; open does not mean accepted or merge-ready.

| Upstream PR | Contribution | Current route / decision |
|---|---|---|
| [#413](https://github.com/alesha-pro/llm.asm/pull/413) | Generic `tp_run(fn,n)` callback API, Linux + UEFI | Keep as focused scheduler primitive; assess batching dependency and maintainer feedback. |
| [#411](https://github.com/alesha-pro/llm.asm/pull/411) | UEFI batched-prefill activation preflight sizing | Keep separate and narrow; validate against current batched-prefill path. |
| [#313](https://github.com/alesha-pro/llm.asm/pull/313) | Reconciled batched prefill + blocked attention + Q4_0 support | Canonical current batched-prefill candidate; supersedes earlier port attempts after review. |
| [#298](https://github.com/alesha-pro/llm.asm/pull/298) | Earlier current-main batched-prefill reconciliation | Superseded candidate; compare against #313 and close/mark obsolete only after checking review state. |
| [#289](https://github.com/alesha-pro/llm.asm/pull/289) | RTX 3050 GA107 PCI ID port | Canonical current-main port candidate; compare with #187 before any cleanup. |
| [#271](https://github.com/alesha-pro/llm.asm/pull/271) | Qwen3.5 expert offload with exact VRAM reserve | Keep as the current focused offload candidate; audit review and physical validation boundary. |
| [#270](https://github.com/alesha-pro/llm.asm/pull/270) | Batched-prefill re-port | Superseded by #298/#313; avoid parallel maintenance. |
| [#268](https://github.com/alesha-pro/llm.asm/pull/268) | UEFI retry-cleanup extraction | Keep independent from batched prefill; correctness/firmware cleanup contribution. |
| [#267](https://github.com/alesha-pro/llm.asm/pull/267) | SM86 Q4_K/Q6_K scoreboard audit plan | Research-only; implementation only if hardware reproduction demonstrates a defect. |
| [#187](https://github.com/alesha-pro/llm.asm/pull/187) | Original GA107 PCI ID | Earlier route; compare with #289 and avoid duplicate live submissions. |
| [#181](https://github.com/alesha-pro/llm.asm/pull/181) | Original batched-prefill + blocked attention | Historical source; current-main ports are #270/#298/#313. |
| [#146](https://github.com/alesha-pro/llm.asm/pull/146) | Runtime-dispatched 256-bit AVX-VNNI A5 Q8 | Keep as independent CPU-kernel optimization; verify review and benchmark evidence. |
| [#112](https://github.com/alesha-pro/llm.asm/pull/112) | Earlier batched-prefill + AVX-VNNI integration | Closed unmerged; historical design/evidence, not current base. |
| [#99](https://github.com/alesha-pro/llm.asm/pull/99) | Runtime-dispatched AVX-VNNI Q8 kernel | Closed unmerged; useful historical implementation; #146 is a distinct A5 path. |
| [#97](https://github.com/alesha-pro/llm.asm/pull/97) | Qwen3-8B geometry and projection definitions | Merged; preserve as accepted precedent. |
| [#54](https://github.com/alesha-pro/llm.asm/pull/54) | Earlier AVX-VNNI Q8 kernel | Closed unmerged; superseded by later mainline port. |

**Review snapshot (2026-12-16):** queried review submissions and inline review threads for #313, #411, #413, #268, #271 and #289; the connector returned no submitted review records or inline threads for those six PRs. #146 has automated Capy review comments (one earlier potential medium finding, followed by a later "no issues" result); this is not equivalent to maintainer approval. CI/check state and maintainer discussion must still be checked live before each action.

**Important:** this list is a search snapshot, not a substitute for checking each PR's live review threads, checks, base SHA and mergeability immediately before execution.

### 3.2 Working-fork PRs not yet delivered upstream

| Fork PR | Work | Simplification / route |
|---|---|---|
| [#14](https://github.com/robertosantosx2/llm.asm/pull/14) | Paged KV arena, COW, radix prefix cache, continuous batching, speculative verification | Major candidate; keep isolated. First compare the subsystem with existing upstream paged-KV (#107) and current runtime APIs. Propose as RFC or split by independently useful capabilities before upstream code PR. |
| [#13](https://github.com/robertosantosx2/llm.asm/pull/13) | Earlier scheduler import | Superseded by #14; historical only. |
| [#12](https://github.com/robertosantosx2/llm.asm/pull/12) | Transactional Qwen3 restore publication gate | Part of a stacked FlashKV/session-restore chain. Do not upstream as a monolith; first establish maintainer interest and a minimal session API. |
| [#11](https://github.com/robertosantosx2/llm.asm/pull/11) | Canonical model/layout fingerprint | Dependency of restore chain; retain only if the restore proposal is accepted. |
| [#10](https://github.com/robertosantosx2/llm.asm/pull/10) | Lazy model/tokenizer identity cache | Dependency of restore chain; avoid standalone feature creep. |
| [#9](https://github.com/robertosantosx2/llm.asm/pull/9) | Pure NASM SHA-256 | Reusable primitive, but upstream justification should be tied to a concrete consumer and compared with existing hash utilities. |
| [#8](https://github.com/robertosantosx2/llm.asm/pull/8) | Dedicated Linux KV mapping ownership | Potentially useful independently, but requires proving benefit and reconciling with current paged KV / model lifecycle. |
| [#5](https://github.com/robertosantosx2/llm.asm/pull/5) | MoE M2 deterministic residency simulator RFC | Research/specification only. Simplify and compare with existing expert offload before proposing a production policy API. |
| [#4](https://github.com/robertosantosx2/llm.asm/pull/4) | MoE M1 CSR grouping primitive | Implementation not yet runtime-validated. Candidate only if current router/dispatch path has a real grouping need and an exact caller. |
| [#3](https://github.com/robertosantosx2/llm.asm/pull/3) | Q8_0 batched-prefill contract audit | Documentation support for the batched-prefill line; fold useful findings into its canonical docs/tests rather than creating a permanent standalone feature. |
| [#2](https://github.com/robertosantosx2/llm.asm/pull/2) | Strata expert-residency lessons | Research note only; extract generic invariants, not Strata code or policy. |
| [#1](https://github.com/robertosantosx2/llm.asm/pull/1) | Isolated Q8 AVX2 vs AVX-VNNI microbenchmark | Validation asset; complete or archive based on whether it resolves the attribution question for #146. |

### 3.3 Historical upstream work and existing baseline

- Upstream #107 provides the paged-KV foundation referenced by earlier batching work. Any new scheduler contribution must extend rather than duplicate it.
- Upstream #153 supplied thread-pool improvements used by the `tp_run` route.
- Upstream #300 supplied Q4_0 batched-prefill support incorporated by #313.
- Earlier #98/#99/#112 work is historical context; do not resurrect stale branches when a current-main port exists.
- #97 is merged and is an accepted example of focused geometry validation.
- The scheduler in fork #14 is currently documented as an isolated subsystem: it does not yet replace or connect to the production inference path.

## 4. Contribution families and candidate backlog

The following families cover existing commitments and plausible new work. Priority is provisional until the trace and simplification gates are complete.

### A. CPU kernels, quantization and dispatch — P0/P1

**Existing:** #146, #99, #54; fork microbenchmark #1; batched prefill #313.

**Candidates:**
- Finish exact AVX2 vs AVX-VNNI A5 Q8 validation and characterize shape/scale thresholds.
- Evaluate the open upstream SSE2 batched Q8 prefill request (#269) as a small compatibility/fallback contribution.
- Audit Q4/Q6 kernel correctness and scoreboard behavior on SM86 (#164/#267) before proposing code changes.
- Explore additional CPU kernels only where a measured workload and reference differential test exist.

**Simplification:** separate each ISA/kernel change from batching, scheduler and UEFI memory changes. Keep one baseline implementation and runtime dispatch with explicit feature checks.

**Acceptance:** exact output/logit parity within defined tolerance, all supported ISA builds, fallback coverage, CI, repeated hardware benchmark with raw receipts.

### B. Batched prefill, attention and thread-pool scheduling — P0

**Existing:** #181, #270, #298, #313, #411, #413; fork #3 and #7.

**Canonical route:** #313 for batched transformer/blocked attention; #413 for generic callback API; #411 for UEFI activation preflight. Keep #268 UEFI retry cleanup separate.

**Simplification:**
1. Resolve whether #413 must merge before #313 or can remain an independent follow-up.
2. Ensure #313 contains only the batched path and its direct correctness/allocation dependencies.
3. Keep UEFI preflight sizing in #411 if it is independently reviewable; avoid duplicate sizing logic.
4. Treat #181/#270/#298 as superseded history once the canonical PR is confirmed.

**Acceptance:** Q8/Q4 parity, Q1/unsupported fallback, odd GQA and batch boundaries, allocation-failure rollback, Linux and UEFI builds, OVMF smoke, no regression in AVX1/SSE2 baselines, and current-main CI.

### C. KV storage, paged scheduler, prefix reuse and speculative verification — P0/P1

**Existing:** fork #14/#13, #8; upstream #107; FlashKV #8–#12.

**Candidate decomposition:**
- C1: document current upstream #107 behavior and identify a concrete gap.
- C2: scheduler API / admission / cancellation only, if not already covered.
- C3: radix prefix reuse and COW only if not duplicated by existing cache facilities.
- C4: stale-work/version fencing and deterministic lifecycle tests.
- C5: speculative verification only after a real executor integration contract exists.
- C6: session persistence/restore as a separate optional RFC, not bundled into live KV scheduling.

**Simplification:** fork #14 is too broad to submit as one feature PR without an upstream gap analysis. Build a comparison matrix against #107 and current inference scheduling. Do not add a second KV page allocator if the existing implementation can be extended.

**Acceptance:** single-owner/thread-safety contract, exact page/refcount invariants, cancellation and stale-completion tests, deterministic prefix differential tests, memory bounds, real inference-path integration and measured benefit.

### D. MoE routing, expert grouping and residency/offload — P1

**Existing:** upstream #271; fork #2/#4/#5; upstream issue context around Qwen3.5 and MoE support.

**Candidate decomposition:**
- D1: keep #271 as the current concrete offload contribution.
- D2: establish whether stable CSR grouping is needed by an actual MoE execution path before promoting M1.
- D3: model residency policy as a separate deterministic policy component only if it can be integrated without duplicating #271's exact placement and VRAM accounting.
- D4: later consider asynchronous expert transfer only with explicit source lifetime, destination ownership and completion fences.

**Simplification:** do not submit M1 and M2 as speculative layers without a production consumer. Prefer one narrow offload improvement with exact byte accounting and a reproducible test matrix.

**Acceptance:** no mandatory tensor evicted, exact memory accounting, safe fallback, deterministic routing parity, CPU/GPU correctness and hardware evidence on supported GPU.

### E. UEFI loader, memory preflight and recovery — P1

**Existing:** #268, #411; fork #7 and #13 historical work.

**Candidates:** loader allocation/retry correctness, resource ownership, file-handle cleanup, stack alignment, fragmented-memory diagnostics, bounded allocations and recoverable failure reporting.

**Simplification:** one bug/fix per PR; do not mix loader cleanup with transformer performance. Preserve firmware ABI and test every partial-acquisition failure path.

**Acceptance:** OVMF/QEMU tests, failure injection, no stale handles/double free, ABI alignment and all-phase build.

### F. GPU architecture enablement and hardware support — P1/P2

**Existing:** #187/#289 GA107; #267 SM86 audit. Upstream issues #150 (GA106), #164 (SM86), #314 (AMD RDNA4), #133 (AMD GPU/iGPU/NPU), #188 (Linux GPU preflight).

**Candidates:**
- Finish one canonical GA107 PCI-ID contribution and retire the duplicate route only after checking review/CI.
- Resolve SM86 audit only with reproducible hardware evidence; do not change SASS based on static suspicion alone.
- Consider a small Linux GPU preflight/reporting contribution (#188) if it fits the existing driver architecture.
- AMD RDNA4 is a separate backend program requiring maintainer approval, hardware access and architecture design; not a quick PR.

**Simplification:** hardware detection/metadata, driver initialization, kernel backend and runtime support are distinct milestones. Never imply PCI enumeration means inference support.

**Acceptance:** device identity and capability reporting, build/boot validation, hardware smoke, safe unsupported-device behavior and no regression on existing NVIDIA targets.

### G. ARM64 and additional CPU architectures — P2

**Existing upstream issues:** #55 and #76; community/experimental Phase 01 work discussed in #190. LEONES has a mobile ARM64 research dossier.

**Candidate:** a staged Phase 01 portable CPU engine contribution, not an immediate port of the entire GPU/UEFI stack.

**Simplification:** first ask the maintainer which architecture and directory boundaries are welcome. Separate portable scalar correctness, NEON kernels, build tooling and platform runtime. RISC-V is not bundled with ARM64.

**Acceptance:** cross-build, native hardware execution, exact parity, benchmark receipts and explicit feature matrix.

### H. Tokenizer and model ingestion — P2

**Research:** LEONES TOKS assessment, Qwen geometry/checkpoint preflight work and existing exporter tooling.

**Candidates:** improve model/tokenizer validation, artifact identity, malformed-input diagnostics, export reproducibility and exact tokenizer compatibility. A third-party tokenizer library is not assumed to be acceptable in a pure-NASM runtime.

**Simplification:** prefer a small read-only validation tool or test harness outside the runtime over adding a dependency to the zero-libc engine. Only propose a runtime change if the maintainer wants the capability and exact parity can be demonstrated.

### I. Session persistence and FlashKV — P2 / maintainer RFC first

**Existing:** fork #8–#12.

**Candidate:** optional save/restore of Qwen3 session state with exact model/tokenizer/layout identity, integrity checks and transactional publication.

**Simplification:** first submit an RFC describing user value, threat/failure model, format ownership and minimal API. Do not upstream the five-PR stack until maintainers confirm the feature belongs in llm.asm. Keep persistence distinct from live KV eviction/prefix caching.

**Acceptance:** corrupted/stale/incompatible session rejection, failure-atomic restore, mapping ownership safety, reproducible format tests and continuation parity.

### J. Toolchain, static verification, tests and documentation — P1/P2

**Existing:** #267 research audit, geometry checks #97, CI coverage in #313/#413.

**Candidates:** NASM ABI/static audits, allocation-failure harnesses, reproducible benchmarks, build matrix, fuzzing, kernel scoreboard audit tooling, clear platform/VRAM/RAM requirements and exact commands for published results.

**Simplification:** land standalone CI/test/docs improvements where they close a concrete gap; avoid giant general-purpose frameworks.

**Acceptance:** deterministic CI, clear failure diagnostics, no unsupported performance claims, reproducible command and artifact manifest.

## 5. Upstream issue opportunity map

The currently visible upstream issue set suggests the following opportunities; these are leads, not commitments:

| Issue | Topic | Program treatment |
|---|---|---|
| [#269](https://github.com/alesha-pro/llm.asm/issues/269) | SSE2 batched Q8 prefill | Candidate for CPU compatibility lane after #313 stabilizes. |
| [#164](https://github.com/alesha-pro/llm.asm/issues/164) | SM86 indexed Q4/Q6 scoreboard | Reproduction/audit first; code only after proof. |
| [#188](https://github.com/alesha-pro/llm.asm/issues/188) | Linux GPU VRAM/NVRM preflight | Small diagnostic candidate; inspect existing implementation before design. |
| [#150](https://github.com/alesha-pro/llm.asm/issues/150) | GA106 bare-metal support | Hardware support opportunity, separate from GA107 metadata. |
| [#55](https://github.com/alesha-pro/llm.asm/issues/55) | ARM64/RISC-V port request | Maintainer-guided architecture RFC; split architectures. |
| [#76](https://github.com/alesha-pro/llm.asm/issues/76) | Raspberry Pi 5 reproduction | Evidence and possible ARM64 Phase 01 validation. |
| [#190](https://github.com/alesha-pro/llm.asm/issues/190) | ARM64 Phase 01 port | Audit provenance, license, tests and upstream suitability before reusing. |
| [#314](https://github.com/alesha-pro/llm.asm/issues/314) | AMD RDNA4 backend | Separate long-term program; ask maintainer before implementation. |
| [#133](https://github.com/alesha-pro/llm.asm/issues/133) | AMD GPU/iGPU/NPU | Architecture research only until backend boundary is agreed. |
| [#198](https://github.com/alesha-pro/llm.asm/issues/198) | Qwen4 hybrid CPU/GPU feasibility | Research/measurement; avoid implying a feature exists. |
| [#277](https://github.com/alesha-pro/llm.asm/issues/277) | Qwen4 task understanding RFC | Out of core low-level runtime scope unless maintainer requests it. |
| [#96](https://github.com/alesha-pro/llm.asm/issues/96) | Community optimization suggestions | Triage individually; verify claims and license. |

Closed issues #348, #293 and earlier bug reports are useful evidence/history, not open work unless a new reproducible defect appears.

## 6. Simplification and routing gates

Every candidate receives a record with these fields before implementation:

1. **User/maintainer value:** what capability or defect does it address?
2. **Existing upstream coverage:** issue, code path, API and prior PRs.
3. **Our history:** fork PRs, branches, commits, tests and superseded attempts.
4. **Smallest deliverable:** one reviewable change with explicit non-goals.
5. **Dependencies:** only real compile/runtime dependencies; avoid artificial PR stacks.
6. **Architecture fit:** NASM/no-libc/static Linux/UEFI constraints.
7. **Proof plan:** unit/differential/fuzz/CI/OVMF/hardware/benchmark as applicable.
8. **Upstream route:** existing issue, maintainer RFC, direct PR or no-go.
9. **Exit condition:** merge, explicit maintainer rejection, superseded or archived.

### Candidate scoring

Score each dimension 0–3: maintainer/user value, architecture fit, evidence readiness, implementation feasibility, and reviewability. Record risk separately (low/medium/high). A high total does not override maintainer direction or an architecture mismatch.

**Decision labels:**
- `UPSTREAM_NOW`: narrow, useful, evidence-ready.
- `RFC_FIRST`: broad or architectural; ask maintainer before implementation.
- `RESEARCH`: evidence gap remains.
- `DEFER`: dependency or opportunity not ready.
- `NO_GO`: duplicates upstream, conflicts with project constraints or lacks defensible value.
- `SUPERSEDED`: retain history; no further implementation.

## 7. Execution waves

### Wave 0 — Portfolio normalization (first)

- Recheck all live upstream PRs, review threads, CI, base/head SHAs and maintainer comments.
- Recheck fork PRs #1–#14 and their dependency graph.
- Mark canonical vs superseded branches.
- Compare fork scheduler #14 with upstream #107 and current scheduler/runtime code.
- Confirm the current status of #313/#411/#413/#268/#271/#289/#146.
- Create one contribution register and one dependency graph.
- Do not create new feature branches before the canonical routes are approved.

**Exit:** every known contribution has a disposition and one owner/next action.

### Wave 1 — Close reviewable current-main contributions

Prioritize existing narrow PRs that already have meaningful evidence:
1. #413 thread-pool callback API.
2. #313 batched prefill reconciliation.
3. #411 UEFI activation preflight.
4. #268 UEFI retry cleanup.
5. #271 expert offload.
6. #289 GA107 PCI metadata.
7. #146 AVX-VNNI A5 Q8.

The order may change according to maintainer feedback and dependency constraints. Avoid parallel review churn on duplicate batching and GA107 branches.

**Exit:** accepted/rejected/blocked disposition for each PR, with follow-up split only where necessary.

### Wave 2 — Scheduler and KV contribution decision

- Complete the #14 vs #107 source-level comparison.
- Identify exactly what #14 adds that upstream does not already provide.
- Propose a small RFC to SuperAlesha before implementation if the gap is architectural.
- Split prefix cache, scheduling, speculative verification and persistence into separate decisions.
- Upstream only the smallest demonstrably useful piece.

**Exit:** maintainer-aligned route and one minimal implementation proposal, or documented no-go.

### Wave 3 — MoE and memory management

- Finish #271 review/validation.
- Decide whether M1 CSR grouping has a real consumer.
- Decide whether M2 residency policy adds value beyond the existing offload implementation.
- Do not implement asynchronous transfer until lifecycle/ownership requirements and an execution path are established.

**Exit:** one focused MoE roadmap with no duplicate cache/policy subsystem.

### Wave 4 — CPU and architecture coverage

- Evaluate SSE2 batched prefill #269.
- Close the AVX-VNNI measurement attribution question.
- Reproduce SM86 issue #164 if hardware and protocol permit.
- Decide whether ARM64 Phase 01 merits a maintainer-guided contribution.
- Keep AMD GPU as a separately authorized backend initiative.

**Exit:** each candidate has evidence and a go/no-go decision.

### Wave 5 — Optional features and quality infrastructure

- Session persistence/FlashKV RFC.
- Tokenizer/model-ingestion validation improvements.
- Static ABI and failure-injection test improvements.
- Reproducible benchmark and documentation contributions.

**Exit:** only features accepted in principle by maintainers become implementation work.

### Wave 6 — Consolidation

- Rebase active fork branches on current upstream main.
- Close/label superseded fork PRs without deleting useful evidence.
- Ensure one canonical branch per open contribution.
- Record merged upstream commit SHAs and backport status.
- Run a clean build/test matrix and hardware smoke only where required.
- Publish a final portfolio checkpoint and next release of the plan.

## 8. Required validation matrix

| Contribution type | Required proof |
|---|---|
| CPU SIMD/kernel | scalar/AVX2 reference differential, feature dispatch, fallback builds, repeated hardware benchmark |
| Batched prefill/attention | logits/output parity, GQA and boundary cases, Q4/Q8, allocation-failure tests, Linux + UEFI build |
| Scheduler/KV | deterministic reference model, page/refcount invariants, stale completion, cancellation, memory bounds, integration test |
| MoE/offload | routing parity, exact VRAM accounting, fallback, no mandatory-weight eviction, physical GPU test |
| UEFI/loader | NASM warning-clean build, OVMF/QEMU, injected partial failures, resource ownership and ABI checks |
| GPU/backend | PCI/capability detection, supported-device smoke, unsupported-device safety, physical hardware test |
| ARM64 | cross-build and native board execution, scalar/NEON parity, benchmark and artifact provenance |
| Persistence | corrupt/stale/incompatible input rejection, failure-atomic publication, ownership and continuation parity |
| Docs/tooling | commands reproduced, claims scoped to exact commits, generated artifacts/hashes and CI |

Every benchmark receipt must include repository commit, model/artifact hash, command, hardware/software, build flags, warmup/repetitions, raw output, checksums and limitations. Distinguish `BUILT`, `CI_PASS`, `FUNCTIONAL`, `HARDWARE_VALIDATED`, `MEASURED` and `UPSTREAM_MERGED`.

## 9. Initial portfolio priority

| Priority | Workstream | Initial decision |
|---|---|---|
| P0 | Batched prefill + thread-pool | Finish/reconcile existing upstream PRs; no duplicate implementation. |
| P0 | Expert offload | Continue #271 review and exact validation. |
| P0 | CPU AVX-VNNI | Resolve #146 with attribution-grade evidence. |
| P1 | UEFI cleanup/preflight | Keep #268 and #411 narrow and independent. |
| P1 | GA107 support | One canonical route: #289 vs #187. |
| P1 | Paged KV scheduler | Audit #14 against #107; RFC/split before upstream. |
| P1 | SSE2 prefill | Investigate #269 after batching baseline. |
| P1 | SM86 scoreboard | Reproduction before code. |
| P2 | MoE M1/M2 | Defer implementation until production consumer is identified. |
| P2 | ARM64 Phase 01 | Maintainer-guided RFC and evidence audit. |
| P2 | FlashKV/session restore | RFC first; optional feature. |
| P2 | AMD backend | Separate long-term program, maintainer approval required. |
| P2 | Tokenizer/ingestion | Prefer external validation tooling; runtime dependency not assumed. |

## 10. Governance and checkpoint format

The plan is the portfolio authority for llm.asm contributions within LEONES. Each workstream should have:
- one issue in LEONES with upstream links;
- one canonical branch in the fork when implementation is authorized;
- one upstream issue/RFC/PR as appropriate;
- a short design note with invariants and non-goals;
- a validation receipt and evidence links;
- a disposition: active, blocked, merged, superseded, deferred or no-go.

Checkpoint template:

```text
Workstream:
Upstream issue/PR:
Fork PR/branch:
Canonical commit:
Dependencies:
Current gate:
Evidence:
Open review requests:
Blockers:
Next bounded action:
Exit condition:
```

### Immediate next actions

1. Reconcile live metadata/reviews for #313, #411, #413, #268, #271, #289 and #146.
2. Build the fork/upstream dependency graph for #8–#14 and #1–#5.
3. Compare scheduler #14 with upstream #107.
4. Produce a one-page maintainer-facing proposal for any architectural candidate; do not send a broad roadmap as a code PR.
5. Update this plan with exact current states and open one LEONES tracking issue for the program.

**Tracking issue:** [LEONES #426](https://github.com/robertosantosx2/LEONES/issues/426).  
**Plan review PR:** [LEONES #425](https://github.com/robertosantosx2/LEONES/pull/425).

---

**Non-goal:** this plan does not authorize implementation of every candidate. It authorizes portfolio discovery, simplification and evidence gathering. Each feature's implementation scope is opened only after its routing gate is passed and remains subject to human acceptance and upstream maintainer direction.


## 11. Live portfolio checkpoint — 2026-12-16 (Wave 0)

This section supersedes earlier assumed mergeability or branch-cleanliness statements. It records a live GitHub metadata/check-run audit; it does not change any llm.asm PR.

### Upstream PRs

| PR | Live state | Head | Mergeability / evidence | Portfolio disposition |
|---|---|---|---|---|
| #413 generic `tp_run` | Open, Draft | `4e6927e6456a72d4a5ab064f0ff86b7e0704ab9b` | GitHub reports mergeable; 22/22 check-runs succeeded, including CodeQL and UEFI/OVMF simulation. No human review submitted. | **UPSTREAM_NOW candidate** after maintainer review; strongest current low-risk candidate. |
| #411 UEFI activation preflight | Open, Draft | `258c24f54f45d42b1984d0dfaebcd4deeb728a36` | Mergeable; one focused commit; no human review submitted. | Keep independent and narrow. |
| #313 batched prefill | Open, Draft | `90b72e68cced610d7d057941ae696cef57e93aa3` | Dirty/non-mergeable. 19/20 checks succeeded; Linux x86-64 failed before compilation on external package-feed HTTP 403. Exact-head MSI build/tests and OVMF/KVM functional inference were recorded in the PR. | Canonical implementation/evidence candidate, but reconcile conflicts and obtain a clean CI run. |
| #298 | Open, non-Draft | `207033f2365c681ffcdc9cf2278add06f3ce6080` | Dirty/non-mergeable; older reconciliation. | Historical predecessor; do not run as a parallel delivery track. |
| #270 | Open, Draft | Earlier generation | Older re-port of #181; superseded in reconciliation lineage. | Historical/superseded candidate; preserve evidence until maintainer accepts successor. |
| #289 GA107 | Open, Draft | `23b47ac2b99c4a6a5152cc45b3ca399e69a66535` | Dirty/non-mergeable; no submitted human review found. | Reconcile against #187; one canonical PCI-ID change only. |
| #271 expert offload | Open, Draft | `26b5da604d9e4be330b8ddc0c150a44b31f56a7c` | Dirty/non-mergeable; no submitted human review found. | Rebase/review before any readiness claim. |
| #268 UEFI retry cleanup | Open, Draft | `bb49ffde71d85bc608357ba9685d2b66b47d3759` | Mergeable; three commits, one file; blocked pending review. | Keep as an independent narrow change. |
| #146 AVX-VNNI | Open, non-Draft | `2be6675df6a480b4129509b54fe3d727f7fa9f7f` | Dirty/non-mergeable after later upstream merges. The available 10/10 check-runs and MSI/AVX1 validation are for this exact head. Maintainer explicitly requested rebase onto current main. | Preserve exact-head evidence, rebase, rerun checks and required physical differential tests. |

Automated Capy review comments are not maintainer approval. #146 has positive maintainer feedback on an earlier review cycle, but current main conflicts must be resolved before merge.

### Fork dependency and scope findings

- Fork #14 is open, clean/mergeable at `a4f3a0edd66be6c8e1e818536c8a30ab4b51802a`, with 17 commits and 10 changed files. Fork #13 is closed/unmerged and is the earlier scheduler import.
- Upstream #107 is closed and implements a core-runtime KV layout/prefetch/batched-attention optimization (Linux head-major mapping, block-table prefetch and paired-head batching). Fork #14 is a separate isolated NASM subsystem: page arena, COW, radix prefix cache, continuous batching and speculative verification, with native and Python reference tests. **#14 is not a duplicate of #107**, but is a larger architectural proposal with no established upstream integration boundary. RFC/design alignment must precede upstream code.
- Fork #8–#12 form a linear persistence chain: #8 → #9 → #10 → #11 → #12. Downstream PRs target preceding feature branches; keep the stack grouped and do not promote out of order. RFC first.
- Fork #4/#5 are MoE M1/M2 research proposals on an older integration base; require a real runtime consumer and explicit reconciliation with #271.
- Fork #3 is a Q8_0 batched-prefill contract audit and can feed documentation/tests for the canonical batching path.
- Fork #1 is an AVX2/VNNI microbenchmark evidence track, not an upstream feature by itself.
- Fork #2 is research notes; extract generic invariants only, not Strata-specific code or policy.

### Revised Wave 0 order

1. Complete reviews/comments/checks audit for remaining PRs and capture exact head/base SHAs.
2. Build the exact fork dependency DAG, including the #8–#12 stack and #14/#13 ancestry.
3. Reconcile only the narrow, high-confidence upstream PRs first: #413, #411 and #268; preserve #313 as canonical batching work but resolve its dirty state and external CI failure.
4. Rebase #146, #289 and #271 only after their conflicts are inspected; do not reuse evidence across SHAs.
5. Produce a maintainer-facing RFC for #14 before splitting it into any smaller upstream implementation.
6. Keep FlashKV and MoE research gated until upstream acceptance and concrete consumers are established.

### Evidence and tracking

- Live execution log: [LEONES issue #426](https://github.com/robertosantosx2/LEONES/issues/426).
- Master-plan review: [LEONES PR #425](https://github.com/robertosantosx2/LEONES/pull/425).
- This checkpoint is a GitHub metadata/source review. It does not claim that every fork PR's tests have been run in this session.

