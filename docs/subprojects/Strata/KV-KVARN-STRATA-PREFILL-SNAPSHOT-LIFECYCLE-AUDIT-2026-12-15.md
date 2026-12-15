# KVarN / Strata prefill, snapshot, and lifecycle audit

Date: 2026-12-15  
Audited upstream source: `Niko1221/Strata@68d642db54d4e41054f74ff09d9d173dbcaa446d`  
Scope: ordinary main-session QSA mode 1, prompt prefill staging, snapshot/save/restore/swap, and session/prefill teardown. Source audit only.

## Executive result

The prefill path has a real, explicit two-stream protocol for staging the next QSA layer's existing host KV prefix. It is not the same protocol as the proposed KVarN encoder/publication path, but it establishes the integration pattern KVarN must preserve: release the shared staging pool after its last consumer, enqueue the next layer's host-to-device stage on a separate stream, record readiness, and make the compute stream wait before attention consumes that staging pool.

The prompt append is chunk-oriented and writes the current QSA page format to host, staging, and resident storage (or staging/resident followed by a DMA back to host when enabled). It cannot simply be redirected to a KVarN encoder: a prefill chunk may end in the middle of a 128-token KVarN tile, and a later chunk may complete it. KVarN must maintain accepted FP16 tail staging across chunk boundaries and publish only complete tiles.

Snapshot and swap paths are tightly coupled to the current five-part format and page-sized extent. KVarN needs explicit format-aware capture/restore/swap code. Session release itself does not synchronize outstanding GPU work; callers and owners must establish quiescence before freeing arenas or unpinning host storage.

## Findings

### 1. Prefill has a second stream and an event-fenced staging-pool handoff

In `engine/src/prefill/prefill.cpp`, the optional `STRATA_KV_PREFETCH=1` path creates:
- `m.kv_copy`: a nonblocking CUDA stream;
- `m.kv_released`: recorded on the compute stream after the prior layer's attention has finished using the one shared staging pool;
- `m.kv_ready`: recorded on the copy stream after the next layer's host prefix has been staged.

The ordering in `kv_prefetch_after()` is explicit:
1. record `kv_released` on `m.cs`;
2. make `m.kv_copy` wait for `kv_released`;
3. enqueue `kv_stage_from_host()` for the next QSA layer's prefix;
4. record `kv_ready` on `m.kv_copy`;
5. when that layer reaches its KV-stage point, make `m.cs` wait for `kv_ready` before using the shared staging pool.

This is a concrete producer/consumer event protocol. It protects reuse of the *single prefill staging pool*; it does not provide reader leases or generation protection for canonical host tiles, VRAM resident QSA slots, or a KVarN tile publisher. KVarN should reuse the established event pattern where appropriate, but must define separate events/generations for its canonical publication and resident lane refill.

The prefill path also drains `m.kv_copy` on normal completion, early-return guard, release, and relayout. These are useful lifetime precedents for KVarN-owned asynchronous resources.

### 2. Prompt append is multi-token and chunk-oriented

The QSA prompt path projects K/V for a chunk of `T` tokens, applies RMSNorm/RoPE and optional FWHT rotation, then appends the chunk through `kv_append()` or `kv_append_q4()`. For streamed mode 1 it first stages the prior prefix into a shared staging pool and then appends the new chunk to the host copy, staging pool, and resident pages. With the optional host-DMA route, append writes staging/resident storage and `kv_unstage_to_host()` copies completed page ranges back to the host pool.

The prompt attention then uses batched QSA selection and `qsa_prompt_attn_batch()` / gated variant. This is not the one-token `qsa_layer()` decode graph path audited in the previous document.

KVarN consequence:
- Prompt chunk boundaries are not guaranteed to align to 128-token tiles.
- A chunk may complete one or more tiles and leave a partial tail.
- K/V for the entire 128-token tile must be available in the canonical Hadamard basis before the KVarN normalization/quantization pass can publish it.
- Accepted tokens only may advance the committed tile extent.
- A tile must not be visible to selected-lane refill or snapshot until its canonical record and metadata are complete.
- The prefill shared staging pool is an expanded page-format working set; it cannot double as the authoritative KVarN tile store.

