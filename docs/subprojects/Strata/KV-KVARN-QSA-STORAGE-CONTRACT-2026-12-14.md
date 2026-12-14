# Strata QSA ↔ KVarN K4V2 — storage contract audit

**Date:** 2026-12-14  
**Status:** source audit and proposed contract; no Strata runtime code changed.  
**Strata source revision audited:** `Niko1221/Strata@68d642db54d4e41054f74ff09d9d173dbcaa446d`.  
**KVarN reference:** `huawei-csl/KVarN@9ae9c427b5e44bd1fc78161cf2a0ef4794ddb428`.  
**Prerequisite:** the LEONES C++ K4V2 reference has exact upstream golden parity for D=256/G=128 (see [REFERENCE.md](../../../research/experiments/strata-kvarn-k4v2-20261214/reference/REFERENCE.md)).

## 1. Pin the intended Strata geometry

Do not confuse the Qwen4-35B-A3B target with Strata's default Qwen3.8-Flash-Next geometry.

The audited `q4_lite` geometry is documented in `engine/include/strata/core/geometries/q4_lite.hpp` and is the geometry used by the Qwen4-35B-A3B runbook:

- 40 trunk layers, with the in-file MTP block separated from the trunk.
- `full_attention_interval=4`: 10 QSA/full-attention layers.
- 2 KV heads, head dimension 256.
- QSA page size 4 cells; indexer block size 4 cells.
- QSA query-head count differs by model geometry; KV storage depends on the two KV heads and D=256.

The default `geometry.hpp` describes Qwen3.8-Flash-Next (48 trunk layers / 12 QSA layers). That default is not the Qwen4-35B-A3B target and must not be used for KVarN memory totals. The q4_lite geometry header calls itself a synthetic scaled target; the Qwen4-35B-A3B runbook is the operational evidence for the 10-layer cache geometry. Verify the exact selected geometry/build configuration before implementing.

## 2. Existing QSA storage and streaming invariants

Audited source files:

- `engine/include/strata/kernels/qsa.hpp`
- `engine/include/strata/kernels/kv_stream.hpp`
- `engine/include/strata/kernels/kv_q4.hpp`
- `engine/include/strata/kernels/kv_q8.hpp`
- `engine/src/kernels/cuda/kv_q4.cu`
- `engine/src/kernels/cuda/kv_stream.cu`

The relevant contracts are:

1. Logical QSA KV storage is paged, with the base layout `[page][kv_head][page_size][head_dim]`; a logical page resolves through `page_table` to a physical VRAM slot.
2. With streaming enabled, pinned/device-mapped host storage is authoritative. Append kernels always write the host copy and write the VRAM slot only when the page is resident.
3. `kv_stream_resolve` receives selected logical cell IDs, derives distinct page IDs using `cell / page_size`, marks hits, claims misses, evicts via CLOCK, updates the page table, then refills the selected slots.
4. Existing `runs_of()` copies whole page-sized byte runs for FP16, INT8, Q4_0 and K8V4. It assumes host and VRAM representations have the same page granularity and byte layout.
5. The Q4 gather path reads one selected cell through the page table and writes dequantized FP16 K/V into contiguous attention scratch. The attention consumer does not read the canonical host store directly.
6. QSA selection IDs are ascending and unique; the resolver uses this to avoid duplicate page lookups within one query.
7. QSA indexer state (raw tail, pooled keys, indexer selection) is separate from the K/V cache. KVarN should not quantize or rewrite indexer keys.

These invariants mean a KVarN tile cannot simply be registered as another ordinary `KvFormat`: its canonical host unit is 128 tokens, while QSA's residency/eviction unit is four tokens.

## 3. Required page-to-tile mapping

KVarN's first 128 tokens are the FP16 sink. The subsequent compressed tiles each cover 128 tokens. QSA pages cover four tokens, so:

- One KVarN tile = 128 / 4 = **32 QSA pages**.
- The sink = 128 / 4 = **32 FP16 QSA pages**.
- For logical page `p`:
  - if `p < 32`, it belongs to the FP16 sink;
  - otherwise `r = p - 32`, `tile_id = r / 32`, `tile_page = r % 32`;
  - the four-token lane begins at `lane_offset = tile_page * 4` within that tile.

