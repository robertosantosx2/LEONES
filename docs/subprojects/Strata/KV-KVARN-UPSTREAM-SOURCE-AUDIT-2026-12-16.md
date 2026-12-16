# KVarN — current Strata upstream source audit (2026-12-16)

**Audit base:** Niko1221/Strata main, commit `51c71e19b53e8628e2c54809a497d2d75525a7c5`.  
**Purpose:** refresh the KVarN integration design against current upstream source before runtime implementation.  
**Status:** SOURCE-AUDITED; no runtime code changed and no integration/quality/performance claim.

## 1. Confirmed QSA geometry and residency granularity

Source: [qsa.hpp at audited commit](https://github.com/Niko1221/Strata/blob/51c71e19b53e8628e2c54809a497d2d75525a7c5/engine/include/strata/kernels/qsa.hpp).

- `QsaShapes::page_size` is measured in cells.
- `qsa_real_shapes()` sets `page_size = 4`, explicitly one indexer block.
- The compiled QSA geometry comment records 24 query heads, 2 KV heads, head dimension 256, 64 rotated dimensions, indexer 4 x 128, indexer block 4, top-k 2048 for Flash-Next.
- The indexer pools one key per four cells.
- The QSA append/read API addresses logical cells through a page table; pages are not independent KVarN records.

Therefore a 128-token KVarN tile spans 32 QSA pages. The original design's granularity warning is confirmed by current source.

## 2. Existing streamed-KV architecture

Sources:
- [kv_stream.hpp](https://github.com/Niko1221/Strata/blob/51c71e19b53e8628e2c54809a497d2d75525a7c5/engine/include/strata/kernels/kv_stream.hpp)
- [CUDA kv_stream.cu](https://github.com/Niko1221/Strata/blob/51c71e19b53e8628e2c54809a497d2d75525a7c5/engine/src/kernels/cuda/kv_stream.cu)
- [layer.cpp](https://github.com/Niko1221/Strata/blob/51c71e19b53e8628e2c54809a497d2d75525a7c5/engine/src/core/layer.cpp)

Confirmed behavior:
1. For streamed QSA, authoritative K/V lives in pinned, device-mapped host memory in identity layout.
2. VRAM contains a bounded pool of four-cell pages.
3. A device page table maps logical blocks to resident slots or -1.
4. `kv_stream_resolve` marks selected pages, claims misses, selects victims through CLOCK and copies the missing pages into VRAM.
5. Existing QSA attention/gather readers remain unchanged and resolve through the page table.
6. Writers update authoritative host K/V and update the resident slot only when the page is resident.
7. The resolver is designed for CUDA graph capture: fixed device pointers, no dynamic host-side page management during the captured attention path.
8. The runtime entry point `qsa_kv_resolve` is gated by `st.kv_mode == 1`.

Current `KvFormat` supports FP16, INT8, Q4_0 and K8V4 hybrid. `KvHostPools` has pointers for those representations only. The CUDA resolver's `runs_of` and `kv_block_bytes` dispatch formats as fixed byte runs; KVarN is not a supported format and cannot be passed through the existing byte-copy path unchanged.

The CUDA resolver also has a minimum slot-count guard (`n_slots >= RT`) for its CLOCK sweep. Any KVarN-specific resolver must preserve equivalent race-free victim selection and overflow behavior.

## 3. Writer and attention boundary

The current QSA path appends per-token K/V to the current storage representation. KVarN cannot simply replace the byte layout under `kv_append`: it must preserve the exact upstream KVarN 128-token transform/normalization and quantization semantics, while QSA writes arrive incrementally.

Required design boundary:
- Keep an FP16 or equivalent lossless in-progress tile staging area until 128 tokens are committed.
- Encode a canonical KVarN tile only when its full logical group is valid.
- For speculative windows, do not publish rejected draft positions into a canonical tile. Commit/rollback must preserve the accepted prefix and the exact pre-window tail.
- On sparse selection, gather the requested 4-token lanes from the canonical 128-token tile, dequantize to the existing resident QSA page representation, and publish the page-table mapping only after the decode/write is complete and ordered.
- Do not let a page-table entry expose a partially decoded slot.
- Keep the existing attention readers unchanged in the first correctness implementation.

## 4. Snapshot and conversation compatibility

Sources:
- [conversation_cache.hpp](https://github.com/Niko1221/Strata/blob/51c71e19b53e8628e2c54809a497d2d75525a7c5/engine/include/strata/core/conversation_cache.hpp)
- [conversation_snapshot.hpp](https://github.com/Niko1221/Strata/blob/51c71e19b53e8628e2c54809a497d2d75525a7c5/engine/include/strata/core/conversation_snapshot.hpp)
- [conversation_snapshot.cpp](https://github.com/Niko1221/Strata/blob/51c71e19b53e8628e2c54809a497d2d75525a7c5/engine/src/core/conversation_snapshot.cpp)
- [conversation_state.cpp](https://github.com/Niko1221/Strata/blob/51c71e19b53e8628e2c54809a497d2d75525a7c5/engine/src/core/conversation_state.cpp)

Current `ConversationKv` stores a format identifier, geometry (cells, heads, head_dim, page_size), K/V buffers, scale buffers and pooled indexer rows. Save/validate/restore paths compute identity-layout payload sizes, preserve unchanged prefixes and refresh residency after restore.

KVarN needs an explicit versioned snapshot representation. Do not silently serialize compressed bytes as if they were existing identity-layout K/V. The snapshot contract must include:
- format/version and exact KVarN tile geometry;
- canonical packed tile bytes and all per-tile metadata;
- FP16 sink and incomplete tail/staging state;
- captured token count and accepted-prefix semantics;
- indexer state and QSA page mapping/residency reconstruction rules;
- validation limits before allocation and rejection of unknown/incompatible formats.

A restore must rebuild or lazily reconstruct resident QSA pages without publishing an invalid page-table mapping. Prefix restore must correctly handle a cut inside a 128-token tile.

## 5. Speculative/MTP lifecycle

Source: [verify.hpp](https://github.com/Niko1221/Strata/blob/51c71e19b53e8628e2c54809a497d2d75525a7c5/engine/include/strata/core/verify.hpp).

The verifier appends K/V for every token in a speculative window; commit makes only the accepted prefix permanent. Rejected K/V positions are overwritten by later processing before they are read in the current formats.

KVarN introduces a larger encoding ownership unit than the speculative window may accept. The implementation must therefore stage speculative writes separately from canonical tiles, or provide an equivalent transactional tile update. Tests must cover accept lengths 1..T, full rejection/retry, acceptance crossing a 128-token boundary, and a rejected suffix sharing a tile with accepted tokens.

## 6. CUDA graph constraints

The QSA path captures stable pointers and expects resolver/attention operations to replay without host-side allocation or synchronization. The KVarN selected-lane decode path must use preallocated scratch, stable device addresses, deterministic launch ordering and graph-safe error/overflow signaling. Tile allocation, host vector growth, blocking copies and CPU page-table edits must remain outside capture.

## 7. Integration proposal

First correctness milestone:
1. Add an opt-in KVarN state/format without changing defaults.
2. Add canonical host tile storage plus explicit tile metadata and FP16 sink/tail staging.
3. Add a mapping from each QSA page to (tile_id, lane_offset).
4. Add a dedicated selected-lane decode/residency path; do not reuse the existing whole-page memcpy resolver for canonical KVarN bytes.
5. Reuse existing QSA attention after FP16 page reconstruction.
6. Add versioned snapshot save/validate/restore and speculative commit semantics.
7. Gate the feature off unless all geometry, memory-budget and lifecycle prerequisites are satisfied.

Keep the representation (KVarN), residency policy (QSA/CLOCK), snapshot persistence and prefix policy as separate interfaces. CoRE/APP and live KV tiering may later consume the same lifecycle/telemetry contracts, but must not introduce a second page scheduler.

## 8. Blocking tests before implementation can be called integration-ready

- Pinned upstream KVarN golden vectors for D=256/G=128; exact layout/alignment.
- CPU reference and CUDA encode/decode parity.
- Token lengths 1, 127, 128, 129 and multiple tiles.
- QSA selections touching one lane, multiple lanes and tile boundaries.
- Page eviction/refill with stable canonical bytes and safe leases.
- Accepted/rejected speculative windows, including partial tile boundaries.
- Snapshot save/restore and prefix restore at positions inside a tile.
- Chunked prefill, conversation resume, multiple concurrent sessions.
- CUDA Graph capture/replay with preallocated scratch.
- Existing FP16/INT8/FP8/Q4_0/K8V4 modes unchanged.
- Model quality and end-to-end memory/performance measured separately.

## 9. Decision

The 128-token-to-32-page mapping is confirmed, but the main integration risk is more specific than a simple granularity conversion: KVarN's canonical encode/commit unit must remain transactional across Strata's per-token writes, speculative accepted-prefix commits, page eviction/refill and conversation prefix restore. This is the first blocker to resolve before coding the production path.

**Evidence classification:** SOURCE-AUDITED. No runtime code changed. No build, model-quality, throughput or end-to-end memory result is claimed.
