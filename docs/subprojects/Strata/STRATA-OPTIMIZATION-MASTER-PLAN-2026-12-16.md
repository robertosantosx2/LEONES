# Strata optimization — master execution plan

**Date:** 2026-12-16  
**Status:** EXECUTION ACTIVE — six tracked workstreams opened  
**Owner of research, integration control and evidence:** LEONES  
**Runtime implementation boundary:** robertosantosx2/Strata fork; upstream contributions only after explicit acceptance gates.

## 1. Mission

Deliver a maintainable, opt-in Strata optimization stack with independently reviewable improvements to:
1. KV representation and residency (KVarN, QSA lifecycle, live KV tiering).
2. Expert routing and observation (WYN, Qwen4Exp Oracle).
3. Expert transfer and cold storage (Adaptive DMA, GGUF ColdStore, managed trunk).
4. Reproducible measurement and model-quality validation.

Preserve default behavior and existing formats until a feature passes its correctness, compatibility, quality, memory and performance gates. LEONES is the research/control plane; Strata fork is the implementation plane; Niko1221/Strata is the upstream destination. Never develop directly on either repository's main branch.

## 2. Source-of-truth repositories and observed bases

| Repository | Role | Observed main SHA (2026-12-16) |
|---|---|---|
| Niko1221/Strata | Upstream engine; read-only contribution target | 51c71e19b53e8628e2c54809a497d2d75525a7c5 |
| robertosantosx2/Strata | Runtime implementation fork | 5b855388e995d2856d4f435460d7a51555edee3a |
| robertosantosx2/LEONES | Research, contracts, integration records and execution control | ea69f5ea5924827d976a68953cceff913449de71 |

These SHAs are audit anchors, not permanent pins. Every implementation task must record the exact upstream base and fork base it uses and refresh its source audit before coding. The earlier PR review used older Strata bases; do not assume those audits describe current main.

## 3. Execution workstreams

Six independent issue threads are the execution lanes:

