# KVarN K4V2 — mode-1 runtime interface contract (2026-12-14)

**Status:** source-audit result and implementation boundary proposal. This is not a Strata runtime implementation, CUDA validation, or performance claim.

## Scope and pinned source

This contract targets only the ordinary main-session QSA streaming path (`kv_mode == 1`) for the Qwen4-35B-A3B q4_lite geometry: 10 full-attention/QSA layers, 2 KV heads, head dimension 256, QSA page size 4, KVarN tile size 128. The selected Strata source audited here is `Niko1221/Strata@68d642db54d4e41054f74ff09d9d173dbcaa446d`.

The q4_lite geometry must remain explicit. Strata's default compiled geometry describes a different 48-layer / 12-QSA-layer artifact; it must not silently drive Qwen4-35B-A3B sizing.

Out of scope for this first runtime:
- MTP draft ring (`kv_mode == 2`): retain its current format and ring restore.
- Q4Lite Strix Halo Radix paged arena: separate allocator/CoW path, not assumed active.
- Other KVarN presets, arbitrary dimensions, multi-GPU and Metal/HIP backends.

## Findings from the Strata source audit

### Ordinary QSA mode 1

- `kv_plan()` derives logical page count from `max_cells / page_size`, and chooses mode 1 when the resident window is smaller than the full context.
- `QsaState` owns the device pools, page table, CLOCK map, and (for streamed mode) a pinned, device-mapped host allocation. `KvHostPools` describes FP16, INT8, Q4_0 and K8V4 arrays in identity page layout.
- `kv_append_step(s)` writes the authoritative host copy and updates a VRAM page only when it is resident.
- `kv_stream_resolve()` claims missing logical pages, runs CLOCK eviction, updates the page table and copies whole same-format page byte-runs through `runs_of()`.
- `kv_gather_step()` then gathers selected cells through the page table and produces contiguous FP16 attention scratch.

This path cannot be reused unchanged for KVarN. Its canonical host unit is a 128-token tile (32 KiB per KV head), while QSA residency is a four-token page. The current `KvHostPools` and `runs_of()` encode equal page granularity and byte-compatible host/VRAM representations. KVarN instead needs a canonical tile store plus a selected-lane decode/refill path.

### Append and transform boundary

The K/V inputs reaching QSA append are already post-projection transforms: K is RMSNorm-weighted and RoPE-rotated; V is projected without RoPE. When `kv_rot` is enabled, Strata applies its 256-point FWHT to K and V before append and transforms Q into the same basis before attention, then inverse-transforms the attention output.

The KVarN encoder must consume exactly the K/V values at this append boundary. It must not repeat RMSNorm, RoPE or FWHT. The query/output basis path remains the existing Strata path. A separate CUDA FWHT parity gate is still required before enabling the runtime.

### Commit extent and tile publication

KVarN normalizes/quantizes a complete 128-token tile. Therefore:
- The first 128 sink tokens remain FP16.
- Post-sink tokens enter FP16 tail staging.
- Only accepted/committed complete 128-token groups may be encoded and published.
- A partial tail remains FP16 and is represented explicitly in snapshots.
- Rejected speculative tokens must never advance the committed extent or enter a published tile.
- Publishing a new canonical generation makes every resident lane from the prior generation stale until refilled from the new canonical record.

Chunked prefill may cross tile boundaries. The eventual implementation must preallocate scratch and be graph-capture compatible; it must not introduce host allocation or device-wide synchronization in the captured token path.

## Proposed host/runtime interfaces

These are logical interface contracts, not source-compatible declarations for Strata. Names may be adapted after the integration branch is available.

### 1. Canonical tile store and allocator

Separate canonical KVarN storage from `KvHostPools`. A layer store should expose:

- Immutable geometry/preset identity: format ID, K/V bit widths, group size, head dimension, KV-head count, tile-token count and aligned record bytes.
- FP16 sink storage for the first 128 tokens.
- Canonical aligned KVarN records indexed by tile and KV head.
- FP16 incomplete-tail staging and its committed token extent.
- Per-tile canonical generation and publication state.
- A capacity/byte-accounting query that distinguishes canonical bytes, sink, tail, allocator metadata and temporary encode scratch.

Allocation is per QSA layer and must use checked arithmetic. For the target geometry, the canonical record is 32,768 bytes per head/tile; two KV heads therefore require 64 KiB per tile per QSA layer. Ten QSA layers require 640 KiB per 128-token tile across the model.

Do not allocate the canonical records as if they were QSA four-token pages. The allocator must retain canonical bytes independently of VRAM residency and must support deterministic teardown/reset without losing committed host state.

### 2. Selected four-token lane decoder

A custom resolve/refill API should accept the QSA selected cell IDs (ascending and unique), current step metadata, canonical store descriptors, resident-page mapping and preallocated decode scratch.

