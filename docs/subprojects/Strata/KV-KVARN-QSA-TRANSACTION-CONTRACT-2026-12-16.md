# KVarN × QSA — accepted-prefix and publication transaction contract

**Date:** 2026-12-16  
**Status:** implementation contract proposal; no Strata runtime code or CUDA behavior is claimed.  
**Scope:** ordinary main-session QSA streaming only (`kv_mode == 1`), opt-in K4V2/G128, first correctness path with FP16 resident pages.

## 1. Ownership boundaries

| Concern | Sole owner | KVarN integration responsibility |
|---|---|---|
| Canonical compressed representation | KVarN store | Own immutable 128-token K4V2 records and per-record metadata |
| Live 4-token page residency and CLOCK | QSA streaming | Request lane materialization; never create a second page table or eviction policy |
| Per-sequence accepted-token boundary | Conversation/session transaction | Publish a sequence-visible committed extent only after every required layer is ready |
| Attention | Existing QSA gather/attention | Consume the same FP16 resident-page contract as today |
| Snapshot persistence | Conversation snapshot | Serialize versioned per-layer KVarN state; do not treat packed bytes as identity K/V |
| Indexer keys | Existing QSA indexer | Remain unchanged and outside KVarN compression |

The first implementation must not add KVarN to the generic whole-page byte-copy dispatch. One canonical KVarN tile maps to 32 QSA pages; each selected QSA page is decoded from its corresponding lane into the existing FP16 resident slot.

## 2. State model

Each sequence owns a KVarN session descriptor. Each QSA layer owns its own storage state, because Strata's live QSA state and snapshot representation are per-layer.

Per layer, the state contains:
- the 128-token FP16 sink;
- an FP16 staging tail for tokens after the sink and after the last complete tile;
- zero or more immutable, aligned K4V2/G128 canonical records;
- a monotonically increasing generation per published tile;
- resident-page generation tags, owned by the QSA residency adapter;
- preallocated encode/decode scratch and fixed device addresses required by graph capture.

The initial supported geometry is deliberately narrow: D=256, G=128, K4/V2, two KV heads, and the actual loaded model geometry must be checked before enabling the feature. Ten QSA layers is a q4_lite-specific configuration, not a general Qwen4 geometry promise.

## 3. Accepted-prefix transaction

The only publishable state is the accepted token prefix. Draft/speculative positions are never written directly into canonical KVarN records.

A token-step or prefill-chunk transaction follows this order:

1. **Begin:** capture the prior committed extent and the exact FP16 tail state. Draft writes are isolated from the published canonical records.
2. **Append:** write candidate K/V into per-layer FP16 staging. The first 128 sink tokens remain FP16.
3. **Decide accepted prefix:** determine the accepted token count before sealing any tile that includes speculative positions.
4. **Prepare:** for every affected QSA layer, encode each newly complete 128-token group into a private, unpublished canonical record. Leave the incomplete suffix in FP16 staging.
5. **Validate:** check all encode results, output sizes, geometry, finite metadata, and destination capacity. A failure leaves the previously published extent and generations unchanged.
6. **Publish records:** make all prepared per-layer records immutable and visible to the session transaction. Do not expose a page-table mapping to a lane whose decode is incomplete.
7. **Commit extent:** advance the sequence-visible committed token extent only after every layer required for that accepted prefix has completed preparation and publication. The extent is the commit marker; a partially prepared ten-layer tile set is not a committed tile.
8. **Retire old staging:** only after commit may the previous staging snapshot be released. Rejected suffix bytes are discarded or overwritten and never alter canonical records.

For a full rejection, the committed extent, canonical bytes, tile generations and resident-page generations remain unchanged. For acceptance crossing a 128-token boundary, publish exactly the complete accepted tile(s) and retain the accepted remainder as FP16 tail.

## 4. Ordering and failure model

The first runtime implementation should preserve the existing QSA caller's ordered compute-stream execution. Do not introduce independent encode/refill streams until explicit producer/consumer event ownership is implemented and tested.