| Lane | LEONES issue | Scope | Initial status |
|---|---|---|---|
| A | [#412 KVarN runtime integration](https://github.com/robertosantosx2/LEONES/issues/412) | K4V2 production integration into Strata QSA | SOURCE AUDIT REFRESHED; upstream #10071 candidate under review; production integration blocked on quality/lifecycle/rebase gates |
| B | [#413 Adaptive DMA](https://github.com/robertosantosx2/LEONES/issues/413) | Fork PR #9–#12 lifecycle, admission, build gates and GGUF mmap | IMPLEMENTATION STACK OPEN |
| C | [#414 WYN + Oracle](https://github.com/robertosantosx2/LEONES/issues/414) | Independent routing math and verifier observability | UPSTREAM REVIEW OPEN |
| D | [#415 ColdStore + managed trunk](https://github.com/robertosantosx2/LEONES/issues/415) | Native-vs-adapter offsets, bounded GGUF streaming, managed trunk | DESIGN/IMPLEMENTATION REVIEW |
| E | [#416 Live KV tiering + CoRE/APP](https://github.com/robertosantosx2/LEONES/issues/416) | Coordinate representation, residency, snapshots and prefix policy | DESIGN RECONCILIATION |
| F | [#417 Observability + benchmarks](https://github.com/robertosantosx2/LEONES/issues/417) | Common manifests, NEPENTHES integration, quality/performance gates | PROTOCOL TO DEFINE |

Each issue is an execution thread. Update the issue with immutable commits, PR URLs, test evidence, blockers and next action. Keep cross-lane dependencies explicit; do not create a second scheduler or duplicate telemetry system.

## 4. Current PR map

### 4.1 Upstream Strata

| PR | Topic | Current recorded status | Master-plan treatment |
|---|---|---|---|
| [#9675](https://github.com/Niko1221/Strata/pull/9675) | PR9539 upstream validation | Open | DMA baseline/validation reference; not the four-PR fork stack |
| [#9680](https://github.com/Niko1221/Strata/pull/9680) | Watch Your Norms token-alpha routing calibration | Open | Lane C; math and regression review |
| [#9677](https://github.com/Niko1221/Strata/pull/9677) | Qwen4Exp verifier Oracle trace | Open | Lane C; trace semantics and overhead |
| [#9415](https://github.com/Niko1221/Strata/pull/9415) | GGUF ColdStore source adapter design | Open | Lane D; document/contract |
| [#9035](https://github.com/Niko1221/Strata/pull/9035) | Live KV tiering distinct from snapshot persistence | Open | Lane E; compare with KVarN and #8512 |
| [#8891](https://github.com/Niko1221/Strata/pull/8891) | Qwen4 OMP-v3 MTP compatibility experiment | Open | Lane F; separate compatibility experiment |
| [#8775](https://github.com/Niko1221/Strata/pull/8775) | GGUF adapter/native ColdStore offset boundary | Open | Lane D; diagnostic and correctness boundary |
| [#8774](https://github.com/Niko1221/Strata/pull/8774) | Inkling CUDA SM86 build evidence | Open | Lane F; build evidence only |
| [#8773](https://github.com/Niko1221/Strata/pull/8773) | Inkling SQ-10 MSI bring-up | Open | Lane F; hardware evidence |
| [#8772](https://github.com/Niko1221/Strata/pull/8772) | Qwen4 GSQ-RCO MSI benchmark | Open | Lane F; single-run evidence, not general performance |
| [#7552](https://github.com/Niko1221/Strata/pull/7552) | Bounded GGUF adapter-backed cold expert storage | Open, Draft | Lane D; no runtime validation claimed |
| [#7449](https://github.com/Niko1221/Strata/pull/7449) | CPU-preferred managed CUDA trunk | Open, Draft | Lane D; keep independent from ColdStore |
| [#7448](https://github.com/Niko1221/Strata/pull/7448) | Keep adapter-backed experts off native ColdStore offsets | Open, Draft | Lane D; correctness boundary |

PR metadata was checked on 2026-12-16. Open does not mean ready, accepted or validated. Recheck status, CI and review threads before each action.

### 4.2 Strata fork

| PR | Topic | Base/dependency | Treatment |
|---|---|---|---|
| [#9](https://github.com/robertosantosx2/Strata/pull/9) | Adaptive DMA source lifetime/fences | PR9539 validation branch | Lane B foundational contract |
| [#10](https://github.com/robertosantosx2/Strata/pull/10) | Fetch admission and dst2 routing | PR9539 validation branch | Lane B independent audit |
| [#11](https://github.com/robertosantosx2/Strata/pull/11) | CUDA file-pinning build gate/diagnostics | PR9539 validation branch | Lane B build/observability gate |
| [#12](https://github.com/robertosantosx2/Strata/pull/12) | Segmented adaptive DMA for GGUF mmap | Based on #11 | Lane B dependent implementation |

Do not merge this stack in arbitrary order. Reconcile diffs and base relationships first. PR #12 depends on #11; #9 and #10 are complementary contracts and must be reconciled with the implementation.

### 4.3 LEONES research PRs and KVarN integration history

| PR | Topic | Status at audit | Treatment |
|---|---|---|---|
| [#316](https://github.com/robertosantosx2/LEONES/pull/316) | WYN audit | Open, Draft | Lane C |
| [#317](https://github.com/robertosantosx2/LEONES/pull/317) | Betelgeuse-to-Strata Qwen4 transfer plan | Open, Draft | Lane C; data consumer, not a predictor implementation |
| [#402](https://github.com/robertosantosx2/LEONES/pull/402) | CoRE/APP coordinated KV residency | Open, Draft | Lane E |
| [#398](https://github.com/robertosantosx2/LEONES/pull/398) | Native SM86 pinned KVarN runtime evidence | Merged into KVarN integration branch | Lane A evidence; isolated test only |
| [#399](https://github.com/robertosantosx2/LEONES/pull/399) | Canonical tile lease lifetime/generation fencing | Merged into KVarN integration branch | Lane A lifecycle contract |
| [#411](https://github.com/robertosantosx2/LEONES/pull/411) | Integrated coordinator checkpoint | Merged into KVarN integration branch | Lane A checkpoint |

The KVarN work lives on LEONES branch research/strata-kvarn-k4v2-design-2026-12-14. The current-upstream source audit is [KV-KVARN-UPSTREAM-SOURCE-AUDIT-2026-12-16.md](https://github.com/robertosantosx2/LEONES/blob/research/strata-kvarn-k4v2-design-2026-12-14/docs/subprojects/Strata/KV-KVARN-UPSTREAM-SOURCE-AUDIT-2026-12-16.md) on that branch. A dedicated fork implementation branch has been created from upstream SHA 51c71e19b53e8628e2c54809a497d2d75525a7c5: research/kvarn-runtime-integration-20261216. PR #411's base is that branch, not LEONES main. Treat it as the integrated research checkpoint, not as production Strata integration or as a main-branch merge.

## 5. KVarN technical decision and blocking constraints

The design target is opt-in STRATA_KV_KVARN, initially K4/V2, D=256, group=128, restricted to the q4_lite synthetic geometry (40 trunk layers / 10 QSA layers) until the loaded production model metadata is independently matched. The q4_lite header explicitly says it is synthetic, not a published model geometry; default Flash-Next has 48 trunk / 12 QSA layers. The current LEONES reference hardcodes ten QSA layers, so no general-model compatibility is claimed. GDN/recurrent state is out of scope. Existing FP16, INT8, FP8, Q4_0 and K8V4 paths remain unchanged.

The first production correctness path is: encode canonical KVarN tiles, reconstruct selected K/V lanes to FP16, and reuse existing Strata attention. Fused packed attention is deferred until measurements justify it.

Critical granularity mismatch: KVarN owns 128-token tiles; QSA residency pages are 4 tokens. One tile therefore maps to 32 QSA pages. A QSA page is not an independently quantized KVarN record. Canonical packed tile lifetime, lane mapping, sink/tail, append/update, eviction/refill, snapshots, MTP/DFlash, graph capture and cancellation must all be proven.

The design currently records exact CPU golden parity, CUDA SM86 end-to-end byte parity for fixed D=256/G=128, and a native pinned runtime smoke PASS. The 2026-12-16 source audit confirms that upstream QSA page_size is 4, kv_stream_resolve only handles FP16/INT8/Q4_0/K8V4 byte runs, ConversationKv stores identity-layout K/V buffers, and speculative verification commits accepted prefixes after appending the full window. It explicitly does not record Strata runtime integration, model quality or performance improvement.

Reference: huawei-csl/KVarN commit 9ae9c427b5e44bd1fc78161cf2a0ef4794ddb428 (recorded in the design dated 2026-12-14). Re-pin and verify the source revision before implementation.

## 6. Cross-lane dependency graph

1. Lane F supplies reproducible evidence and common memory/quality metrics to every lane.
2. Lane B supplies safe expert-transfer lifecycle primitives; it must not be coupled to KV compression.
3. Lane C provides routing behavior and Oracle traces; Oracle is observability, not a predictor.
4. Lane D provides expert-weight cold storage and native/adapter source correctness; it is separate from KV residency.
5. Lane E defines residency/prefix policy boundaries; it must not duplicate KVarN representation or QSA's scheduler.
6. Lane A is the primary integration target and consumes the validated KV representation, lifecycle contracts and Lane F gates.

Parallel work is allowed where source ownership is disjoint. Integration is serialized at shared headers, allocators, scheduler state, QSA page tables and graph-capture paths.

## 7. Global engineering rules

- GitHub-first. Do not use the MSI for routine inspection, edits or builds that CI can perform.
- No edits on either Strata main branch. All runtime work occurs in named fork branches.
- Keep upstream PRs small, independent, and based on a recorded upstream SHA.
- Never mark a documentation review as a build, runtime, benchmark or hardware test.
- Preserve original model artifacts; record SHA-256 before/after any experiment.
- Every run records repository/commit, model/quantization, hardware, driver/toolkit, prompt/context, batch/sampling, command, exit status, logs and metrics.
- Separate host RSS, pinned memory, persistent compressed bytes, staging, scratch, page tables, allocated VRAM, resident VRAM, swap and PCIe traffic.
- Do not infer model quality from a successful kernel test or throughput from a single uncontrolled run.
- Existing behavior remains default; experimental formats/features are opt-in and reversible.
- Do not merge or close PRs automatically. Resolve review threads, CI and dependency order before integration.
- MSI RTX 3050 SM86 is used only for indispensable CUDA runtime validation after static/CPU/CI gates pass.

## 8. Global acceptance gates

A workstream may be marked COMPLETE only when its applicable gates are all satisfied:

1. **Source gate:** current upstream/fork source audit and exact commit recorded.
2. **Contract gate:** ownership, format, lifetime, cancellation, error and rollback semantics documented.
3. **Build gate:** supported CPU build and relevant CUDA build pass; no-CUDA compatibility preserved.
4. **Test gate:** deterministic unit/regression tests pass, including negative and boundary cases.
5. **Runtime gate:** real runtime test passes on relevant backend/hardware where required.
6. **Correctness gate:** numerical/output parity and model-quality impact measured against declared baseline.
7. **Resource gate:** end-to-end memory accounting includes all pools and overhead.
8. **Performance gate:** controlled repeated benchmarks; no claim from a single run.
9. **Integration gate:** dependency stack clean, default path unchanged, opt-in/rollback works.
10. **Upstream gate:** focused PR, CI green, review comments resolved, maintainer acceptance. Upstream acceptance is external and cannot be guaranteed by this plan.

A blocked or externally pending gate must remain visibly BLOCKED/PENDING; never label the overall plan complete while any required gate remains open.

## 9. Execution sequence

### Phase 0 — Control plane (completed)
- Master plan PR #418, evidence protocol PR #419, progress update PR #420 and source-link/status fix PR #421 merged into LEONES main; each passed the required LEONES checks.
- Six linked issue threads #412–#417 created and populated with current findings.
- Repository SHAs and existing PR graph recorded.
- Shared evidence/benchmark protocol is published and linked from the Strata subproject index.
- KVarN current-upstream source audit committed and expanded on the KVarN integration branch; dedicated fork implementation branch created from current upstream SHA.

### Phase 1 — Parallel source and contract refresh
- A: refresh KVarN/QSA integration audit against current Strata main.
- B: reconcile Adaptive DMA stack and exact dependency graph.
- C: review WYN/Oracle diffs, CI, comments and test coverage.
- D: refresh ColdStore source-adapter and managed trunk proposals.
- E: compare live KV tiering, CoRE/APP and KVarN contracts.
- F: publish common run/evidence manifest and inventory existing test artifacts.

### Phase 2 — Implementation and correctness
- A: implement KVarN in the fork behind an opt-in format, starting CPU reference/lifecycle then CUDA.
- B: finish safe DMA lifecycle, build gates and segmented GGUF reads.
- C: complete independent math/trace tests and focused upstream updates.
- D: complete source-offset safety and bounded streaming tests; keep managed trunk separate.
- E: produce deterministic policy tests/simulation and decide scope.
- F: automate evidence manifests and benchmark comparability.

### Phase 3 — Runtime, quality and performance
- Run CPU/CI first, then indispensable SM86 validation.
- KVarN: lifecycle, attention-output/logit quality, memory and throughput.
- DMA/ColdStore: unchanged original GGUF, bounded memory, async lifetime and transfer metrics.
- WYN/Oracle: routing correctness, trace validity and overhead.
- Tiering: policy quality, fairness, concurrency and backpressure.

### Phase 4 — Integration and upstream
- Integrate each fork stack on dedicated integration branches.
- Keep feature flags opt-in and preserve baseline paths.
- Split upstream PRs by independently reviewable concern.
- Resolve CI/review feedback and update LEONES evidence.

### Phase 5 — Final clean checkpoint
- Reconcile all six issues, all linked PRs and all branch heads.
- Verify no stale or duplicate active branches remain without an explicit archival reason.
- Publish final integrated state, exact SHAs, tests, limitations and outstanding external maintainer decisions.
- Mark complete only after every required gate is closed.

## 10. Immediate next actions

1. Resolve the KVarN model-level transaction and same-stream/cross-stream publication choice; keep production coding blocked until the accepted-prefix, prefill, CLOCK, snapshot and teardown contracts are testable.
2. Decide whether KVarN remains restricted to q4_lite synthetic geometry or parameterize the reference and tests for additional model geometries; match actual loaded model metadata before any compatibility claim.
3. Reconcile Adaptive DMA #9–#12 against upstream PR #9675, including the #9675 scope overlap with mapped-host MoE combine; no Actions runs are recorded for the fork stack.
4. Use the existing WYN and Oracle evidence to prepare upstream review updates; upstream metadata write access is unavailable from this connection, and no upstream review threads/CI check-runs were found in this audit.
5. Keep #7448/#7552/#7449 Draft until current-head CI and runtime gates are satisfied.
6. Compare #9035/#402 policy boundaries against KVarN and produce deterministic policy tests before any scheduler implementation. The evidence protocol is already merged and applies to all lanes.

## 11. Change log

- 2026-12-16: Created six execution issue threads (#412–#417), recorded current repository main SHAs and established this master plan (PR #418 merged).
- 2026-12-16: Completed KVarN current-upstream source audit; created fork branch research/kvarn-runtime-integration-20261216 from upstream SHA 51c71e19b53e8628e2c54809a497d2d75525a7c5.
- 2026-12-16: Corrected PR #9675 classification: it contains adaptive file pin/DMA and mapped-host MoE combine implementation, not just validation. Upstream metadata write attempts are blocked by repository permissions.
- 2026-12-16: Shared evidence/benchmark protocol PR #419 merged after all four LEONES checks passed.

- 2026-12-16: Master-plan progress update PR #420 merged after all four LEONES checks passed; fixed the KVarN source-audit link to its research branch.

- 2026-12-16: KVarN audit expanded with geometry and lifecycle blockers: q4_lite is synthetic; default Flash-Next is 12 QSA layers; current CLOCK is same-stream only; prefill uses kv_released/kv_ready; snapshots are per-layer; MTP ring is separate; session_release does not sync; ten-layer CUDA publication atomicity is unproven.


## 12. Current upstream reconciliation — 2026-12-20

The current upstream main is `498e83443241ed51e7054ce5c89dcd90406aa10f` (2026-12-20 18:25:35Z), 71 commits and 139 files ahead of the previous v0.2.35 comparison anchor. The owned upstream PRs are now 666–3,694 commits behind/diverged, depending on branch. Their historical evidence remains useful but does not establish current-main compatibility. See [STRATA-MAINLINE-RECONCILIATION-2026-12-20.md](STRATA-MAINLINE-RECONCILIATION-2026-12-20.md) for exact heads, comparisons, lane-specific decisions and execution sequence.

Operational decision: do not create new overlapping upstream PRs from stale branches. Port/reconcile each lane from the exact current-main SHA; keep #9539 canonical for Adaptive DMA and compare #9675 only for unique functionality; keep WYN and Oracle separate; refresh ColdStore and KVarN/QSA source audits. No current-main build or hardware validation is claimed by this status update.


## 13. Current KV mainline and KVarN candidate — 2026-12-21

Upstream `Niko1221/Strata/main` is now `7c98495a367b22cd968bb46f0a474058dbaf377b`. The current source includes the shared paged QSA KV pool/COW path (integrated through merged PR #9141), shared QSA indexer pooling, checkpoint COW/budgets, conversation persistence/spill, KV auto-residency planning and KV stream telemetry. These are separate ownership/policy layers; do not conflate page allocation, checkpoint payload sharing, SSD persistence, residency spill and attention format.

The upstream [KVarN implementation PR #10071](https://github.com/Niko1221/Strata/pull/10071) is a major new candidate. It implements 2–8-bit independent K/V widths, 128-token groups mapped over 32 four-token QSA pages, CUDA streaming, concurrent slots, GPU splits and snapshot support. Its author reports 16/16 mandatory CUDA tests and 7/7 topology checks, but the whole repository check failed and full-context/cold/mixed-width retrieval coverage is incomplete. Warm four-slot results show KVarN4 (4/4) meeting the declared target on both workloads; all four measured asymmetric pairs miss p95 inter-token latency at 768 output tokens. K/V 4/2 has no warm timing result in that table and its 64K quality result is materially worse than 4/4 (mean KLD 0.043513, top-token agreement 91.504% at tail 0; tail 1024 improves to 0.026530 / 93.346%).

**Lane-A decision:** do not duplicate the upstream KVarN runtime implementation. Keep the existing K4V2 CPU golden/CUDA parity/lifecycle contracts as research evidence, compare them against #10071, and pursue only a demonstrably missing delta. K4V2 remains an opt-in research candidate, not a quality-neutral default. Production integration remains blocked on current model geometry, accepted-prefix/publication/restore lifecycle, quality, latency, total-memory and current-main rebase gates.

The fork's current checkpoint PR #35 remains based on the older integration line. A new reference branch `integration/upstream-main-20261221-latest` points to `7c98495a`; local rebase/port and exact-head validation are still required. See [the 2026-12-21 KV mainline review](../../../research/experiments/strata-kv-mainline-review-20261221/README.md) for source paths, exact PR states, tables and limitations.

- 2026-12-21: Refreshed upstream KV source and PR audit; added the #10071 candidate and quality/performance limits; updated Lane A to avoid duplicate runtime implementation.
