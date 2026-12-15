# KVarN / Strata snapshot ABI audit — 2026-12-14

## Scope and decision

This workstream isolates the compatibility boundary between the LEONES host-only KVarN snapshot envelope and Strata's existing conversation snapshot lifecycle. It is an audit/design deliverable, not an implementation claim. The first KVarN runtime target remains ordinary main-session QSA `kv_mode == 1`; MTP and Radix storage remain independent.

## Existing Strata behavior established by the source audit

The audited Strata baseline is `Niko1221/Strata@68d642db54d4e41054f74ff09d9d173dbcaa446d`.

- Conversation snapshots serialize the page-oriented K, V, K-scale, V-scale and pooled buffers, together with layout/format flags.
- Restore copies the snapshot buffers into the currently allocated host pools, then refreshes residency according to the active QSA mode.
- Ordinary streaming mode resets the CLOCK residency map; ring mode restores the recent ring pages explicitly.
- Prefix restore has its own path and must be treated as a first-class lifecycle operation, not assumed equivalent to full restore.
- Conversation swapping follows the same save/restore and residency-refresh contract.
- QSA canonical host storage and VRAM resident pages have different lifetimes; reset of residency does not erase canonical host data.

## Why the current KVarN envelope is not ABI-compatible

The LEONES reference envelope is a versioned, contiguous canonical representation:
1. fixed little-endian header identifying K4V2/G128 and the selected Qwen4 geometry;
2. FP16 sink;
3. complete canonical KVarN tile records;
4. FP16 incomplete tail;
5. checksum.

Strata's existing snapshot path is page-oriented and copies its current arrays. Reusing that path unchanged would either serialize the wrong representation or omit KVarN-specific state. The reference format therefore must not be wired into the runtime by simply copying it into one existing K/V buffer.

## Required runtime snapshot descriptor

A runtime integration needs an explicit descriptor containing at least:

- magic, format ID and version;
- K/V bit widths and KVarN preset ID;
- model/attention geometry: D, KV heads, QSA layers, group tokens, sink tokens and QSA page size;
- committed token extent and published tile count;
- incomplete-tail token count and byte extent;
- canonical record stride and metadata layout version;
- sink and tail representation identifiers;
- checksum/integrity policy;
- compatibility flags for any optional sections.

The descriptor must be validated before any destination pool is modified. Unknown versions, geometry mismatch, missing sections, invalid extents, overflow, checksum failure and trailing payload must fail closed.

## Lifecycle matrix

| Operation | Required KVarN behavior |
|---|---|
| Save | Capture one committed generation; never serialize speculative draft tokens. |
| Full restore | Validate into temporary state, replace canonical state atomically, invalidate all resident lanes. |
| Prefix restore | Preserve only the requested committed extent; if it ends inside a packed tile, decode the selected prefix into FP16 tail staging using the exact KVarN decoder. |
| Conversation swap | Save outgoing state and restore incoming state as separate transactions; no shared generation counters. |
| Mode-1 residency refresh | Reset CLOCK/page mappings, then refill selected 4-token lanes from restored canonical tiles. |
| MTP ring restore | Keep the current independent ring format in the first KVarN runtime; do not reinterpret it as a KVarN tile stream. |
| Failure | Leave the destination conversation and its previous canonical generation untouched. |

## Publication and concurrency constraints

A restore must not publish the new committed extent until header, payload, checksum, geometry and every tile record have passed validation. If runtime restore can race with attention reads, it needs an explicit quiescence or generation barrier; clearing a host-side map alone is not sufficient. Selected-lane refill must bind each resident page to the canonical tile generation from which it was decoded.

Snapshotting during asynchronous tile encoding is unsafe unless the snapshot captures a committed immutable generation. The preferred first implementation is to snapshot only after accepted tokens have been committed and all affected tile publication has completed. A snapshot must never combine an old canonical tile with a new committed-token extent.

## Blocking questions before runtime work