For a tile flush:
- encode into private scratch/output, not into the currently published record;
- keep the prior record readable until the replacement is complete;
- after publication, mark old resident lanes stale by generation;
- refill a selected lane completely before publishing its new page-table slot;
- if refill fails, leave the page nonresident and retain canonical host backing;
- never recycle a resident slot while an attention reader can still access it.

The existing same-stream CLOCK path has no cross-stream reader leases. The LEONES host lease model is not proof of CUDA completion. Any multi-stream implementation requires actual CUDA event/lease integration and must fail closed if completion cannot be established.

For graph capture, all device scratch and destinations must be allocated before capture. Captured work may not allocate, grow host vectors, synchronize the CPU, or perform a hidden host round trip. Error/overflow state must be device-visible and must not expose a partial page.

## 5. Prefill and boundary matrix

Chunked prefill must use the same transaction semantics as decode. A chunk may complete zero, one or multiple 128-token tiles. The prefill copy-stream handoff (`kv_released` / `kv_ready`) is a separate staging protocol and must not be mistaken for canonical KVarN publication.

Required deterministic cases:

| Accepted committed extent | Required result |
|---:|---|
| 1 | FP16 sink only; no KVarN record |
| 127 | FP16 sink only; no KVarN record |
| 128 | sink complete; no post-sink tile |
| 129 | one-token FP16 tail |
| 255 | 127-token FP16 tail |
| 256 | one complete post-sink KVarN tile |
| 257 | one complete tile plus one-token tail |
| multi-tile append | publish only complete accepted tiles |
| rejected suffix sharing a tile | canonical bytes equal accepted-prefix-only reference |
| full rejection and retry | no generation or extent advance before retry commit |

Also test prefill chunks that end at 127/128/129 and 255/256/257, cancellation during encode, encode failure, publication failure, refill failure, and teardown with outstanding CUDA work.

## 6. Resident-page mapping and coherence

For logical QSA page p:
- p < 32 is in the FP16 sink;
- otherwise r = p - 32, tile_id = r / 32, lane = r % 32;
- lane token offset = lane × 4.

Each resident page records the canonical tile generation used for its FP16 decode. A tile publication invalidates all resident pages from older generations. Reads must reject stale generations; selected-lane refill stamps the new generation only after the full lane is ready. Eviction removes residency only and never mutates canonical bytes.

## 7. Geometry and fail-closed admission

Before enabling:
- match the loaded model metadata to the compiled QSA geometry;
- require D=256, two KV heads and the supported KVarN profile;
- validate QSA page size 4 and KVarN group size 128;
- compute the actual QSA layer count rather than hardcoding ten;
- account separately for canonical packed bytes, FP16 sink, FP16 tail, expanded FP16 resident pages, encode/decode scratch, pinned backing, page tables and allocator overhead.

Unknown geometry, unsupported layer layouts, insufficient memory budget or unsupported execution mode must reject the opt-in before session mutation. Existing FP16/INT8/Q4_0/K8V4 paths and defaults remain unchanged.

## 8. Explicitly deferred

- MTP draft ring (`kv_mode == 2`) and its temporary global format toggles.
- Q4Lite Strix Halo Radix arena and its multi-macro-page CoW.
- Packed/fused attention and direct packed KVarN gather.
- HIP, SYCL and Metal.
- Multi-stream tile publication until real CUDA event/lease semantics exist.
- Model quality and performance claims.

## 9. Acceptance gates

The runtime is not integration-ready until all of the following pass on the exact tested commit:

1. CPU KVarN golden and CUDA encode/decode parity.
2. Accepted-prefix transaction tests for all boundaries above.
3. All-layer publication rollback tests (including one-layer encode failure after earlier layers prepared).
4. Page mapping, stale-generation rejection, selected-lane refill, eviction/refill parity and CLOCK overflow tests.
5. Chunked prefill, cancellation, resume and teardown tests.
6. CUDA Graph capture/replay with preallocated scratch and stable addresses.
7. Existing format/default-path regression suite.
8. Snapshot bridge tests from the companion per-layer snapshot contract.
9. Controlled model-quality and full memory/performance accounting; report these separately from correctness.

**Decision:** implement no production CUDA change until the transaction owner, all-layer commit marker and failure semantics above are reviewed against the current Strata call graph. This document is a contract proposal, not evidence that the protocol has been implemented.
