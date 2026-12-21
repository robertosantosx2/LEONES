# Strata KV mainline and KVarN upstream review

**Audit date:** 2026-12-21  
**Upstream:** [Niko1221/Strata](https://github.com/Niko1221/Strata), `main` at `7c98495a367b22cd968bb46f0a474058dbaf377b`.  
**Previous comparison anchor:** `69332f62ec804194c8c32070e49c8bf4610a96a8`.  
**KVarN candidate:** [upstream PR #10071](https://github.com/Niko1221/Strata/pull/10071), head `ebcd78cfaac0f63c8dec6ce45e21421fec6c0116`, based on old main `4f07a6b1821ddb9f367ed113d68341d7761b1ceb`.  
**Status:** SOURCE-AUDITED / REVIEWED. This document records external source and author-reported evidence. LEONES did not run the upstream KVarN benchmarks or CUDA tests.

## 1. Executive decision

Do not start a competing KVarN runtime implementation in the fork. Upstream PR #10071 is now a substantial CUDA implementation with independent K/V widths, streamed groups, multi-slot serving, GPU splits, snapshot support, parity tests and quality/performance evidence. It is still open, non-mergeable against its historical base, and has material gaps.

Our K4V2 work remains valuable as a design, geometry, codec/reference and lifecycle-contract record. It is not a production QSA runtime. The upstream implementation should become the comparison baseline for any future KVarN contribution. Only pursue a fork/upstream delta where a source-level gap is demonstrated and where the proposed change is not duplicating #10071.

The most important quality result is unfavorable to the current K4V2 target: the upstream PR's 64K quality table reports mean KLD 0.043513 and top-token agreement 91.504% for K/V 4/2 at tail 0. A 1024-token FP16 tail improves these to 0.026530 and 93.346%, but remains materially behind KVarN4 (4/4). The PR does not report warm four-slot timing for 4/2. Therefore K4V2 must not be presented as a default-quality choice or as a validated performance optimization.

## 2. Upstream mainline movement

The comparison from `69332f62` to `7c98495a` is six commits and touches the serving, conversation, memory and KV paths. The most relevant changes include:

- `642d27b6` — Strata 0.2.37 Qwen4-35B-A3B engine overhaul, including universal spill and flagship optimizations.
- `eeafb7ef` — release bump to Strata 0.2.37 / engine 0.1.89.
- `454723e3` — CUDA 12 guard for `__dp4a` in sm_60 builds.
- `c7e819cf` — cross-OS build fixes, dual-AMD HIP ordering, stale-config refresh and BF16 MTP quantization.
- `841d7292` — HIP R9700 QSA H16 LDS overflow and WDDM prefill stability fix.
- `7c98495a` — Qwen4 vision defaults to CPU on discrete NVIDIA cards below 23 GB and release-gate fixture corrections.

This is not just a release-number update. Rebase work must review the evolved shared-KV, conversation-cache, spill, QSA and multi-backend paths. The MSI RTX 3050 is NVIDIA SM86; the HIP R9700-specific fix is source context, not a local hardware validation target.

### 2.1 Shared paged KV pool: already in upstream main

The shared paged QSA KV implementation is present in upstream main. Its standalone development PRs #9037, #9038 and #9074 were closed without merge, while the implementation is present in the merged [PR #9141](https://github.com/Niko1221/Strata/pull/9141). The source identifies the pool as S10 / #9057.

Current source areas:

- `engine/include/strata/core/shared_kv_pool.hpp`
- `engine/include/strata/core/shared_kv_plan.hpp`
- `engine/src/core/shared_kv_pool.cpp`
- `engine/src/core/shared_kv_pool_test.cpp`
- `tools/test_shared_kv_pool_contract.py`

The architecture is:

1. One `SharedKvArena` per GPU stage owns physical QSA KV pages.
2. Each session/slot has its own `SharedKvBinding`, host page table and fixed-address device page table.
3. `SharedKvPageCore` maintains a free list and per-physical-page reference counts.
4. Prefix sharing increments references and updates the destination page table; Copy-on-Write allocates a private page before writes to shared pages.
5. The arena also optionally hosts a pooled FP32 QSA indexer plane.

The physical QSA page is four tokens. KVarN's logical transform group is 128 tokens, so the geometry is **32 QSA pages per KVarN group**. This is a useful alignment, not proof that KVarN is integrated with the shared pool.

The code includes aggregate `SharedKvStats` counters (used/peak pages, allocation/free, COW copies, prefix sharing and evictions). It does not expose a stable external per-page identity, allocation generation, owner/slot mapping or a complete pending-GPU-work state. The page tables and allocator remain Strata-owned. `SharedKvBinding` retains its arena through `shared_ptr`; that is an internal lifetime mechanism, not a public observer ABI.

The GPU path submits CoW copies and page-table uploads asynchronously. The source also contains explicit synchronization/fence and deferred-release contracts, including `co_read_fence` tests and static lifecycle checks in `tools/test_shared_kv_pool_contract.py`. Do not infer a defect from an individual helper's CPU refcount update without following its owner/caller fence path. Conversely, do not infer that aggregate statistics make a page safe to reclaim.

### 2.2 Newer residency, checkpoint and spill components

The 2026-12-21 mainline adds or expands:

- `engine/include/strata/core/shared_idx_pool_contract.hpp`: optional `STRATA_SHARED_IDX_POOL` stores completed FP32 QSA indexer rows in the shared arena, with a one-to-one mapping to KV pages. It requires the shared KV pool, native QSA indexer geometry, page size 4 / index block 4, and CUDA.
- `engine/include/strata/program/kv_auto_spill.hpp`: automatic VRAM-to-host KV residency planning with pinned, pageable and SSD fallback constraints, OS commit/WDDM limits and Linux AMDGPU TTM limits. `STRATA_KV_AUTO_RESIDENT=0` opts out. Explicit `--kv-resident` is handled separately; the automatic planner returns early when `shared_kv_pool_active` is true. Therefore shared-pool and automatic-spill composition is not established by this planner.
- `engine/include/strata/program/kv_stream_telemetry.hpp`: aggregate samples/totals for KV stream traffic and residency behavior.
- `engine/include/strata/program/checkpoint_budget.hpp`: count and byte budgets, LRU selection and victim planning for checkpoint chains.
- `engine/include/strata/core/ckpt_cow.hpp`: immutable shared checkpoint payloads. Its contract explicitly requires joining in-flight asynchronous D2H checkpoint copies before freezing the shared payload.
- Expanded `conversation_cache.hpp` and `conversation_spill.hpp`: parked conversation roots, prefix checkpoints, K/V snapshots, SSD persistence and bounded spill/restore paths.
- Updated `kv_grow_rules.hpp` and `mapped_pages.hpp`: elastic KV growth and interaction with expert-cache VMM/residency.

These are distinct mechanisms: shared physical KV pages, checkpoint payload sharing, conversation persistence, automatic KV spill and expert-cache elasticity. They should not be collapsed into one generic “KV cache” feature or assumed to share a single policy.

## 3. Upstream KVarN PR #10071

### 3.1 Scope and implementation geometry

PR #10071 adds a native CUDA extended-KV implementation with independently selected K and V widths from 2 through 8 bits (49 ordered pairs), a precision tail, streaming, concurrent slots, GPU splits, snapshot support and HTTP serving tests.

The source geometry matches the core dimensions of our K4V2 design:

- KVarN logical group: 128 tokens.
- Feature width: 128.
- QSA page: 4 tokens.
- 32 QSA pages per logical KVarN group.
- Qwen4 q4_lite geometry: 16 query heads, 2 KV heads, head dimension 256, index dimension 128 and index block 4.

The runtime capability check is deliberately narrow: registered Qwen4 q4_lite/QSA architecture, the exact geometry above and CUDA SM75 or newer on every owner. Streaming and batch/pipelined slots are permitted for KVarN; the non-KVarN extended formats require full GPU residency and single-slot, non-pipelined verification. Loop and tree-verification combinations have additional solo/no-pipeline restrictions. This is not a generic KV codec for arbitrary Strata models or backends.

K and V use independent record widths and layouts. The code defines a 128×128 transform group and keeps a 4-token QSA page mapping. The streaming cache stores per-page code slices and shared affine metadata for the logical group; the affine data is fetched once when the first page of that group faults in. A precision tail keeps recent/open-group values in FP16 and changes the attention read path, not the resident-window policy.

### 3.2 Correctness and topology evidence reported by the PR author

The PR description reports:

- Three CUDA binaries linked and advertised 17, 28 and 49 K/V pairs.
- The 49-pair build passed 16/16 mandatory CUDA tests with no skips, including resident-vs-streamed byte parity for each compiled pair, tree eviction, reseal and snapshot cases.
- Seven of seven native topology checks passed.
- Native slot checks exercised overlapping requests, cancellation and reuse across two waves.
- A KVarN4 HTTP profile passed 40 paired requests, including vision and structured requests, with four slots and two groups. Engine events confirmed slot release and reuse after cancellation during reading and generation.
- With lookup disabled, INT8 and KVarN4 each passed 40 paired HTTP requests and scored 6/6 on the reported task-quality set; both accepted 42 of 47 MTP proposals (89.36%).

These are author-reported upstream PR results, not LEONES-run measurements. They do not establish that the PR has a green whole-repository check or is accepted upstream.

### 3.3 Quality evidence: K4V2 is not interchangeable with KVarN4

The PR's 64K WikiText-2 quality tables use Qwen4-35B-A3B UD-IQ4_XS on two RTX 3090 24 GB GPUs, with one independent engine per GPU. These are third-party measurements recorded in the PR.

| Format | FP16 tail | Cache MiB | Mean KLD vs FP16 | Top-token agreement |
|---|---:|---:|---:|---:|
| KVarN4 (4/4) | 0 | 355.00 | 0.014677 | 94.989% |
| KVarN4 (4/4) | 1024 | 384.53 | 0.012171 | 95.402% |
| KVarN4 4/2 | 0 | 275.00 | 0.043513 | 91.504% |
| KVarN4 4/2 | 1024 | 305.78 | 0.026530 | 93.346% |
| KVarN2 (2/2) | 0 | 195.00 | 0.069861 | 89.335% |
| KVarN2 (2/2) | 1024 | 227.03 | 0.042868 | 91.574% |
| KVarN6/4 (6/4) | 0 | 435.00 | 0.013208 | 95.254% |
| KVarN6/4 (6/4) | 1024 | 463.28 | 0.011291 | 95.676% |

The 4/2 format saves cache bytes relative to 4/4, but its quality loss is substantial. A 1024-token FP16 tail improves it, yet it remains behind 4/4. The table is not a universal model-quality guarantee; it is a declared workload and model configuration. It is sufficient to reject any unqualified claim that K4V2 is a quality-neutral default.

### 3.4 Warm four-slot performance evidence

The PR reports five paired rounds per K/V pair and output length, with four concurrent slots and 8,192 fresh prompt tokens per slot. The target requires rates to remain within 10% and latencies within 110% of both INT8 and the best other control.

| K/V | 128 output aggregate tok/s | 768 output aggregate tok/s | 768-output misses |
|---|---:|---:|---:|
| 4/4 | 36.7186 | 153.5177 | 0 |
| 6/4 | 37.1089 | 150.3926 | 5 |
| 4/6 | 36.9791 | 150.3643 | 4 |
| 8/2 | 37.0386 | 150.5897 | 4 |
| 2/8 | 36.0687 | 143.7593 | 5 |

KVarN4 is the only listed pair reported to meet both targets on both warm workloads. All four asymmetric pairs exceeded the p95 inter-token latency limit on the 768-output workload. The warm timing table does **not** measure K/V 4/2. Do not extrapolate its quality table into a performance claim.

### 3.5 Important limits and non-passes

The PR remains open and non-mergeable. Its own description records:

- The whole repository check failed (6 passed, 5 failed, 3 not run); some failures reproduced on upstream.
- A separate MSVC CUDA compile check reproduced CCCL C1189 failures in unrelated vision/sampler files.
- HIP, SYCL and Metal were not built on that Windows host.
- Full-context performance is unverified on this build.
- The timing campaign covers warm workloads; cold timing for the listed pairs was not completed.
- No mixed-width 131,072-token retrieval check, split-serving transfer/fallback checks, or complete automatic-retry/helper combinations ran on the 49-pair binary.
- Exhaustive 1,092/2,184-case matrices and full 40-round statistical runs were deferred.
- Low-RAM/OOM cleanup for partially allocated state remains unresolved.
- Byte identity of the entire default path against the release has not been established.
- The PR's static review mentions failed layer-commit/replay and staging-buffer cleanup work, but those additions were not run in that review step.

The PR base is `4f07a6b`, not current upstream `7c98495a`. It must be reconciled with current main before any integration decision.

### 3.6 Format divergence from Huawei and upstream review response

The PR author replied to our three review comments on 2026-12-20:

- Strata stores two independent 128×128 tiles per plane for each 256-dimensional head.
- The pinned Huawei K4V2 reference uses rectangular K/V transform domains and pads a combined record.
- Therefore, the Huawei record and Strata record are not byte-compatible by design. A byte-equality test between them would fail and would not establish a codec defect.
- The appropriate cross-implementation comparison is reconstructed K/V values and attention outputs on identical input tensors. Our existing byte-exact Huawei comparator validates our own Huawei-compatible reference path only; it is not a parity test for upstream PR #10071.
- The author added tests for a failed layer commit followed by reset/replay, and for draining an abandoned prefetch before reusing its buffers. The author explicitly says these tests were statically reviewed but not run, and they do not prove session-wide atomicity or inject a CUDA event failure.
- For partial restores, the implementation retains original FP16 rows while available. Lossy reconstruction cannot recover those originals and resealing could compound error, so the current fallback rereads the prompt when originals have been recycled.

A community report on an earlier PR head (`52e5bbef`) observed a repeated-prompt restore miss on Windows: two chats repeated a 19,954-token prompt, but the branch reported `0 reused + 19954 read in 12.7 s`, with 10.5–15.1 s first-token latency across three runs. The PR author added a two-slot `--repeat-prompt` probe to report reused and freshly read tokens. This is an external report on an earlier head, not a result from LEONES or the current head.

A separate community contributor reported successful focused builds/tests on SM75 (two RTX 2080 Ti) and SM89 (RTX 4090 Laptop), and KLD 0.0063 for 6/5 on Qwen4-35B-A3B versus 0.0065 in their own port. They did not run the full `kv_parity.py` campaign. Treat this as independent cross-SM evidence on the earlier `52e5bbef` head, not as current-head validation.

### 3.7 Requested SM86 validation and buildability gap

The PR author asked for `kv_ext_cuda_parity`, `kv_ext_attn_parity` and `conversation_snapshot_test` on our RTX 3050 Laptop, with commit, CUDA version and build options, especially a forced-eviction run.

Source review confirms:

- `kv_ext_cuda_parity` and `kv_ext_attn_parity` are registered by `engine/cmake/strata_kv_ext.cmake` when CUDA is enabled. `STRATA_KVARN_ALL_PAIRS=ON` selects all 49 ordered pairs; the default and `STRATA_KVARN_K_GE_V` build smaller pair sets.
- `kv_ext_attn_parity::streamed_rows` has a synthetic forced-eviction/staging path (65-page cache cap, eight slots, overflow staging, release and replay). This is suitable for a focused GPU check without loading the 35B model.
- The source file `engine/src/core/conversation_snapshot_test.cpp` exists at the reviewed head, but no CMakeLists in the PR tree registers a `conversation_snapshot_test` target or CTest. The intended invocation must be clarified or the test wired into the build before reporting it as run.

The RTX 3050 can validate these focused synthetic CUDA paths, but cannot reproduce the PR's two-RTX-3090 full-context performance campaign. No MSI execution has been performed yet. The attempted request for a test invocation on upstream PR #10071 could not be posted through the connected GitHub integration (403); no comment is claimed.

## 4. Related KV and memory PRs — current snapshot

| PR | Topic | Snapshot state | Interpretation |
|---|---|---|---|
| [#8512](https://github.com/Niko1221/Strata/pull/8512) | Persistent conversation prefixes and NVMe restore | Open, non-mergeable, old base | Snapshot/persistence; not live KV allocator residency. |
| [#10168](https://github.com/Niko1221/Strata/pull/10168) | Incremental prefix reuse and pinned DMA for shared KV park/restore | Open, Draft, non-mergeable | Persistence/restore and transfer path; depends on owner/lifetime proof. |
| [#9035](https://github.com/Niko1221/Strata/pull/9035) | Documentation distinguishing live KV tiering from #8512 | Open, mergeable | Terminology and scope clarification, not runtime implementation. |
| [#8960](https://github.com/Niko1221/Strata/pull/8960) | Native NVFP4-G16 KV cache | Open, mergeable | Separate KV representation candidate; review codec, attention and quality before comparison. |
| [#7397](https://github.com/Niko1221/Strata/pull/7397) | Q36 FP8 decode attention reads each KV head once per query-head group | Open, mergeable | Attention memory-traffic optimization, not a new cache allocator. |
| [#10025](https://github.com/Niko1221/Strata/pull/10025) | In-slot short follow-up turns with single-GPU batch MTP | Open, Draft | Serving/slot continuation optimization; interacts with cache reuse but is not a KV representation. |
| [#3517](https://github.com/Niko1221/Strata/pull/3517) | System-prompt-root retention pin | Open, Draft, old base | Conversation cache retention policy. |
| [#10636](https://github.com/Niko1221/Strata/pull/10636) | Rotating pinned slots for Q4 CUDA expert swaps | Open, old base | Expert-transfer/DMA work, not KV page residency. |
| [#10680](https://github.com/Niko1221/Strata/pull/10680) | Borrow elastic hot-pool VRAM for GPU vision scratch | Open | Vision activation scratch and expert hot-pool borrowing, not KV cache. |

Keep these categories separate: representation/codec, attention reads, physical KV page allocation, residency/spill, prefix persistence, checkpoint retention, expert transfer and vision scratch are different optimization axes.

## 5. Observer and integration implications

The upstream shared pool now has internal reference counts, page tables, owner bindings, aggregate counters and lifecycle fences. This is more mature than the previous source snapshot, but it does not expose a stable observer interface suitable for an external coordinator.

A safe observer discussion should focus on a Strata-owned, owner-thread snapshot that reports only copied metadata. It must not export raw page-table pointers, physical buffer handles, mutable allocator objects or a reclamation command. At minimum, maintainers would need to define:

- process/arena identity and generation;
- per-binding/session identity and generation;
- page allocation/reuse generation if page IDs are ever exposed;
- active slot/prefix ownership and pin state;
- asynchronous copy, DMA and stream-fence pending state;
- snapshot completeness and owner-thread synchronization;
- restart semantics and invalidation behavior.

The current `SharedKvStats` aggregate is useful telemetry, but it cannot safely answer whether an individual page is live, pending or reclaimable. No external consumer should treat `refcount == 0` observed out of band as a permission to reuse storage.

Upstream issue [#10592](https://github.com/Niko1221/Strata/issues/10592) is the existing observer RFC. Do not open a duplicate. At this audit it remained open with a `needs-format` label because its title lacked an area prefix; the attempted metadata update through the connected GitHub integration returned 403, so no upstream issue edit is claimed.

## 6. LEONES KVarN state and decision

The existing [KVarN K4V2 design record](https://github.com/robertosantosx2/LEONES/blob/research/strata-kvarn-k4v2-design-2026-12-14/docs/subprojects/Strata/KV-KVARN-K4V2-DESIGN-2026-12-14.md) defines a 128-token tile and the QSA 4-token page relationship. Its status explicitly limits claims to reference/golden and native SM86 parity evidence; it does not claim production Strata QSA integration, model quality or performance.

The K4V2 estimated storage saving remains an estimate, not a measurement. It does not include the full runtime cost of precision tail, staging, metadata, attention reconstruction, slot multiplicity, snapshots or residency. The new upstream 4/2 quality evidence makes the quality gate more important, not less.

Decision for lane A (#412):

1. Keep the existing CPU golden, CUDA codec/parity and host lifecycle contracts as research evidence.
2. Do not create another KVarN runtime PR or duplicate #10071.
3. Treat KVarN4 (4/4) as the current upstream quality/performance reference candidate, not as accepted production behavior.
4. Treat K4V2 (4/2) as an aggressive memory-saving research variant requiring task-quality acceptance before any default or recommendation.
5. Compare the upstream implementation against our K4V2 storage/layout/lifecycle contracts, then identify only missing, independently useful deltas.
6. Rebase the fork checkpoint onto current upstream main before doing integration work. The current checkpoint PR #35 is still based on the older `69332f62` integration line; fork reference branch `integration/upstream-main-20261221-latest` points at `7c98495a`.

## 7. Next gates

| Gate | Action | Acceptance |
|---|---|---|
| A1 | Refresh exact upstream and fork PR metadata, diff and CI for #10071 and related KV PRs | Exact heads/bases, file map, no stale-state assumptions |
| A2 | Compare KVarN PR record layout, codec, tail, group/page mapping and snapshot format with LEONES K4V2 contracts | Explicit compatibility/gap matrix |
| A3 | Rebase fork checkpoint onto `7c98495a` and resolve shared-KV/conversation/spill conflicts | Clean diff, no accidental duplication, exact source base |
| A4 | Run current-head CPU/CI and targeted CUDA SM86 build/parity | Commit-pinned pass evidence; no runtime claim |
| A5 | Only if a distinct runtime delta remains, prepare a small opt-in PR with quality and latency gates | Maintainer-reviewable change; default unchanged |

No MSI action is required for this source/PR review. MSI becomes necessary only after the GitHub-side rebase and source review, for exact-head local CPU/CUDA validation or hardware experiments that CI cannot replace.

## 8. Primary references

- [Upstream main @ 7c98495a](https://github.com/Niko1221/Strata/commit/7c98495a367b22cd968bb46f0a474058dbaf377b)
- [Merged shared paged KV / serving integration #9141](https://github.com/Niko1221/Strata/pull/9141)
- [KVarN upstream implementation PR #10071](https://github.com/Niko1221/Strata/pull/10071)
- [NVFP4 KV cache PR #8960](https://github.com/Niko1221/Strata/pull/8960)
- [FP8 attention read optimization #7397](https://github.com/Niko1221/Strata/pull/7397)
- [Persistent prefix and NVMe restore #8512](https://github.com/Niko1221/Strata/pull/8512)
- [Incremental prefix and pinned DMA #10168](https://github.com/Niko1221/Strata/pull/10168)
- [Live KV tiering distinction #9035](https://github.com/Niko1221/Strata/pull/9035)
- [Read-only observer RFC #10592](https://github.com/Niko1221/Strata/issues/10592)
- [LEONES KVarN K4V2 design record](https://github.com/robertosantosx2/LEONES/blob/research/strata-kvarn-k4v2-design-2026-12-14/docs/subprojects/Strata/KV-KVARN-K4V2-DESIGN-2026-12-14.md)
- [Strata optimization master plan](../../../docs/subprojects/Strata/STRATA-OPTIMIZATION-MASTER-PLAN-2026-12-16.md)
- [Strata evidence and benchmark protocol](../../../docs/subprojects/Strata/STRATA-EVIDENCE-AND-BENCHMARK-PROTOCOL-2026-12-16.md)