1. Does Strata's snapshot object preserve opaque per-mode extension data, or must the format descriptor be added to the snapshot type?
2. Are snapshots persisted across process versions, or only used for in-process conversation swaps?
3. Which code owns snapshot version negotiation and compatibility rejection?
4. Does prefix restore call the same buffer copier as full restore, or does it reconstruct only the prefix-sized allocation?
5. What synchronization guarantees exist between snapshot creation, async append/encode and attention readers?
6. Is the active build definitely Qwen4-35B-A3B q4_lite (40 trunk layers, 10 QSA layers, 2 KV heads, D=256), rather than the unrelated 48-layer default geometry?

These must be answered from the selected Strata build/runtime before CUDA integration.

## Acceptance criteria

- Existing non-KVarN snapshots remain byte-for-byte compatible.
- KVarN snapshots are explicitly versioned and reject incompatible geometry before mutation.
- Full restore, prefix restore, swap and failure rollback have tests.
- All resident pages are invalid after canonical restore; a selected lane becomes readable only after refill.
- MTP and Radix formats are not silently converted.
- Snapshot operations are safe across incomplete tails and asynchronous publication.
- Documentation records whether persisted snapshots can be migrated or must be rejected.

## Evidence boundary

The LEONES codec and its CI establish a host-side serialization contract only. This audit does not claim that Strata's actual snapshot ABI has been changed or validated. No CUDA, pinned allocator, runtime restore, model-quality, throughput or hardware claim is made.


## 2026-12-15 follow-up — actual session-file ABI and KVarN adapter boundary

The audited Strata source at `Niko1221/Strata@68d642db54d4e41054f74ff09d9d173dbcaa446d` resolves an important design question: the existing snapshot/session representation already has a format-tagged, length-delimited K/V envelope. A new top-level `SavedConversation` extension is not automatically required for the fixed K4V2/G128 preset, provided KVarN state can be represented entirely by the existing per-layer metadata and five byte buffers.

### Existing ABI facts confirmed in source

