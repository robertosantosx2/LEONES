# KVarN runtime integration contract v1 — Strata QSA

**Date:** 2026-12-16  
**Status:** DESIGN DECISION PROPOSAL; not yet implemented or runtime-validated.  
**Upstream base:** Niko1221/Strata @ `51c71e19b53e8628e2c54809a497d2d75525a7c5`.  
**Source audit:** [KV-KVARN-UPSTREAM-SOURCE-AUDIT-2026-12-16.md](https://github.com/robertosantosx2/LEONES/blob/research/strata-kvarn-k4v2-design-2026-12-14/docs/subprojects/Strata/KV-KVARN-UPSTREAM-SOURCE-AUDIT-2026-12-16.md).

## 1. Initial scope and fail-closed gate

The first runtime milestone is deliberately narrow:

- K4V2 canonical KV representation, D=256/G=128.
- Ordinary main-session QSA only.
- Existing single-GPU `kv_mode == 1` streamed residency path.
- Same compute stream for QSA reserve/decode/publish/attention ordering.
- No MTP draft ring, layer split, expert parallelism, shared-KV pool, multi-GPU or independent cross-stream eviction.
- Existing FP16/INT8/FP8/Q4_0/K8V4 paths remain byte-for-byte unchanged.

The current LEONES reference uses ten QSA layers because the target `q4_lite` geometry is explicitly synthetic (40 trunk / 10 QSA layers). Do not advertise production Qwen4 compatibility from this geometry. The runtime gate must compare the loaded model metadata against the compiled geometry and the K4V2 golden fixture. A mismatch disables KVarN and uses the existing format.

The implementation must derive layer count from the selected geometry even while the first acceptance fixture remains restricted to ten QSA layers. No hardcoded ten-layer allocation may silently apply to default Flash-Next (48 trunk / 12 QSA layers).

## 2. Canonical and transient data model

For each QSA layer:

- Canonical store: append-only or double-buffered K4V2 records, each representing exactly 128 accepted tokens.
- QSA mapping: each canonical tile maps to 32 logical QSA pages (page_size=4).
- Sink: FP16 pages retained according to the existing sink semantics.
- Tail: FP16 staging for 0–127 not-yet-committed tokens.
- Speculative window: separate FP16 staging; never write rejected draft positions into the canonical tail.
- Indexer rows: retain the existing upstream QSA indexer representation and snapshot rules.

The canonical store is not an alias for the existing identity-layout host K/V pool. The initial implementation may reuse allocation primitives, but it must account and release the old identity payload rather than silently retaining both full representations.

## 3. Append, prefill and speculative accepted-prefix transaction

All token writes first enter an FP16 staging transaction. The canonical encoder sees only accepted tokens.

### Ordinary append / chunked prefill

1. Append the new chunk to the per-layer FP16 tail.
2. Keep any incomplete suffix in tail staging across chunk boundaries.
3. For each completed 128-token group, prepare a candidate canonical record for every QSA layer.
4. Validate record geometry, metadata, alignment and finite values before publication.
5. Keep candidate records invisible until the model-level commit.

### Speculative verification

The verifier may append K/V for the entire draft window and later commit only an accepted prefix. KVarN must:
- stage the draft window separately;
- append only the accepted prefix to the committed tail;
- discard rejected suffix bytes;
- handle accepted lengths 1..T, full rejection/retry and accepted prefixes crossing a 128-token boundary;
- never let accepted and rejected positions share a canonical record.

## 4. Model-level generation commit

The existing QSA layers are processed independently, but the canonical tile is a model-session unit. The host-side LEONES lifecycle model does not prove CUDA-wide atomicity.

Use a two-phase generation protocol:

**Prepare**
1. Assign candidate generation G+1.
2. Encode/validate the new tile for every QSA layer into candidate storage.
3. Publish candidate descriptors tagged G+1, but keep the session active generation at G.
4. Wait for every layer's encode/write completion on the session's ordered compute stream (or explicit events if the scheduler later uses more than one stream).

**Commit**
5. Invalidate resident QSA pages that refer to the replaced FP16 tail/tile for every layer.
6. Verify all candidate layer records and invalidations completed.
7. Update one session-level active-generation scalar from G to G+1.
8. Only descriptors whose generation is <= active generation may be resolved by attention.

If any prepare/invalidate operation fails, do not advance active generation. Drain candidate operations before reclaiming their buffers. The old generation remains authoritative. This single generation transition is the model-level visibility boundary; a sequence of per-layer host map swaps is not sufficient.

## 5. QSA page reservation, decode and publication

The current CLOCK resolver has no reader lease or per-slot generation check and relies on same-stream ordering. The initial KVarN path must not add independent cross-stream eviction.

For a selected logical QSA page:
- derive `tile_id = page_id / 32` and `lane = page_id % 32` for the canonical region;
- use existing CLOCK policy to reserve an eligible device slot;
- decode only the selected 4-token lane from the canonical K4V2 record into the existing resident QSA page representation;
- copy sink/tail pages from their FP16 staging representation;
- publish the page-table entry only after the complete slot contents are ready and ordered on the compute stream;
- run the unchanged QSA attention/gather readers after resolution.

Do not reuse the existing whole-page byte-copy path for canonical KVarN records. Do not expose a partially decoded slot. On failure, leave the page unmapped and retain canonical/pinned backing.

The first version uses one ordered compute stream for resolve, selected-lane decode, page-table publication and attention. A future multi-stream implementation requires explicit reader leases, per-slot generations and completion events; it is not part of v1.

## 6. CUDA Graph boundary

- All device pointers and scratch buffers used by captured QSA graphs must be preallocated and stable.
- Decode/refill must be graph-safe: no host allocation, vector growth, blocking copy, CPU page-table mutation or host synchronization inside capture.
- Canonical record writes and model-level generation commit occur between graph replays.
- The active-generation and page-table state consumed by the graph must be device-visible and ordered before replay.
- Add capture/replay tests with both a cache hit and a selected-lane miss/refill.

## 7. Snapshot and prefix restore

Strata `ConversationKv` is one record per QSA layer. The LEONES KVarN snapshot codec aggregates ten QSA layers. The adapter must transpose these scopes exactly.

Versioned per-layer snapshot record `KVARn_K4V2_V1` contains:
- exact geometry and format version;
- canonical record bytes and per-tile metadata;
- FP16 sink and incomplete tail;
- accepted token count and active generation;
- existing pooled indexer rows;
- validation limits and alignment.

Restore:
1. Validate all records and aggregate/per-layer sizes before allocation.
2. Rebuild canonical descriptors and active generation.
3. Restore a prefix that ends inside a 128-token tile by decoding the exact prefix into FP16 tail staging.
4. Invalidate all QSA resident mappings; refill selected pages lazily.
5. Do not expose restored mappings until decode and page publication complete.

Unknown versions, geometry mismatch, truncation, overflow or invalid metadata must fail closed.

## 8. Session teardown and resource lifetime

Current `session_release()` does not itself synchronize outstanding CUDA work.

KVarN owns pinned canonical records, staging and device descriptors until:
- all encoder writes are complete;
- all selected-lane refills are complete;
- all attention readers of the old generation have completed;
- all captured graph replays that can reference the buffers have completed.

Record a final per-session completion event. Release resources only after that event is complete. If CUDA cannot prove quiescence, retain the allocation in a deferred-release owner rather than unpin/free it.

## 9. Required acceptance tests

### Representation
- CPU golden parity against pinned Huawei KVarN source.
- CUDA encode/decode parity for D=256/G=128.
- Exact record alignment/bytes and metadata validation.
- Lengths 1, 127, 128, 129 and multiple tiles.

### Append and speculation
- Chunked prefill crossing tile boundaries.
- Accepted lengths 1..T, full rejection/retry, acceptance crossing a tile boundary.
- Rejected suffix sharing a staging window with accepted tokens.
- Failure injection at every layer before model-level generation commit.

### QSA residency
- One lane, multiple lanes and tile-boundary selection.
- CLOCK hit, miss, eviction and refill.
- Candidate generation invisible before commit.
- No page-table entry visible before full decode.
- Refill failure leaves pages unmapped and canonical data retained.

### Graph and lifecycle
- CUDA Graph capture/replay hit and miss.
- Session pause/resume and multiple independent sessions.
- Snapshot save/restore and prefix restore inside a tile.
- Teardown while encode/refill/attention work is outstanding.
- Existing KV formats unchanged.

### Quality and performance
- Compare against FP16 and existing Q4_0/K8V4 with identical model, prompt and sampling.
- Report canonical host bytes, sink/tail, pinned bytes, resident VRAM, staging/scratch, H2D/D2H and RSS separately.
- Measure prefill/decode, TTFT/TPOT, quality and memory independently.
- No performance claim from the isolated pinned smoke test.

## 10. Decision and next implementation step

This contract proposes a safe v1 boundary: geometry-gated q4_lite fixture, main-session QSA only, same-stream page residency, staged accepted-prefix writes, a model-level active-generation commit, per-layer snapshots and explicit teardown quiescence.

Before coding, validate the contract against the actual loaded model metadata and the upstream scheduler's error propagation. Then implement the host-side KVarN state/transaction and deterministic tests first; only after those pass add the selected-lane CUDA resolver and QSA graph integration.

**Evidence classification:** DESIGN PROPOSAL. No runtime code, Strata build, model-quality result or performance benchmark is claimed.