A selected cell `id` first maps to QSA page `p = id / 4`, then to either sink page or `(tile_id, lane_offset)`. Keep this mapping explicit and unit-tested; do not reinterpret a four-token QSA page as an independently quantized KVarN record.

## 4. Canonical host format versus resident page format

**Canonical host representation (proposed):**

- Store complete immutable upstream KVarN records per KV head and tile.
- D=256/G=128 record = 32,768 bytes per head, including alignment.
- Two KV heads = 64 KiB per tile per QSA layer.
- Ten QSA layers = 640 KiB per 128-token tile across the model, or 5,120 bytes/token.
- At 256K tokens, this is 1.25 GiB of aligned compressed K/V, before sink, tail, page tables and allocator overhead.

**VRAM residency representation (proposed first correctness path):**

- Keep the existing QSA page table and four-token residency slots.
- On a selected-page miss, read the corresponding packed KVarN tile from the canonical host store and dequantize only the requested four-token lane for both KV heads into the existing FP16 page slot.
- The QSA gather/attention interface can then remain FP16 and page-based.
- Sink pages and incomplete final-tile pages are copied from their FP16 canonical staging storage instead of KVarN dequantization.

A fully dequantized resident page costs:
`4 tokens × 2 KV heads × 256 dims × 2 bytes × (K + V) = 8,192 bytes`
per page per QSA layer. By comparison, the current Q4_0 page uses:
`4 × 2 × 144 × 2 = 2,304 bytes`
per page per layer. Thus the simple FP16-resident KVarN path consumes 3.56× the VRAM per resident page compared with Q4_0. This is a material trade-off: KVarN reduces canonical host KV versus Q4_0 by about 11.1%, but it does not automatically reduce the resident VRAM footprint if selected lanes are expanded to FP16.

A later fused gather/attention path could consume packed KVarN directly and avoid the FP16 page expansion, but it is not part of the first correctness milestone.

## 5. Append, tile flush and speculative lifecycle

The current QSA append kernels accept one token or a prompt span and write each cell immediately to host and resident storage. KVarN cannot quantize each four-token page independently because the upstream normalization and quantization operate over the complete 128-token tile.

Required state machine:

1. First 128 sink tokens remain FP16.
2. After the sink, append K/V tokens into an FP16 128-token staging tile. If the page is resident, keep its four-token slot coherent with the staging values.
3. Only when all 128 tokens are committed, run the exact upstream-equivalent KVarN tile encoder and publish the immutable packed tile to canonical host storage.
4. If any of the tile's 32 pages are resident at flush, update those resident pages from the *decoded quantized tile* or invalidate/refill them under a safe versioned protocol. Leaving pre-quantized FP16 staging values resident would make host and VRAM disagree.
5. Keep an incomplete tail in FP16 staging. Do not expose uninitialized packed bytes or quantize a partial tile with different normalization semantics.
6. MTP/DFlash accepted/rejected draft tokens and conversation-cache resume must not commit or roll back half a KVarN tile inconsistently. Prefer a commit boundary that only publishes a tile after the runtime has accepted all its tokens, or implement an explicit snapshot/version for the staging tile and its host/resident pages.
7. Chunked prefill may cross tile boundaries; the flush must be asynchronous, ordered on the correct stream, and compatible with graph capture. Scratch buffers and destination addresses must be preallocated; no capture-time allocation, CPU synchronization, or hidden host round trip.

The tile publication step is a transactional boundary. It needs explicit ownership/version semantics before a CUDA kernel is written.

## 6. Why generic KV streaming cannot be reused unchanged

The existing `KvHostPools` has fields for FP16, INT8, Q4_0 and K8V4. `runs_of()` describes whole-page copies and `kv_block_bytes()` returns the bytes for one page in the same representation as its resident slot. A KVarN format needs two different sizes and layouts:

- canonical host storage: one 128-token tile, per head, packed plus metadata and alignment;
- resident slot: one 4-token page, expanded to FP16 (initial path), or later a packed-aware attention representation.

Therefore a new format needs a dedicated resolve/refill path that decodes selected lanes, not a new entry in the generic byte-run table alone. Memory accounting must separately report compressed canonical bytes, FP16 sink, FP16 tail staging, expanded resident pages, temporary tile-encode scratch, and page-table/map overhead.

## 7. Required QSA contract tests before runtime integration