- [`ConversationKv`](https://github.com/Niko1221/Strata/blob/68d642db54d4e41054f74ff09d9d173dbcaa446d/engine/include/strata/core/conversation_cache.hpp) already carries `format`, `cells`, `heads`, `head_dim`, `page_size`, `pooled_rows`, `idx_dim`, and five opaque `ConversationBuffer` parts: `k`, `v`, `k_scale`, `v_scale`, `pooled`.
- [`SavedConversation`](https://github.com/Niko1221/Strata/blob/68d642db54d4e41054f74ff09d9d173dbcaa446d/engine/include/strata/core/conversation_cache.hpp) holds the model geometry key, layer range, live/checkpoint state, and one `ConversationKv` per QSA layer (plus the optional draft layer).
- [`conversation_file.cpp`](https://github.com/Niko1221/Strata/blob/68d642db54d4e41054f74ff09d9d173dbcaa446d/engine/src/core/conversation_file.cpp) writes each K/V layer's seven integer metadata fields followed by five length-delimited buffers. The current outer session-file header is version 1; the parser bounds each part through `SessionReadLimits::max_kv_bytes` before allocating it.
- [`SessionReadLimits`](https://github.com/Niko1221/Strata/blob/68d642db54d4e41054f74ff09d9d173dbcaa446d/engine/include/strata/core/conversation_file.hpp) already exposes per-layer limits for all five parts.
- [`ConversationBuffer`](https://github.com/Niko1221/Strata/blob/68d642db54d4e41054f74ff09d9d173dbcaa446d/engine/include/strata/core/conversation_buffer.hpp) is segmented opaque host storage; it does not impose QSA page layout on the bytes it owns.

### Decision: reuse the existing envelope, version the KVarN format

For the initial fixed preset, prefer:
1. Allocate a unique stable `ConversationKv.format` value for K4V2/G128/version 1. Do not reuse the existing F16, INT8, Q4_0, K8V4, rotated-INT8 or FP8 format IDs.
2. Define exact semantics for all seven metadata fields and all five part buffers. Preserve the indexer `pooled` bytes unchanged. The K/V parts must carry the FP16 sink, complete packed KVarN records and FP16 incomplete tail in a deterministic, checked layout; metadata parts carry the canonical K/V per-tile metadata. The committed extent comes from the conversation token/checkpoint extent, and the format ID fixes the K4V2/G128 preset and its sink/group semantics.
3. Extend the QSA snapshot `layout`, validation, save/source, restore and swap paths to understand that format. The existing session-file v1 envelope can carry it without a top-level version bump **only if** no additional top-level fields are needed and the five-part layout is fully self-describing from the format ID plus existing metadata.
4. Keep `SessionConfig.kv` / its config fingerprint distinct for KVarN so a session saved under another KV representation is rejected before payload restore.
5. Old builds that do not know the KVarN format must fail closed at runtime format validation. They must never reinterpret the opaque KVarN parts as Q4_0 or FP16.

If a future preset needs variable sink/group dimensions, extra integrity fields, or metadata that cannot be derived from the fixed format ID and existing seven metadata fields, add an explicitly versioned per-format extension and revisit the outer session-file version. Do not overload unrelated geometry fields or silently change the meaning of v1.

### Critical exception: prefix restore is not a byte-prefix operation

The current `conversation_kv_restore_prefix` validates the full image, computes the prefix layout, and copies the leading byte ranges of the five parts. That is correct for the current identity/page layout but is not correct for KVarN when the requested prefix ends inside a 128-token compressed tile.

The KVarN branch must:
- retain complete canonical records before the prefix boundary;
- decode only the leading tokens of the boundary record with the exact KVarN inverse path into FP16 tail staging;
- preserve an already-FP16 incomplete tail by copying only its requested leading bytes;
- publish the new committed extent only after the candidate buffers and all byte counts validate;
- invalidate all old resident QSA lanes and require selected-lane refill from the new canonical generation.

The KVarN format therefore fits the current outer snapshot envelope, but it does **not** fit the current generic prefix-copy implementation unchanged.

### Runtime functions that require a KVarN format branch

The source audit identifies these concrete extension points:

- `conversation_snapshot.cpp::layout`: derive KVarN part sizes and stable format metadata using checked arithmetic; retain QSA page size for residency semantics while accounting for 128-token canonical records.
- `pools()` / host-pool ownership: route save/restore to the KVarN canonical buffers, not ordinary page-oriented K/V pools.
- `conversation_kv_validate`: validate the exact KVarN format ID, geometry, committed extent, five part lengths and optional indexer section before any destination write.
- `conversation_kv_save`, `conversation_kv_source`, `conversation_kv_copy`: serialize canonical KVarN bytes and unchanged indexer bytes.
- `conversation_kv_restore`: copy canonical host representation transactionally, then reset mode-1 CLOCK residency; do not copy canonical tiles directly into expanded FP16 resident pages.
- `conversation_kv_restore_prefix`: implement the decode-at-boundary behavior above; generic leading-byte copies are invalid for packed tiles.
- `conversation_snapshot_swap`: preserve the format tag and exchange the canonical buffers as a single layer transaction; ensure no partially published tile generation can be captured.
- `conversation_session_read_limits`: compute strict per-part maximum sizes from the active KVarN geometry before session-file allocation.

### Remaining runtime facts to verify before implementation

This source inspection resolves the serialization container but does not resolve:
- where Strata's actual KVarN sink and incomplete-tail allocations live;
- whether a session snapshot can be taken only after all accepted-token tile publications have completed;
- how restore obtains quiescence against in-flight QSA attention reads;
- how KVarN canonical storage is allocated alongside the current host pools and how it is reclaimed on reset/teardown;
- whether `--kv-resident` accounting includes the expanded resident page footprint and KVarN staging scratch.

**Evidence boundary:** this is a source-derived adapter design against the pinned Strata revision, not an ABI implementation or runtime validation. The first implementation remains ordinary main-session QSA `kv_mode == 1`; MTP and Radix remain out of scope.