A viable initial KVarN prefill integration therefore needs a dedicated FP16 tile-tail/encode staging area plus an explicit chunk-to-tile commit schedule. It must not change QSA indexer append/selection semantics.

### 3. Prefill cleanup and relayout already drain its auxiliary streams

`Prefill::release()` synchronizes `cs`, `copy`, `kv_copy`, and `ple_copy` before destroying streams/events and releasing buffers. `Prefill::relayout()` synchronizes compute, expert-copy, and KV-copy streams before rebinding borrowed memory. The run path has a `KvDrain` guard so early returns do not leave a KV prefetch DMA in flight while borrowed expert slots are reused.

This is a useful pattern but only covers the Prefill object's own streams and staging allocations. A KVarN encoder/refill stream, if introduced, must be included in the same ownership/drain discipline and must additionally wait for attention readers before replacing or freeing resident data.

### 4. Snapshot format is explicitly tied to existing page-oriented K/V layouts

`conversation_kv_save()` constructs a format-specific layout and serializes five parts:
1. K data;
2. V data;
3. K scales;
4. V scales;
5. pooled QSA indexer rows.

The layout derives payload sizes from page-rounded `cells`, current K/V format, head count/dimension, and optional rotation/FP8 format bits. It has no KVarN tile table, per-tile generation, 128-token commit extent, FP16 sink, or incomplete FP16 tail.

Save may:
- copy mapped host pools directly to host image buffers;
- enqueue nonblocking device-to-device copies into a temporary VRAM stage and finish device-to-host copies on a background thread using two pinned buffers and CUDA events;
- use a VRAM parking slot when available.

The async park path synchronizes the staging copy before launching its background DMA worker. The worker records events after each D2H copy and waits before reusing its pinned bounce buffer. `conversation_park_join()`/related join logic is part of the lifetime boundary for those background copies.

The snapshot API itself does not define a KVarN-aware immutable tile-generation snapshot. The caller must ensure no append/publication is mutating the source pools while save reads them. KVarN should snapshot a committed canonical extent and its matching indexer state under a request/session quiescence boundary, not serialize a moving tile.

### 5. Restore and prefix restore invalidate or rebuild QSA residency

`conversation_kv_restore()` validates the format and payload lengths before transferring the five parts. For streamed mode 1, `refresh_residency()` calls `kv_stream_reset()`; subsequent resolution refills pages from the restored authoritative host copy. Mode 2 has a separate ring-restore route.

Prefix restore validates the full captured image, computes the prefix layout, copies the leading bytes of each part, then refreshes residency. The existing logic rounds K/V storage to QSA page size, not KVarN tile size, and cannot reconstruct a partial KVarN boundary tile as FP16 staging without a dedicated adapter.

The KVarN restore contract must:
- validate format tag, preset/geometry, committed extent, tile count, per-tile metadata and checksums before mutating live state;
- preserve FP16 sink and incomplete tail separately;
- restore complete immutable 128-token records;
- decode a partial prefix boundary tile back into FP16 tail staging;
- reset/invalidate all resident page generations before attention resumes;
- publish a candidate state transactionally, leaving the old state intact on failure.

### 6. Conversation swap directly manipulates mapped host storage and residency

The swap preparation path explicitly requires mode-1 main layers, mapped host CPU/device bases, and compatible format/layout. It derives CPU aliases from the device aliases and swaps the first four host-backed parts in place, while the pooled indexer rows are transferred separately. After exchange it refreshes residency.

This is not generic opaque-buffer swapping: it depends on the existing four host KV pools sharing one mapped allocation and on page-format sizes. KVarN needs a dedicated swap representation and must include tile descriptors/generations, sink/tail, and canonical byte extents. A swap must not exchange host bytes while a GPU reader or publisher still references the outgoing generation.

### 7. Session release is not a GPU drain

`session_release()` clears deferred GDN ownership and releases owned RoPE tables. It does not synchronize the caller's stream, wait on a graph completion event, or drain a KVarN encoder/refill stream. Session state and its mapped host allocation are carved/owned by higher-level session allocation code.

