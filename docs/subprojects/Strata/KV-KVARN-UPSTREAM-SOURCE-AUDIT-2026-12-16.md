# KVarN — current Strata upstream source audit (2026-12-16)

**Audit base:** Niko1221/Strata main, commit `51c71e19b53e8628e2c54809a497d2d75525a7c5`.  
**Purpose:** refresh the KVarN integration design against current upstream source before runtime implementation.  
**Status:** SOURCE-AUDITED; no runtime code changed and no integration/quality/performance claim.

## 1. Confirmed QSA geometry and residency granularity

Source: [qsa.hpp at audited commit](https://github.com/Niko1221/Strata/blob/51c71e19b53e8628e2c54809a497d2d75525a7c5/engine/include/strata/kernels/qsa.hpp).

- `QsaShapes::page_size` is measured in cells.
- `qsa_real_shapes()` sets `page_size = 4`, explicitly one indexer block.
- `qsa_real_shapes()` copies query/KV heads, head dimension, rotary dimensions and indexer geometry from `kCompiledGeometry`; only `page_size=4` is fixed in this function. Its nearby 24/2/256/64 comment describes the default Flash-Next geometry, not every selected geometry. The q4_lite synthetic variant has 16 query heads, 2 KV heads, D=256, and 10 QSA layers. Never use the default comment as a substitute for the selected geometry.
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

## 9. Additional current-main lifecycle and geometry blockers

The previous sections establish the format and page-size boundary. A deeper current-main inspection adds the following blockers; these are source observations, not runtime tests.

### 9.1 Target geometry must be explicit

- Current `qsa_real_shapes()` takes its geometry from `kCompiledGeometry`; its nearby comment describes the default Flash-Next shape and must not be mistaken for every configured model.
- The default Flash-Next geometry is 48 trunk layers / 12 QSA layers.
- `engine/include/strata/core/geometries/q4_lite.hpp` is explicitly a synthetic scaled target, with 40 trunk layers / 10 QSA layers, 2 KV heads and D=256. It is not a published model geometry.
- The LEONES KVarN reference defaults to ten QSA layers in its canonical allocator and session lifecycle model. It must either be parameterized from the actual compiled/model geometry or remain explicitly restricted to q4_lite.
- Do not claim compatibility with the user's full Qwen4-35B-A3B model from q4_lite source geometry alone. Before runtime enablement, compare the loaded model metadata with the compiled geometry and the KVarN golden fixture. A mismatch must fail closed.

### 9.2 Existing CLOCK residency is same-stream, not a cross-stream lease protocol

In the current QSA decode path, selection, `qsa_kv_resolve`, refill and attention are ordered on the supplied compute stream. The resolver's CLOCK map has no reader lease, reader count or per-slot generation check. This is safe only under the caller's existing ordering assumptions.

KVarN publication/encoding/refill cannot run on an independent stream and mutate/reuse a resident QSA slot while an earlier attention graph may still read it. The LEONES lease/generation coordinator is a host contract; it does not itself establish CUDA completion. The runtime must either:
- keep the initial decode publication/refill/attention operations on one ordered stream, or
- add explicit producer/consumer events and slot/tile leases that block eviction, replacement and page-table visibility until all readers complete.

A new page-table mapping must become visible only after its complete selected-lane decode is ready. A failed event record/query/synchronization must fail closed and retain the canonical/pinned backing.

### 9.3 Prefill has a distinct one-pool, two-stream handoff

Current `prefill.cpp` uses a single reusable KV staging pool with `kv_copy`, `kv_released` and `kv_ready`. The compute stream records release after the prior attention reader; the copy stream waits, stages the next layer's existing host K/V prefix, records ready; compute waits before consuming the pool.

This protocol stages the existing identity-layout QSA pages. It is not the KVarN encode/publish protocol. KVarN prefill must preserve:
- a committed FP16 tail across chunk boundaries;
- transactional acceptance when a chunk completes one or more 128-token tiles;
- ordering between tile encode, canonical publish, selected-page decode, and the next layer's use of the shared staging pool;
- failure rollback without exposing a partial tile or overwriting a tail still used by a later chunk.

The existing prefill staging pool is not a substitute for KVarN's canonical store or its per-layer decode scratch.

### 9.4 Snapshot scope is per QSA layer; the KVarN codec is aggregate

Current `SavedConversation::kv` stores a vector of per-layer `ConversationKv` entries. Each entry has its own format/geometry and five buffers: K, V, K scale, V scale and pooled indexer rows.

The LEONES KVarN snapshot codec's default geometry is aggregate across ten QSA layers (32,768 bytes/head × 2 KV heads × 10 layers = 655,360 bytes per model tile). The Strata snapshot adapter is per-layer (65,536 bytes per layer/tile). The LEONES adapter transposes aggregate tile/layer order into ten per-layer records. Do not copy one per-layer record into an aggregate codec tile or multiply layer counts twice.

Prefix restore inside a complete 128-token tile must use the exact decoder to materialize the requested prefix into FP16 tail staging. Snapshot restore must invalidate all resident page generations and refill selected pages before attention. This adapter/codec composition is host-contract validated only; actual Strata ABI integration remains unproven.

### 9.5 MTP draft KV is a separate ring and remains out of scope

Current `mtp.cpp` temporarily switches the global KV format settings for the draft state and initializes a separate ring-backed QSA state. The first KVarN milestone must target ordinary main-session QSA only. Do not convert the MTP draft ring, change its INT8 fallback, or let KVarN configuration leak through the global format toggles. MTP/DFlash compatibility is a later explicit workstream with accepted/rejected prefix tests.

### 9.6 Session teardown does not itself drain CUDA work

Current `session_release()` releases QSA host backing and elastic resources; it does not perform a device-wide synchronization itself. Callers must establish quiescence before release. KVarN must attach its pinned resources to an owner whose destructor cannot unpin/free canonical tiles until every encoder, refill and attention reader has completed. Error paths must retain resources if CUDA cannot prove quiescence.

### 9.7 Graph capture is a hard integration boundary

Current `CapturedGraph` captures the QSA body, instantiates a fixed graph and records a completion event after each replay. KVarN decode/refill must use preallocated buffers and stable device addresses, with no host allocation, vector growth, blocking copy, page-table CPU mutation or host synchronization inside capture. Any dynamic tile publication or maintenance work must happen outside the captured body and be fenced before replay consumes it.

### 9.8 Ten-layer publication is not proven atomic by the host model

The LEONES session lifecycle model prepares all ten layer records before swapping host maps, but no current Strata code proves a single atomic commit across ten independent QSA layer streams. A failure after publishing some layers could otherwise leave a mixed-generation model tile.

Before production implementation, define a model-level transaction:
1. Prepare and validate every layer's encoded record and metadata.
2. Keep the candidate generation invisible to all QSA page tables.
3. Enqueue all required device work and verify completion for every layer.
4. Publish one model/session generation only after every layer is ready, or provide a rollback protocol that cannot expose mixed generations.
5. On failure, drain all candidate operations before freeing buffers and retain the previous committed generation.

The first integration must not assume that host-side map swap semantics provide CUDA-wide atomicity.

## 10. Updated decision and implementation gate

The current-main source audit is complete, but production KVarN runtime coding remains blocked on four explicit design decisions:
1. geometry gating (q4_lite synthetic target versus actual model metadata; no hardcoded ten-layer assumption outside the gated target);
2. one-stream versus cross-stream lease/event ordering for CLOCK eviction and selected-lane refill;
3. transactional accepted-prefix/prefill tile publication with a model-level multi-layer commit;
4. versioned per-layer snapshot adapter/codec composition, prefix restore and session teardown quiescence.

The fork branch `research/kvarn-runtime-integration-20261216` exists at the audited upstream base, but contains no KVarN runtime code yet. This is intentional: the next code change must implement a proven contract, not turn a host simulator into a production claim.

## 11. Decision

The 128-token-to-32-page mapping is confirmed. The primary blocker is a transactional model-level publication and reader-quiescence protocol across incremental writes, speculative accepted-prefix commits, page eviction/refill, graph replay, snapshots and session teardown. Geometry must also be gated against the actual loaded model; q4_lite is synthetic and the reference currently assumes ten QSA layers. Production runtime code must not start until these contracts are explicit and testable.

**Evidence classification:** SOURCE-AUDITED. No runtime code changed. No build, model-quality, throughput or end-to-end memory result is claimed.

## 12. Hosted fork validation dispatch (2026-12-16)

The current-upstream source audit was updated after merging two LEONES CI control-plane workflows into main:
- `.github/workflows/strata-coldstore-port-check.yml` checks the current-main Strata fork ColdStore port (branch `research/coldstore-native-offset-safety-20261216`), building the CPU-check target set and running the two native ColdStore regressions.
- `.github/workflows/strata-adaptive-dma-check.yml` checks the fork Adaptive DMA implementation branch (PR #12 head `research/adaptive-gguf-mmap-impl-20261214`), rejecting CPU/SYCL/HIP configurations and compiling CUDA 13.0 SM86 plus `dma_batch_parity`.

This commit is the branch/path trigger for those workflows. Their results are separate evidence and must be recorded in their respective execution issues; this source audit remains SOURCE-AUDITED only.

The native ColdStore validation workflow is now merged into LEONES main (PR #427); this follow-up source-audit commit requests its post-merge run against the current fork branch.