For each selected logical cell:
1. Derive its QSA page (`cell / 4`).
2. If it is in the first 128 sink tokens, copy the corresponding FP16 lane.
3. Otherwise derive tile ID and lane offset within that 128-token tile.
4. Decode only the selected four-token lane for both KV heads from the current canonical generation.
5. Write the resulting K/V values in the existing FP16 resident-page layout expected by `kv_gather_step()`.

The existing CLOCK policy may remain responsible for choosing physical slots, but its refill operation must become format-aware. No byte-run copy from a KVarN canonical tile into an FP16 page is valid. The first implementation should preserve the existing page table and attention gather ABI, with custom refill into the same FP16 resident-page representation.

For D=256, two KV heads and FP16 K/V, one resident QSA page is 8,192 bytes per layer. This is 3.56x the Q4_0 resident page size (2,304 bytes); compressed canonical host savings do not imply compressed VRAM residency.

### 3. Append, publication and generation synchronization

The append boundary should stage transformed FP32/FP16 K/V values without changing canonical state until a full committed tile exists. A publication operation must be transactional:

- Encode into preallocated scratch.
- Validate the complete aligned record and metadata.
- Publish the record and increment its generation atomically with respect to readers.
- Mark all resident lanes for that tile stale (or make their generation mismatch visible).
- Permit reads only when resident generation equals canonical generation.
- Refill selected lanes before attention reads them.

A failed encode or publish must leave the previous canonical record and generation intact. A reader must never observe a mixture of two tile generations.

The commit interface must consume accepted-token extent, not speculative proposal extent. The existing MTP ring is deliberately not changed by this contract.

### 4. Snapshot, restore, prefix restore and swap

The current conversation snapshot K/V ABI is five page-oriented buffers (`k`, `v`, `k_scale`, `v_scale`, `pooled`) validated against the active state geometry/format. KVarN cannot be represented by copying the packed tile bytes into one of those buffers.

A KVarN snapshot extension must carry, at minimum:
- A versioned KVarN format identifier and immutable preset/geometry descriptor.
- Captured committed-token extent.
- FP16 sink payload.
- Number and bytes of complete canonical tiles, including per-tile metadata.
- FP16 incomplete-tail payload and its valid token count.
- Checksums/length validation sufficient to reject truncation or incompatible geometry before mutating live state.

Full restore, prefix restore, save-to-disk, conversation swap and rollback must use the same validated representation. Restore must be transactional: validate all metadata and extents first, then replace canonical state, invalidate resident generations, and refill selected lanes on demand. A prefix ending inside a tile must restore the complete prefix tiles plus only the accepted FP16 tail; it must not publish a partially filled KVarN tile.

The existing Strata restore lifecycle synchronizes before K/V save/restore and refreshes residency after copying. KVarN must preserve those ordering guarantees while adding its format-specific canonical payload and invalidation semantics.

## Parallel implementation workstreams

The following work can proceed independently after this contract is accepted. Keep each PR isolated by file ownership; do not let parallel branches append to the same CMake file.

1. **Canonical store and allocator (host-only first):** define geometry, checked sizing, sink/tail/tile ownership, generation descriptors and allocation failure semantics. Add standalone deterministic tests.
2. **Lane decode contract and CPU oracle:** define selected-lane addressing and output layout, then compare decoded lanes against full-tile reconstruction. CUDA kernel work follows only after this oracle is stable.
3. **Append/publication synchronization:** model accepted-token staging, transactional tile publication, generation invalidation and stale-read rejection. Reuse existing append/residency models where possible instead of duplicating them.
4. **Snapshot lifecycle adapter:** define versioned KVarN snapshot sections and transactional full/prefix restore, swap and rollback against the existing five-buffer ABI boundary.

The four streams should avoid simultaneous edits to `CMakeLists.txt`, shared reference headers and the Strata-facing design document. Integrate one PR at a time into the research branch and rerun GCC/Clang, CTest and upstream golden comparison after each merge.

## Acceptance gates before CUDA runtime

1. Host allocator sizing and lifecycle tests pass under GCC and Clang.
2. Selected-lane CPU decode matches the independent full-tile reconstruction for sink, first/last lane, tile boundary and partial-tail cases.
3. Publication tests prove rejected drafts do not publish, failed publication is atomic, and stale generations cannot be read.
4. Snapshot tests cover full restore, prefix restore around 127/128/129/255/256 tokens, truncation, incompatible format/geometry, rollback and conversation swap.
5. Strata FWHT CUDA ordering/rounding is checked against the golden fixture.
6. Only then implement CUDA encode/decode and graph-capture integration in a dedicated Strata-facing branch.

## Explicit non-claims

This audit does not establish a working Strata KVarN runtime, CUDA parity, graph-capture safety, hardware compatibility, model quality, throughput, or memory-performance gains. All new host-side contracts remain reference models until integrated and tested against the actual Strata runtime.