Therefore, the owner/caller must guarantee all graph launches, append work, lane refills, snapshot work, and attention readers are complete before freeing the session arena or unpinning KVarN canonical storage. Do not treat `session_release()` as proof of quiescence.

The one-token session paths do have explicit synchronization at particular API boundaries: `session_run_token()` synchronizes the supplied stream before returning; `session_loop()` has a final stream synchronization; ordinary `session_replay()` queues graph launches and returns without synchronizing. Those differing contracts make caller ownership important. A KVarN teardown hook cannot assume every session API is synchronous.

### 8. MTP remains a separate format and lifecycle

The MTP drafter owns a separate QSA state/ring and uses its own prompt/draft/restore logic. The main-session KVarN format should not silently propagate to the draft ring. Keep MTP outside the initial target until accepted/rejected draft semantics and its own snapshot/restore lifecycle are separately designed.

## Required integration protocol additions

The previous asynchronous ordering contract should be extended with a prefill branch:

**Decode branch**
`accepted_append -> encode_done -> canonical_publish -> selected_lane_refill -> page_table_visible -> attention_read -> attention_done -> release_reader`

**Prefill branch**
`chunk_projection -> FP16_tail_append -> accepted_extent_advance -> complete_tile_encode -> canonical_publish -> selected_lane_refill_or_invalidate -> prompt_attention_read -> release_reader`

For the existing staging pool, preserve the current event-fenced sequence:
`previous_layer_attention_done -> kv_released -> kv_copy_wait -> host_prefix_stage -> kv_ready -> compute_wait -> next_layer_prompt_attention`

These are separate ordering domains and must not be conflated.

## Implementation gates

1. Implement a shared KVarN append contract for decode and chunked prefill, with explicit accepted extent and FP16 tail.
2. Keep the existing prefill staging-pool event protocol intact; if KVarN adds streams, define and test every cross-stream dependency.
3. Add a tile-generation-aware canonical store and selected-lane refill path; do not reuse same-format `kv_stage_from_host()` for canonical KVarN records.
4. Add snapshot save/restore/prefix restore/swap adapters for the KVarN record format and transactional candidate commit.
5. Establish a quiescence barrier for snapshot, swap, reset, cancellation, and session teardown.
6. Ensure prefill relayout/release drains all KVarN streams before freeing or rebinding buffers.
7. Test chunk boundaries around 127/128/129 and multi-chunk sequences, plus failures during encode, refill, save, restore, and swap.
8. Validate graph capture separately for decode and prompt paths; no dynamic allocation or host synchronization in captured work.

## Audited source references

Pinned to `Niko1221/Strata@68d642db54d4e41054f74ff09d9d173dbcaa446d`:

- [`engine/src/prefill/prefill.cpp`](https://github.com/Niko1221/Strata/blob/68d642db54d4e41054f74ff09d9d173dbcaa446d/engine/src/prefill/prefill.cpp) — prefill KV staging, `kv_released`/`kv_ready` events, chunk append, batched QSA attention, drain and relayout.
- [`engine/src/core/conversation_snapshot.cpp`](https://github.com/Niko1221/Strata/blob/68d642db54d4e41054f74ff09d9d173dbcaa446d/engine/src/core/conversation_snapshot.cpp) — five-part format, async park, save, restore, prefix restore, swap, residency reset.
- [`engine/src/core/session.cpp`](https://github.com/Niko1221/Strata/blob/68d642db54d4e41054f74ff09d9d173dbcaa446d/engine/src/core/session.cpp) — session state allocation, graph replay contracts, token sync boundaries, session release.
- [`engine/src/core/mtp.cpp`](https://github.com/Niko1221/Strata/blob/68d642db54d4e41054f74ff09d9d173dbcaa446d/engine/src/core/mtp.cpp) — independent MTP state and mapped allocation model.

## Explicit non-claims

This audit does not establish:
- that KVarN can currently be used by Strata prefill or decode;
- that snapshot save is safe while a KVarN publisher is active;
- that session teardown drains any future KVarN work;
- that KVarN prefix restore can be implemented by the existing page-format code;
- numerical CUDA parity, model quality, or performance in Strata.

This is a source-level integration contract and implementation gate, not a runtime implementation.