- Page mapping boundaries: cells 0, 3, 4, 127, 128, 131, 132, 255, 256, and the final cell of a tile.
- Sink transition at exactly 128 committed tokens.
- Tile boundaries at 128, 256, and 384 tokens; partial tails of 1, 3, 4, 127 tokens.
- Sparse selected cells mapping to one lane, multiple lanes of one tile, and pages spanning adjacent tiles.
- Host canonical record -> selected lane dequant -> FP16 resident page equals direct C++ decode for every lane.
- Evict/refill parity and CLOCK page-table behavior when a tile has resident and nonresident lanes.
- Append while resident, flush while resident, and append/flush after eviction.
- MTP/DFlash accept/reject around a tile boundary; conversation resume/ring restore; chunked prefill crossing a boundary.
- Graph capture/replay with preallocated tile scratch and stable page slots.
- Exact host/VRAM coherence after tile publication and after rollback.

## 8. Blocking decisions

Do not start Strata runtime code until these are resolved:

1. Where the per-sequence FP16 sink and current incomplete KVarN tile live in the session allocator.
2. Whether speculative tokens are committed before KVarN tile encoding or require a reversible tile snapshot.
3. How a tile flush updates/invalidate resident pages without a race with in-flight QSA reads.
4. Whether FP16-expanded resident pages fit the intended `--kv-resident` budget and whether a packed-aware gather is needed for acceptable VRAM density.
5. How the model's actual compiled geometry is selected and checked for the Qwen4-35B-A3B run (do not inherit Flash-Next defaults).

The CPU reference and upstream byte parity are now established. The next development unit is a host-side page/tile mapping and state-machine reference plus tests—not CUDA kernels yet.


## 9. LEONES host-side mapping reference

A small C++17 contract reference now exists at:

- `research/experiments/strata-kvarn-k4v2-20261214/reference/kvarn_qsa_mapping.hpp`
- `research/experiments/strata-kvarn-k4v2-20261214/reference/kvarn_qsa_mapping_test.cpp`

It implements and tests the deterministic page mapping and a minimal committed-token publication state machine. Assertions cover all 32 sink pages, all 32 pages of each of the first two compressed tiles, cell/page boundary offsets, the 8,192-byte expanded FP16 resident page, 2,304-byte Q4_0 resident page, 65,536-byte canonical tile per QSA layer, and 5,120 canonical bytes/token across ten QSA layers. The lifecycle test verifies that 127 committed tokens do not publish, the 128th publishes one tile, rejected draft tokens do not advance the committed state, and the next tile is published only when complete.

