# KVarN × Strata — per-layer conversation snapshot adapter

**Date:** 2026-12-16  
**Status:** ABI design proposal; no Strata snapshot ABI or runtime compatibility is claimed.  
**Scope:** ordinary main-session QSA KVarN only (`kv_mode == 1`).

## 1. Why the adapter is per-layer

Strata's `SavedConversation::kv` is a vector of per-layer `ConversationKv` entries. Each entry describes one QSA layer's format, geometry and buffers.

The LEONES host snapshot reference was initially expressed as a model-aggregate codec for the ten-layer q4_lite target. That representation must not be copied directly into one Strata `ConversationKv`: it would mix ten independent layer payloads into a per-layer object and risks multiplying the layer count twice.

The runtime adapter must transpose the aggregate reference layout into one independent snapshot record per QSA layer. The first supported target has two KV heads, D=256 and K4V2/G128. For this geometry:
- one aligned KVarN record is 32,768 bytes per KV head;
- one complete two-head tile is 65,536 bytes per QSA layer;
- ten QSA layers would therefore account for 655,360 bytes per model tile, but ten is specific to q4_lite and must be obtained from the selected geometry.

## 2. Snapshot schema proposal

Add an explicit versioned KVarN payload type rather than overloading the existing identity-layout K/V buffers. The exact C++ names are implementation choices; the wire semantics below are normative.

### Conversation-level metadata

- snapshot schema version;
- KVarN codec identifier and codec version;
- model/geometry fingerprint and supported QSA profile;
- committed token extent and accepted-prefix epoch;
- QSA layer count and an explicit layer index/order mapping;
- sink extent, tile group size (128), QSA page size (4), head count and head dimension;
- indexer state remains in its existing snapshot fields and is not included in KVarN payloads.

### Per-layer KVarN record

Each QSA layer record contains:
- layer identity and geometry;
- canonical immutable KVarN tile records in logical order, each with its codec metadata and aligned bytes;
- FP16 sink bytes for the first 128 tokens;
- FP16 incomplete tail/staging bytes after the last complete tile;
- committed cells/tokens represented by that layer;
- tile-generation metadata required to reject stale resident pages after restore;
- checked lengths and integrity metadata for the payload.

The per-layer payload must be independently bounds-checked before allocation. The snapshot decoder must reject unknown versions, codec IDs, geometry mismatches, duplicate/missing layer IDs, inconsistent committed extents, malformed tile counts, overflowed lengths, invalid metadata and truncated payloads.

## 3. Serialization rules

1. Save only the committed accepted prefix. Unaccepted draft/speculative positions are not part of the canonical tile set or tail.
2. Store complete canonical KVarN tiles byte-for-byte; never byte-slice a packed tile to implement prefix truncation.
3. Preserve the FP16 sink and the exact FP16 incomplete tail.
4. Store the committed extent and the count of complete post-sink tiles explicitly; do not infer them from total payload byte length.
5. Keep indexer keys/pooling in the existing snapshot path and validate their extent against the same committed prefix.
6. Compute all sizes with checked arithmetic before allocating or resizing destination buffers.
7. Include an integrity checksum per layer payload (or an outer checksum that covers every layer and all metadata); checksum verification must precede publication into a live session.
8. The snapshot representation is separate from live residency: no resident VRAM slot or page-table pointer is serialized.

## 4. Restore and prefix restore

Restore is transactional and has two phases.

### Phase A — validate and stage

- Validate the conversation schema, model fingerprint, layer mapping, codec version, all dimensions and every per-layer payload length.
- Verify checksums and all KVarN tile metadata.
- Stage all per-layer canonical records and FP16 sink/tail into private host-owned storage.
- Ensure all layers agree on the same committed token extent and accepted-prefix epoch.
- On any failure, discard staged state and leave the target conversation untouched.

### Phase B — publish and rebuild residency

- Attach the validated per-layer canonical backing to the target sequence.
- Invalidate every existing QSA resident-page mapping/generation for the restored sequence.
- Rebuild or lazily refill only selected four-token lanes from the canonical tile store.
- A page-table slot becomes visible only after its complete FP16 lane has been decoded and ordered before attention.
- Preserve the original committed extent only after all layers have attached successfully.

For prefix restore to a requested extent:
- preserve all complete KVarN tiles wholly inside the prefix;
- if the prefix ends inside a published 128-token tile, use the exact KVarN decoder to materialize the retained prefix of that tile into FP16 tail staging;
- never truncate the opaque packed record by byte offset;
- trim the FP16 tail to the requested accepted extent;
- reconcile indexer state and all QSA layers to the same prefix.

