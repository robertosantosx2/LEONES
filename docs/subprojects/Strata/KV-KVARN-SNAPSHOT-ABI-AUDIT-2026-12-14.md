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