The CMake target is part of the GCC/Clang CI matrix. The expanded all-pages test and independent upstream-golden job both completed successfully in [run #38](https://github.com/robertosantosx2/LEONES/actions/runs/49242167629): GCC, Clang, fixture generation, C++ comparison and artifact upload all passed. Earlier complete golden parity also passed in [run #36](https://github.com/robertosantosx2/LEONES/actions/runs/49241876581). This host-side reference is a contract test, not Strata runtime code and not a CUDA implementation.


## 10. Attention-basis transform ordering in the existing QSA layer

The `qsa_layer` source shows a useful existing path that KVarN can likely reuse, subject to a parity test:

1. K is RMSNorm-weighted and RoPE-rotated by `normalize_rotate`; V is projected separately and is not RoPE-rotated.
2. When `st.kv_rot` is enabled, `fwht256_inplace_cuda` rotates both K and V before append.
3. On decode, the query is FWHT-rotated before attention when `st.kv_rot` is enabled.
4. The attention output is FWHT-rotated back after attention, because the transform is self-inverse.
5. The indexer path remains separate and uses its own raw tail / pooled keys.

KVarN's K/V store must operate on the post-RMSNorm/RoPE K and projected V after the same 256-point Hadamard basis transform. The query must use that same basis, and the attention output must be inverse-transformed. This is the same high-level basis contract as the existing rotated Q4_0 path; it is not permission to reuse Q4_0 quantization.

The runtime implementation should add a KVarN state that enables the Q/K/V/output basis transforms while routing append to the 128-token KVarN tile encoder and resolve/refill to the custom page dequantizer. The existing FP16 attention consumer can remain unchanged if resident pages are materialized as FP16. Verify that Strata's `fwht256_cuda` ordering and rounding match the normalized Sylvester Hadamard matrix in the golden fixture before relying on it; the CPU golden comparator currently validates the independent C++ reference, not the CUDA FWHT kernel.


## 11. Next host-side contract: resident-page generations

The current mapping/lifecycle reference proves address mapping and accepted-token tile boundaries only. It does not model resident-page contents or coherence. The next reference increment must add a published canonical tile generation and a generation tag for each resident four-token page. On tile publication, resident pages from the previous generation become stale and cannot be read until re-decoded from the newly published canonical record or evicted. Refill must decode only the selected lane; eviction must preserve canonical bytes; rejected speculative tokens must leave both canonical and resident generations unchanged. Encoding/publication failure must preserve the previous published generation. Tests must cover resident/nonresident mixtures, publish-while-resident, stale-read rejection, refill, eviction/refill parity, append during residency, and speculative rejection at tile boundaries. This is a host-side contract simulator in LEONES, not runtime code.


## 11. Resident-page generation model — implementation in LEONES

A host-only simulator has been added alongside the mapping reference:

- `reference/kvarn_qsa_residency.hpp`
- `reference/kvarn_qsa_residency_test.cpp`

The simulator assigns each published canonical tile a monotonically increasing generation. Each resident four-token lane records the generation from which it was decoded. A tile publication advances the canonical generation, so all previously resident lanes become stale and are rejected by reads until individually refilled. Eviction removes residency only; the canonical packed record remains authoritative. Failed encoding/publication leaves the prior canonical bytes and generation unchanged. Different tiles maintain independent generations.

The test exercises initial publication, multiple resident lanes, failed publication, successful generation advance, stale-read rejection, selected-lane refill while other lanes remain stale, eviction/refill, invalid page indices, empty records, and independent tile generations. This is a deterministic state-contract model; it does not perform actual KVarN lane decoding, CUDA synchronization, allocator integration, or concurrent-read protection. Its CTest target passed on both GCC and Clang in [run #41](https://github.com/robertosantosx2/LEONES/actions/runs/49242814883); the independent upstream-golden rerun is still in progress.


## Accepted-token append and publication transaction model

The host-only append model now separates **pending speculative tokens** from the
accepted, committed staging tail:

- `append_draft()` records tokens that are not yet committed.
- `reject_pending()` discards only the speculative suffix; committed staging,
  published tile count, and canonical generations are unchanged.
- `accept_pending()` moves accepted tokens into the 128-token staging group.
  It emits a publishable tile only when the group is complete, preserving token
  order and assigning monotonically increasing tile IDs.
- An accepted partial tail does not rewrite an already published canonical tile
  or its resident pages. A later accepted boundary token completes the tile;
  a rejected boundary token does not.
- The integration test combines this append state machine with the residency
  generation model: a successful canonical re-publication makes old resident
  lanes unreadable until selected-lane refill. Failed publication behavior
  remains covered by the residency test.

The new `kvarn_qsa_append_test` CTest covers a rejected and accepted draft at
the tile boundary, rejection after a partial accepted tail, second-tile
publication, and resident-page invalidation/refill after publication.

This is still a deterministic CPU contract model. It does **not** implement
Strata's allocator, MTP/DFlash integration, asynchronous CUDA encoding,
concurrent readers, rollback snapshots, or graph-capture-safe staging. Those
remain runtime design and validation requirements.


## 12. Strata allocator, draft-ring and conversation-restore source audit

A second source pass was completed against
`Niko1221/Strata@68d642db54d4e41054f74ff09d9d173dbcaa446d`.
This section distinguishes three storage paths that must not be conflated.

### 12.1 Conventional QSA streaming (`kv_mode == 1`)

Relevant implementation:

- [`engine/src/core/layer.cpp`](https://github.com/Niko1221/Strata/blob/68d642db54d4e41054f74ff09d9d173dbcaa446d/engine/src/core/layer.cpp):
  `kv_plan`, `qsa_state_bytes`, `qsa_state_init`, `kv_host_alloc`.
- [`engine/include/strata/kernels/kv_stream.hpp`](https://github.com/Niko1221/Strata/blob/68d642db54d4e41054f74ff09d9d173dbcaa446d/engine/include/strata/kernels/kv_stream.hpp).
- [`engine/src/kernels/cuda/kv_stream.cu`](https://github.com/Niko1221/Strata/blob/68d642db54d4e41054f74ff09d9d173dbcaa446d/engine/src/kernels/cuda/kv_stream.cu).

Confirmed details:

1. `kv_plan` derives logical page count from `max_cells/page_size`; mode 1 is selected when the configured resident window is smaller than the full context.
2. VRAM pools, page table, CLOCK map, miss arrays and control block are carved from the QSA state arena. The authoritative host copy is a separate per-state allocation.
3. Host allocation is pinned and device-mapped. On non-Windows systems it can use anonymous `mmap` + `cudaHostRegister` or `cudaHostAllocMapped|Portable`, with environment-controlled preference/fallback. This is not a normal pageable host vector.
4. Host arrays are laid out in the existing page-oriented format. The allocation size is `pages * kv_block_bytes(...) + 1024` bytes per state/layer, and the cursor assigns format-specific K/V planes.
5. The streaming resolver is graph-capturable and uses CLOCK to make selected QSA pages resident. Its copy kernel transfers complete same-format page runs from host to VRAM. It does not understand 128-token KVarN records or decode sub-page lanes.
6. `kv_stream_reset` clears the residency map; it does not rewrite canonical host K/V.

**KVarN consequence:** replace neither the host allocator wholesale nor the page table. Introduce a distinct canonical tile allocation/descriptor and a custom selected-lane refill path. The current `KvHostPools` / `runs_of()` byte-run contract cannot represent the different canonical and resident granularities.

### 12.2 MTP draft ring (`kv_mode == 2`)

The ring is a distinct QSA state, not the main session's CLOCK-managed streaming map:

- `kv_plan` selects mode 2 when `ring_cells > 0` and the requested ring is smaller than the logical context; its slot count is the rounded ring window in four-token pages.
- Its page table is static: `page_table[block] = block % n_slots`.
- The draft ring also has an authoritative host copy because all nonzero modes allocate host storage. The ring's VRAM slots are a moving window, not a second CLOCK cache.
- `kv_ring_restore` refills the last required ring pages from the host copy on resume.
- `conversation_kv_restore` restores canonical host data and then calls `refresh_residency`: mode 1 resets CLOCK residency, while mode 2 explicitly refills the draft ring. The conversation-swap path follows the same refresh rule.
- The layer source comments that the MTP drafter's state is created with the KV globals switched to INT8, including when the main state uses K8V4.

**KVarN consequence:** the main KVarN cache and MTP draft ring need separate integration decisions. The first implementation should not silently quantize the drafter ring or assume it can use the main resolver. If KVarN is ever applied to draft state, it needs a ring-aware policy for tile wrap, partial tile retention and restore; a 128-token tile can straddle the ring's four-token page wrap boundary. A simpler first milestone is to keep the draft ring in its existing format and apply KVarN only to committed main-session QSA state, subject to explicit acceptance/rollback validation.

### 12.3 Q4Lite Strix Halo Radix Paged Arena is a third allocator

The separate [`engine/src/q4lite/q4_radix_arena.hpp`](https://github.com/Niko1221/Strata/blob/68d642db54d4e41054f74ff09d9d173dbcaa446d/engine/src/q4lite/q4_radix_arena.hpp) path is specific to the Strix Halo Q4Lite path. It allocates one shared physical KV pool per attention layer, uses a freelist of 64-token physical macro-pages, and maps each macro-page to 16 contiguous four-token QSA page-table entries. It also deduplicates full 64-token prefixes and uses per-macro-page reference counts with Copy-on-Write detachment before overwrite.

For KVarN's 128-token tile, one tile spans **two** 64-token macro-pages. A KVarN implementation on this path must:
- reserve/detach both macro-pages before modifying either half of a shared prefix;
- encode and stage the full 128-token tile before publishing either half as current;
- prevent attention from observing a mixed-generation pair of macro-pages;
- preserve CoW refcounts and prefix-cache invalidation semantics;
- avoid assuming that the ordinary `kv_mode == 1` host-pinned store exists here.

This allocator is not the generic QSA streaming allocator and is not part of the initial Qwen4-35B-A3B CUDA implementation unless the selected build actually activates this Strix Halo route.

### 12.4 Revised integration boundary

The first runtime target remains the ordinary QSA main-session state (`kv_mode == 1`), with FP16 sink and incomplete tile staging, canonical KVarN host records, and four-token FP16 resident pages. Keep the MTP draft ring in its current format initially. Treat conversation save/restore as a required canonical-store operation: snapshot sizing, copy, validation, restore, prefix restore and residency refresh must all understand the KVarN record format and its staging tail.

Do not claim conversation-cache compatibility by merely copying the packed record. The snapshot format currently serializes page-oriented K/V planes and format flags; KVarN needs an explicit format identifier/version, tile count, committed-token extent, sink bytes, incomplete-tail bytes, and per-tile metadata. Restoring mode 1 must reset/refill selected lanes from the restored canonical records; restoring a draft ring remains a separate ring operation.

### 12.5 Updated blockers

Before CUDA runtime work, specify and test:

1. Which allocator owns the KVarN canonical records and FP16 staging (ordinary QSA state arena versus dedicated host allocation).
2. How the canonical record and staging tail are included in conversation snapshot/save/restore/prefix/swap and compatibility validation.
3. How a committed 128-token tile is atomically published against concurrent QSA readers and CLOCK refill.
4. Whether MTP acceptance is committed before encoding; draft-ring format remains unchanged in the first milestone.
5. Whether the Strix Halo Radix allocator is in scope. If yes, add two-macro-page CoW/publish transaction tests separately.
6. Pinned-host-memory pressure and cleanup/lifetime: `kv_host_alloc` memory lives with the process; KVarN's reduced record size does not remove the FP16 sink, tail staging, snapshots or temporary encode scratch.

This is source-level analysis only. No Strata runtime code, allocator modification, CUDA execution, or hardware validation has been performed.


## 13. LEONES host-only snapshot codec contract

The first snapshot model is now implemented under
`research/experiments/strata-kvarn-k4v2-20261214/reference/`:

- `kvarn_qsa_snapshot.hpp`: versioned K4V2/G128 snapshot envelope and strict
  decode/restore/prefix contract.
- `kvarn_qsa_snapshot_test.cpp`: round-trip, corruption, truncation,
  transactional restore, prefix-boundary and session-swap tests.

Version 1 uses a 72-byte little-endian header with magic/version, explicit
K4/V2 bit widths, D=256, two KV heads, ten QSA layers, G=128, 128-token FP16
sink, canonical bytes per tile, FP16 bytes per token, committed extent, tile
count, and incomplete-tail length. The payload is FP16 sink, complete packed
tile records (including KVarN metadata), FP16 incomplete tail, and CRC32.

Decode rejects unsupported versions, geometry/preset mismatches, nonzero
reserved fields, inconsistent committed extents, malformed tile/tail sizes,
truncation, trailing bytes, and checksum errors. Restore is transactional:
the destination changes only after the complete candidate has decoded and
validated.

Prefix restore can retain complete packed tiles. If the requested prefix ends
inside a published tile, the caller must supply the exact KVarN decoder to
materialize the selected prefix into FP16 tail staging; the snapshot model does
not duplicate or approximate KVarN decode. Prefixes inside the existing
incomplete tail reuse its FP16 staging bytes. Prefixes cannot split the FP16
sink or exceed the committed extent.

This is a CPU-only serialization contract simulator. It does not prove Strata
snapshot ABI compatibility, page-oriented snapshot copy behavior, pinned-host
allocation lifetime, mode-1 CLOCK reset, selected-lane CUDA refill, MTP ring
restore, Radix CoW, or concurrent restore safety. Runtime restore must
invalidate all resident generations and repopulate selected lanes from the
restored canonical records. The MTP draft ring remains a separate format and
is intentionally not converted by this model.


### Snapshot model CI result

The new snapshot contract CTest passed under both GCC and Clang, and the independent pinned-upstream K4V2 golden job completed successfully in [LEONES run #56](https://github.com/robertosantosx2/LEONES/actions/runs/49270836651). The run validates the host-only snapshot codec and the existing upstream CPU parity gate; it does not validate Strata's actual conversation snapshot ABI or runtime restore path.


The snapshot test was extended to include the residency boundary: a successful restore invalidates every modeled resident page, pre-restore reads are rejected, and a selected lane becomes readable only after refill. [Run #59](https://github.com/robertosantosx2/LEONES/actions/runs/49271086683) passed GCC and Clang (all five CTest targets) plus the pinned upstream golden generation/comparison/artifact job. This validates only the host-side contract model.