A failed restore must not partially replace the live sequence or expose mixed old/new per-layer state.

## 5. Save/reuse and conversation lifecycle

The current snapshot implementation can reuse unchanged prefixes in identity-layout buffers. KVarN prefix reuse must compare:
- model/geometry fingerprint;
- codec and schema versions;
- per-layer canonical tile generation and bytes;
- committed extent and accepted-prefix epoch;
- sink and tail content;
- indexer prefix state.

A byte-identical complete tile can be reused as an immutable record. A changed or shortened partial tile must be decoded/re-staged according to the prefix rules. Reuse must never retain a stale resident-page generation.

The adapter must cover save, validate, restore, prefix restore, conversation resume, swap/park/unpark, cancellation and release. The canonical host backing owner must outlive every encoder/refill/attention reader. Session release is not proof that CUDA work has drained.

## 6. Mapping to existing Strata structures

The current per-layer `ConversationKv` stores a format identifier, cells, heads, head dimension, page size and buffers for K, V, scales and pooled indexer rows. KVarN is not an identity-layout K/V payload, so the adapter must introduce an explicit discriminated payload or a dedicated per-layer KVarN extension.

Do not:
- serialize packed KVarN bytes into `k` or `v` while claiming the existing format;
- put all layers' packed records into one per-layer buffer;
- serialize device pointers, page-table entries, resident slots or CUDA events;
- infer the geometry from the Flash-Next default or hardcode ten QSA layers;
- silently downgrade an incompatible KVarN snapshot to another KV format.

Compatibility with existing v1/v2 snapshot wire formats must be preserved. Unknown KVarN snapshot versions fail closed without affecting legacy snapshot restore.

## 7. Required test matrix

### Codec and per-layer layout
- 1, 2, 10 and 12 QSA layers (geometry-derived counts, not fixed ten);
- two KV heads, D=256, K4V2/G128;
- layer ordering, missing/duplicate layer IDs and per-layer byte totals;
- golden per-layer record equality and aggregate-to-layer transpose round trip.

### Prefix and accepted extent
- extents 1, 127, 128, 129, 255, 256, 257 and multiple tiles;
- prefix ending inside a complete compressed tile;
- accepted-prefix snapshot after speculative rejection;
- sink-only, complete-tile and incomplete-tail states.

### Failure and atomicity
- bad outer/per-layer checksum;
- unknown schema/codec version;
- wrong model fingerprint or geometry;
- integer overflow, truncated buffers, oversized lengths;
- one corrupt/missing layer after earlier layers validate;
- allocation failure during staging;
- restore failure leaves the original conversation and its resident mappings unchanged.

### Residency after restore
- invalidate every old resident generation;
- refill one selected lane and multiple lanes across tiles;
- eviction then refill produces the same FP16 bytes;
- no page-table entry is visible before complete decode;
- concurrent attention readers and teardown cannot access freed pinned backing.

### Regression
- v1/v2 legacy snapshot fixtures remain byte-identical;
- existing FP16/INT8/Q4_0/K8V4 save/restore tests pass;
- MTP draft ring snapshots remain unchanged and outside this codec.

## 8. Relationship to the transaction contract

The snapshot adapter consumes the sequence-level committed extent and per-layer canonical records defined by the companion **KVarN × QSA accepted-prefix and publication transaction contract**.

It does not own live tile encoding, CLOCK eviction, QSA page-table policy or speculative acceptance. The transaction owner must guarantee that every serialized layer represents the same accepted prefix. Conversely, successful restore must rebuild the per-layer canonical state before the transaction owner publishes the restored committed extent to attention.

## 9. Acceptance gate

The snapshot bridge is not complete until:
- the versioned schema is implemented in Strata's actual conversation ABI;
- save/validate/restore/prefix/swap paths are covered;
- the aggregate LEONES reference is proven byte-equivalent to the per-layer adapter;
- all legacy snapshot fixtures remain unchanged;
- restore invalidates and safely refills live QSA residency;
- teardown and asynchronous CUDA ownership are validated on the exact tested commit.

**Decision:** keep this as a separate reviewable ABI workstream. It can be designed and tested independently of the QSA lane resolver, but it must consume the accepted-prefix transaction contract and cannot claim runtime compatibility by itself.
