# Strata upstream mainline reconciliation — 2026-12-20

**Audit timestamp:** 2026-12-20 (GitHub API snapshot; UTC timestamps below).
**Upstream:** [Niko1221/Strata](https://github.com/Niko1221/Strata), `main` at `498e83443241ed51e7054ce5c89dcd90406aa10f` (2026-12-20 18:25:35Z).
**Previous comparison anchor:** `1503ce9f3b2b175c7b1feb74c1f2dd5cf58656e2` (release v0.2.35).
**Purpose:** refresh LEONES' execution control after upstream advanced; this is a source/status audit, not a claim that any open PR is integrated or accepted.

## 1. Executive decision

Do not start new upstream implementation PRs from the existing branches. The current upstream PR heads are substantially behind and diverged from current `main`. Preserve the existing work and evidence, but first port/reconcile each contribution on a fresh branch based on the exact current upstream SHA above.

The upstream repository metadata reports `push=false` for the connected GitHub integration. LEONES can maintain its own control records and comments; direct changes to upstream PR metadata/branches cannot be assumed possible. No upstream PR has been rebased, edited, merged, or marked ready by this audit.

## 2. Upstream mainline movement

Between the v0.2.35 anchor (`1503ce9`) and current main (`498e834`), upstream advanced **71 commits touching 139 files**. The bulk of the visible change is the NemoChonk/NCX engine expansion (new and modified NCX expert, prefill, MTP, AVX, HIP, SYCL and Metal paths), plus release/build/documentation changes.

A path-name comparison of this range found only `engine/src/nemochonk/ncx/ncx_kvarena.hpp` and `terminal/tests/terminal/test_nemochonk_kv_rate.py` among broad KV/verification/DMA/ColdStore keyword matches. This does not establish semantic compatibility: all open contribution branches still require source-level review against current main. In particular, do not infer that the large NCX work replaces or implements KVarN, QSA, WYN, Oracle, Adaptive DMA or GGUF ColdStore.

## 3. Owned upstream PR status against current main

Comparison is against current upstream `main` SHA `498e83443241ed51e7054ce5c89dcd90406aa10f`, not the PR's historical base.

| PR | Head SHA | Commits ahead | Commits behind | Changed files in branch comparison | Decision |
|---|---|---:|---:|---:|---|
| [#9539 Adaptive DMA / zero-copy combine](https://github.com/Niko1221/Strata/pull/9539) | `8eb9ce5` | 2 | 666 | 8 | Canonical DMA candidate; re-port/reconcile against current main. Current diff includes checked DMA submissions and staging/direct/mixed failure tests; preserve these. |
| [#9675 PR9539 validation / adaptive file pinning](https://github.com/Niko1221/Strata/pull/9675) | `6a09ffc` | 55 | 1,374 | 16 | Overlaps #9539. Do not keep as a competing implementation. Extract unique diagnostics/file-pin work only after file-by-file comparison. |
| [#9680 WYN](https://github.com/Niko1221/Strata/pull/9680) | `6ab68f1` | 9 | 1,374 | 22 | Re-port math and tests independently; retain opt-in/default-off semantics. |
| [#9677 Qwen4Exp Oracle](https://github.com/Niko1221/Strata/pull/9677) | `c682100` | 12 | 1,374 | 4 | Re-port the verifier-only accepted-token trace and tests; add CPU writer serialization coverage before acceptance. |
| [#9415 GGUF source adapter design](https://github.com/Niko1221/Strata/pull/9415) | `e95c6bf` | 23 | 1,399 | 1 | Revalidate document contract against current ColdStore/loader interfaces. |
| [#7552 GGUF ColdStore implementation](https://github.com/Niko1221/Strata/pull/7552) | `917343c` | 22 | 3,694 | 9 | Draft; implementation branch is very stale. Re-audit before porting. |
| [#7448 native ColdStore offset boundary](https://github.com/Niko1221/Strata/pull/7448) | `c9c8399` | 1 | 1,399 | 4 | Draft; revalidate correctness boundary against current native/adapter paths. |
| [#8775 offset-boundary diagnostic](https://github.com/Niko1221/Strata/pull/8775) | `ebaf394` | 1 | 1,399 | 1 | Update diagnostic only after checking current implementation. |

All eight PRs are open and unmerged in the snapshot. PR #9539 and #9675/#9680/#9677 report non-mergeable/diverged state in the connector snapshot; GitHub's mergeability field is not a substitute for rebase and CI. The earlier workflow lookup for #9539/#9675/#9680/#9677 returned `action_required` rather than green checks. No CI pass is claimed.

Other related upstream design/research PRs (#9035 live KV tiering and #7449 managed trunk) remain separate tracks. Their status must be refreshed before any implementation decision.

## 4. Lane decisions and next deliverables

### #412 — KVarN production runtime
- Keep the existing CPU/CUDA golden parity, pinned-runtime smoke and LEONES lifecycle/geometry work as evidence, not production integration.
- Re-run the QSA and model-geometry source audit against `498e834`; current LEONES audit is based on 2026-12-16 source.
- Resolve model metadata geometry, 128-token KVarN tile to 4-token QSA page mapping, all-layer publication/rollback, accepted-prefix, prefill, snapshots, MTP/DFlash, cancellation, graph and teardown.
- Do not create an upstream runtime PR until there is a minimal, clean current-main delta and the gates pass.

### #413 — Adaptive DMA
- Treat upstream #9539 as the canonical proposal and #9675 as overlapping work, not an independent implementation.
- Preserve the current #9539 fail-closed submission checks and tests for staging, direct dst2 and mixed destinations.
- Compare fork PR #9–#12 dependency stack against both upstream PRs; keep #12 -> #11 dependency explicit.
- Re-port only unique missing functionality on a fresh current-main branch; prove source lifetime, event ordering, cancellation, unpin, bounded segments and CPU/no-CUDA compatibility.

### #414 — WYN and Oracle
- Keep WYN (#9680) and Oracle (#9677) independent; shared verifier file does not imply shared semantics.
- Re-port each separately from current main, then run combined regression after individual tests.
- WYN: normalization/finite/top-k/default-path invariants, then controlled quality/performance and CUDA Graph/sanitizer work.
- Oracle: verifier-only, accepted-token publication, deterministic schema/order, invalid-ID rejection, bounded overhead and CPU writer serialization.

### #415 — ColdStore
- Keep #7448 (native-offset correctness), #7552 (adapter-backed GGUF implementation), #9415 (design contract) and #8775 (diagnostic) as distinct roles.
- Refresh the native/adapter source boundary and current loader interfaces first.
- Validate original GGUF metadata/shards/ranges, segmented gate/up/down reads, lifetime/cancellation, bounded RAM/pinned/staging/ring/in-flight memory and original-artifact hash.
- Keep #7449 managed trunk separate.

### #416 — Live KV tiering / CoRE-APP
- Keep KVarN representation, QSA live residency, snapshot persistence and shared-prefix policy as separate owners.
- Re-audit #9035 and current QSA implementation; extend the deterministic simulator with fairness/starvation, in-flight cancellation and memory-pressure cases before any runtime proposal.
- No second page scheduler.

### #417 — Evidence and benchmark control
- Use the existing LEONES #419 protocol and NEPENTHES infrastructure.
- No new hardware run until source/CPU/CI gates are clear. Then schedule only the minimum MSI gates that need SM86.
- Keep build, unit, selfcheck, runtime, semantic, quality, benchmark, CI and maintainer acceptance distinct.

## 5. Execution order

1. **Current-main source audit:** pin `498e834`; inventory touched interfaces and PR-specific file deltas.
2. **Parallel port preparation:** separate worktrees/branches for DMA, WYN, Oracle and ColdStore; KVarN and KV tiering remain contract/audit work until geometry and ownership gates are resolved.
3. **Converge shared files:** especially verifier/router/session/CMake areas; do not merge parallel branches blindly.
4. **CI and focused tests:** CPU/no-CUDA first, backend compile checks next, GPU runtime only after hosted gates.
5. **Evidence update:** immutable commit SHA, model/artifact hash, environment, commands, logs, outcomes and explicit untested gates.
6. **Upstream review:** update existing PRs only if maintainers/permissions permit; otherwise create replacement PRs from fresh current-main branches and clearly supersede stale PRs without closing them until replacement coverage is confirmed.
7. **LEONES checkpoint:** update #412–#417, this report and the PR cross-reference; leave all unresolved physical/quality/performance gates open.

## 6. Claims explicitly not made

- No upstream PR is merged or accepted.
- No current-main rebase or current-main build has been performed by this audit.
- Historical MSI CUDA SM86 runs do not establish current-main runtime correctness.
- WYN functional smoke is not a quality/performance win.
- Oracle trace capture is not a predictor or router.
- KVarN isolated pinned parity is not production QSA integration.
- Native ColdStore offset safety is not GGUF ColdStore runtime support.
- No 24/7 or sustained-performance claim is made.

## 7. Change log

- 2026-12-20: refreshed upstream main to `498e83443241ed51e7054ce5c89dcd90406aa10f`; compared eight owned upstream PR heads against this exact SHA; recorded divergence and reset the next action to current-main reconciliation.
