# KVarN K4V2 CPU reference — LEONES

**State (2026-12-15):** C++17 self-tests PASS on GCC and Clang; pinned upstream CPU golden parity PASS; standalone CUDA FWHT, selected-lane decoder, Sinkhorn and K4V2 packer passed native SM86 checks; integrated FWHT → Sinkhorn → K4V2 encoding achieved exact 32,768/32,768-byte parity on an NVIDIA RTX 3050 Laptop (SM86), merged in [PR #355](https://github.com/robertosantosx2/LEONES/pull/355). No Strata runtime integration, model-quality or performance claim. The pinned upstream fixture was generated successfully in [GitHub Actions run #21](https://github.com/robertosantosx2/LEONES/actions/runs/49240354295). Artifact: `kvarn-k4v2-upstream-golden` (ID `16729690009`, 598,200 bytes; expires 2027-01-13). NPZ SHA-256: `d72dc271bcf3ea81b2e1e0730a3510b436ab3567ac6cbe5df45b7b0fb2b29e4b`. **C++ versus upstream parity: PASS**, including exact K4/V2 codes, all FP16 metadata bit patterns, and all 32,768 serialized bytes. The host-side QSA page/tile mapping and tile-publication state tests pass in [CI run #38](https://github.com/robertosantosx2/LEONES/actions/runs/49242167629) on GCC and Clang. A second host-only contract simulator now models canonical tile generations, stale resident-page rejection, selected-lane refill, eviction, and failed-publication atomicity; its new CTest target passed on GCC and Clang in [run #41](https://github.com/robertosantosx2/LEONES/actions/runs/49242814883); the independent upstream-golden rerun in that run is still in progress. The next integration contract is documented in [the QSA storage audit](../../../../docs/subprojects/Strata/KV-KVARN-QSA-STORAGE-CONTRACT-2026-12-14.md).  
**Preset:** `kvarn_k4v2_g128`, `D=256`, `G=128`, `K_BITS=4`, `V_BITS=2`, `sinkhorn_iters=8`.

## Files

- `kvarn_k4v2_reference.hpp`: tile-level K4V2 transform, packing, metadata and reconstruction.
- `kvarn_k4v2_reference_test.cpp`: deterministic synthetic tile, layout assertions, FP16 conversion tests, packing-order tests, deterministic serialization and reconstruction metrics.
- `CMakeLists.txt`: standalone C++17 test and golden-comparator targets.
- `kvarn_k4v2_golden_compare.cpp`: field-level C++ comparator against upstream golden arrays and serialized record.
- `compare_upstream_golden.py`: temporary binary bridge from NPZ to the C++ comparator.
- `kvarn_qsa_mapping.hpp` / `kvarn_qsa_mapping_test.cpp`: host-side mapping from four-token QSA pages to 128-token KVarN tiles and a committed-token tile-publication state reference.
- `kvarn_qsa_residency.hpp` / `kvarn_qsa_residency_test.cpp`: host-only model of canonical tile generations, stale resident-page rejection, selected-lane refill, eviction, and atomic failed-publication behavior.
- `../../../../.github/workflows/kvarn-reference.yml`: GCC/Clang GitHub Actions job.

## Build and run

```sh
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build --parallel 2
ctest --test-dir build --output-on-failure
```

CPU-only; no CUDA, PyTorch, vLLM or Strata dependency.

## Implemented semantics

- Normalized Sylvester Hadamard matrix.
- Rotate-on-write: cast K/V and H to FP16, multiply by H, and round scratch output to FP16. K layout is `[D,G] = (K @ H).T`; V layout is `[G,D] = V @ H`.
- Log-domain Sinkhorn: alternating column/row sample-standard-deviation normalization, upstream clipping and best-so-far selection.
- K per-channel asymmetric RTN at 4 bits; V per-token asymmetric RTN at 2 bits.
- Upstream scale/zero-point absorption.
- K packing: two values per byte, even token in low nibble. V packing: four values per byte, first channel in the least-significant two bits.
- Little-endian IEEE binary16 metadata, exact field ordering, aligned tile allocation and inverse reconstruction.
- For `D=256,G=128`: 26,880 raw bytes and 32,768 aligned bytes per head/tile.

## Explicit limitations

1. CPU parity is established only for the pinned D=256/G=128 K4V2 fixture; this does not prove CUDA or Strata runtime parity.
2. CPU FP32 reductions and summation order may differ from PyTorch/Triton and cuBLAS, even though rotate-on-write models FP16 operands/output.
3. Optional `KVARN_RTN_QUANTILE` clipping is not implemented; default min/max RTN only.
4. Only K4V2 is implemented; do not infer general bit-width or arbitrary-shape support.
5. Sink/tail pools, partial tiles, QSA paging, CUDA Graphs, host/device coherence and model quality are outside this tile reference.

## Upstream golden fixture generator

`generate_upstream_golden.py` creates a deterministic NPZ fixture using the pinned KVarN/vLLM Python implementation. Run it in the dependency environment of the pinned KVarN checkout:

```sh
python research/experiments/strata-kvarn-k4v2-20261214/reference/generate_upstream_golden.py \
  --kvarn-root /path/to/KVarN \
  --device cpu \
  --output /tmp/kvarn_k4v2_golden.npz
```

The NPZ contains raw and rotated K/V, Hadamard matrix, Sinkhorn-balanced tiles and scales, unpacked integer codes, FP16 metadata, and the final aligned storage record. A JSON manifest records shapes, dtypes, source commit, byte counts and SHA-256. The GitHub Actions `upstream-golden` job generates this fixture from the pinned source commit and uploads it as the `kvarn-k4v2-upstream-golden` artifact. Run #21 completed successfully. The artifact contains 20 arrays: raw K/V, FP16 Hadamard and rotated K/V, Sinkhorn balanced matrices and factors, unpacked K4/V2 codes, FP16 metadata, and the 32,768-byte aligned record. Manifest: D=256, G=128, K4/V2, 8 iterations, raw=26,880 bytes, aligned=32,768 bytes, CPU device. NPZ SHA-256: `d72dc271bcf3ea81b2e1e0730a3510b436ab3567ac6cbe5df45b7b0fb2b29e4b`.

## Next gate

Extend host-side lifecycle coverage and validate the CUDA FWHT ordering against the normalized Sylvester Hadamard fixture before CUDA quantization work. Numerical tolerances must account for backend reduction order; no arbitrary quality threshold is accepted.


## CI debugging record

- Run #18 exposed a shape/broadcasting bug: Sinkhorn returned scale tensors shaped `[N,1,C]` and `[N,R,1]`, but the batched store helpers expected `[N,C]` and `[N,R]`. Concatenation expanded metadata and produced 353,024 bytes instead of 26,880.
- The generator now explicitly squeezes those singleton dimensions before calling the K/V store helpers.
- Run #21 confirms the corrected generator produces the expected upstream record size and uploads the golden artifact. GCC and Clang jobs also pass in that run.
- This is fixture-generation success only. No parity claim is made until the C++ reference consumes the same fixture and compares intermediate tensors, metadata, packed codes and final bytes.


## C++ golden comparison

The comparator is built as `kvarn_k4v2_golden_compare` by the standalone CMake project. The Python bridge reads the NPZ and writes little-endian arrays into a temporary directory, then passes that directory to the C++ executable. It reports Hadamard and rotation differences, K/V Sinkhorn balanced tensors and factors, quantized-code mismatch count, per-field FP16 metadata mismatches, and final serialized-record byte mismatches (including aligned padding). The comparator gates numerical intermediates with explicit tolerances and requires exact equality for packed codes, metadata bit patterns, and the complete 32 KiB record. The GitHub Actions `upstream-golden` job now runs this comparison before uploading the fixture. The first comparator run revealed a test-harness orientation error: upstream's exposed rotated K tensor is `[G,D]`, whereas the K store contract is `[D,G]`. The comparator initially failed to transpose that fixture array; V rotation and all V Sinkhorn values already matched. After correcting the K transpose, [GitHub Actions run #29](https://github.com/robertosantosx2/LEONES/actions/runs/49241153307) passed the full comparator.


## Upstream parity result — PASS

[GitHub Actions run #29](https://github.com/robertosantosx2/LEONES/actions/runs/49241153307) completed successfully. The C++ implementation was fed the upstream FP16 rotated tiles and compared with the pinned Huawei fixture. Results:

| Stage | Maximum absolute error | Outside tolerance / mismatches |
|---|---:|---:|
| Hadamard FP16 | 0 | 0 / 65,536 |
| K rotation FP16 | 4.76837e-7 | 0 / 32,768 |
| V rotation FP16 | 0 | 0 / 32,768 |
| K Sinkhorn balanced | 5.96046e-7 | 0 / 32,768 |
| K Sinkhorn column factors | 0 | 0 / 128 |
| K Sinkhorn row factors | 9.53674e-7 | 0 / 256 |
| V Sinkhorn balanced | 4.76837e-7 | 0 / 32,768 |
| V Sinkhorn column factors | 9.53674e-7 | 0 / 256 |
| V Sinkhorn row factors | 0 | 0 / 128 |

Quantized code mismatches: **0**. FP16 metadata bit-pattern mismatches: **0 across all six fields**. Serialized record mismatches: **0 / 32,768 bytes**, including alignment padding. Final result: `UPSTREAM GOLDEN PARITY: PASS`.

The fixture artifact for run #29 is `kvarn-k4v2-upstream-golden` (ID `16729303645`, 598,202 bytes, expires 2027-01-13). The comparator is now part of the CI `upstream-golden` job. This validates the current D=256/G=128 K4V2 CPU reference for the deterministic fixture and pinned upstream commit; it does not establish arbitrary-shape support, CUDA parity, Strata lifecycle correctness, model quality, or performance.


## QSA residency coherence simulator

The new `kvarn_qsa_residency.hpp` reference models the boundary between canonical packed KVarN tiles and expanded four-token QSA resident pages. Each published tile has a monotonically increasing generation. Resident lanes carry the generation they were decoded from; after a new tile publication, old resident lanes become stale and reads reject them until a selected lane is refilled. Eviction removes only residency metadata and leaves the canonical record intact. A failed encode/publication leaves the prior generation and bytes untouched. The test covers stale-read rejection, partial refill, eviction/refill, independent tile generations, invalid page indices, and failed-publication atomicity.

This is deliberately a host-side contract simulator: it does not perform KVarN decode, allocate Strata VRAM slots, synchronize CUDA streams, or prove concurrent-reader safety. The CI job added to CTest must pass on both GCC and Clang before this contract is treated as validated.


### QSA append transaction model

- `kvarn_qsa_append.hpp` models pending speculative tokens separately from
  accepted staging and emits complete 128-token tiles only on acceptance.
- `kvarn_qsa_append_test.cpp` integrates append acceptance/rejection with the
  canonical/resident generation model and checks publication/refill coherence.
- CTest target: `kvarn_qsa_append`.

The model is host-only and does not claim Strata runtime, CUDA, MTP/DFlash,
allocator, concurrency, or graph-capture validation.


## Strata allocator and lifecycle audit

The source-level integration audit is expanded in the [QSA storage contract](../../../../docs/subprojects/Strata/KV-KVARN-QSA-STORAGE-CONTRACT-2026-12-14.md). Key distinction: ordinary main-session QSA streaming uses a CLOCK-managed page cache backed by authoritative pinned host memory; MTP uses a separate modulo-mapped draft ring with host-backed restore; Q4Lite Strix Halo has a third 64-token macro-page CoW allocator. The first KVarN runtime milestone is limited to ordinary main-session streaming, leaving the MTP ring unchanged. Conversation snapshot format/versioning and restore/refill remain mandatory blockers.

Latest append transaction model CI: [run #44](https://github.com/robertosantosx2/LEONES/actions/runs/49244809738) — GCC, Clang and upstream golden comparator passed. CPU-only reference/contract evidence; no CUDA or Strata runtime validation.


## Versioned QSA snapshot contract (host-only)

`kvarn_qsa_snapshot.hpp` and `kvarn_qsa_snapshot_test.cpp` add a version-1
little-endian snapshot envelope for the K4V2/G128 Qwen4 target geometry. The
72-byte header records magic, format version, K4/V2 bit widths, D, KV heads,
QSA layer count, group/sink token extents, canonical bytes per tile, FP16 bytes
per token, committed token extent, published tile count, and partial-tail
length. The payload is ordered as FP16 sink, complete canonical tile records
(including their KVarN metadata), FP16 incomplete tail, followed by CRC32.

Decode validates the format/version, exact geometry, reserved field, token
extent, payload lengths, tile sizes, tail size, and checksum before returning
state. `restore_transactional` decodes into a temporary object before replacing
the destination, so malformed/truncated snapshots leave the prior state intact.
Prefix restore retains complete packed tiles and FP16-materializes a partial
prefix from a published tile through an explicit caller-supplied decoder. This
is intentional: the snapshot codec must not invent a second KVarN decoder or
silently slice opaque packed records. A prefix inside the current incomplete
tail reuses the already staged FP16 bytes.

Tests cover sink-only and multi-tile round trips, prefix boundaries around
128-token publication edges, decoder-required partial prefixes, session-state
swap, bad magic/version/geometry, truncation, checksum corruption, and
transactional failure. The codec models canonical snapshot data only; it does
not model Strata page-table serialization, pinned allocations, VRAM residency,
MTP ring snapshots, runtime format migration, or concurrent restore. A runtime
restore must additionally invalidate all resident QSA lanes and refill each
selected lane from the restored canonical generation.


Snapshot contract CI: [run #56](https://github.com/robertosantosx2/LEONES/actions/runs/49270836651) — GCC and Clang builds passed; all five CTest targets passed on both compilers; pinned upstream golden generation, C++ comparison and artifact upload passed. This run validates the snapshot model at commit `30badda3d9d4bac9e96f2e2daf3dd83c7fa6dc98`; later documentation-only commits do not change the tested code. No Strata runtime, CUDA, MTP ring or hardware validation is implied.


Snapshot restore/residency integration test update: [run #59](https://github.com/robertosantosx2/LEONES/actions/runs/49271086683) passed GCC, Clang, all five CTest targets, upstream fixture generation, exact C++ golden comparison and artifact upload. The snapshot test now explicitly models clearing all resident pages after restore, rejects pre-restore reads, and requires selected-lane refill before access. This remains a host-only contract, not actual Strata VRAM restore.
\n\n## Canonical store and allocator contract\n\n`kvarn_qsa_canonical_store.hpp` provides a host-only checked byte planner and per-QSA-layer canonical store. It keeps FP16 sink allocation, bounded FP16 incomplete-tail capacity, and complete packed KVarN tile records as separate ownership/accounting domains. Tile publication validates exact record size, advances a per-layer tile generation, and preserves the previous record when validation/allocation fails. The test covers Qwen4-35B-A3B q4_lite sizing (2.5 MiB sink, approximately 2.48 MiB maximum tail staging, 640 KiB per complete model tile across ten QSA layers), overflow rejection, bounds, layer isolation, and replacement semantics.\n\nThis remains an in-memory CPU contract, not Strata's pinned-host allocator, CUDA allocation, asynchronous publication, or runtime integration. The tail capacity is reserved per layer but its bytes are committed only when replaced.\n

## QSA page decoders and canonical-store hardening

- `kvarn_qsa_canonical_store.hpp`: checked host-side sink/tail/tile storage. Its geometry planner now derives the K4V2 record stride from D/group and rejects mismatched declarations; the append transaction model commits accepted batches atomically. See [PR #332](https://github.com/robertosantosx2/LEONES/pull/332).
- `kvarn_qsa_lane_decoder.hpp`: selected 4-token lane decode directly from packed K4/V2 metadata, plus multi-head resident-page assembly in `[kv_head][token][head_dim]` order. Selected lanes are compared against full-tile reconstruction. See [PR #327](https://github.com/robertosantosx2/LEONES/pull/327).
- `kvarn_qsa_fp16_pages.hpp`: FP16 sink and incomplete-tail page reads, including partial final pages. See [PR #331](https://github.com/robertosantosx2/LEONES/pull/331).
- `kvarn_qsa_snapshot.hpp`: snapshot record and FP16 byte strides are now recomputed from declared geometry with checked 64-bit arithmetic. See [PR #333](https://github.com/robertosantosx2/LEONES/pull/333).

These are CPU-only reference contracts. They do not establish pinned-host allocation, CUDA refill, graph capture, actual Strata snapshot ABI compatibility or runtime correctness.


## Checked arithmetic and decoder hardening — 2026-12-14

The core `make_layout` path now checks all packed payload, metadata, offset and aligned-stride calculations before multiplication/addition can wrap. `ceil_div` rejects a zero divisor and avoids the overflow-prone `a+b-1` formula; `next_power_of_two` rejects unrepresentable results. Regression coverage includes extreme aligned dimensions and boundary helpers. See [PR #343](https://github.com/robertosantosx2/LEONES/pull/343).

The selected-lane QSA decoder checks output element extents and requires consistent K/V bit widths across KV heads before assembling a resident page ([PR #344](https://github.com/robertosantosx2/LEONES/pull/344)). The FP16 sink/tail page decoder rejects zero committed extents, page-id multiplication overflow and mismatched K/V source byte extents ([PR #345](https://github.com/robertosantosx2/LEONES/pull/345)).

Validation: all three PRs passed GCC and Clang builds, all CTest targets, pinned Huawei KVarN golden comparison, V1 regression and runtime-v11 regression. This is CPU-only validation; CUDA transforms, device refill, graph capture and Strata runtime remain unvalidated.


## CUDA prototypes and snapshot size preflight — 2026-12-15

Two standalone CUDA translation units now compile in the kvarn-cuda-compile GitHub Actions gate:

- kvarn_cuda_fwht.cu: one-block-per-vector normalized 256-point Sylvester FWHT, FP16 input/output. Merged in [PR #347](https://github.com/robertosantosx2/LEONES/pull/347).
- kvarn_cuda_lane_decode.cu: selected 1–4 token K4V2/G128 lane decode for each KV head, producing FP16 K/V in [kv_head][token][head_dim] order. Merged in [PR #350](https://github.com/robertosantosx2/LEONES/pull/350).

The CUDA workflow compiled both kernels with nvcc in [run #49422192393](https://github.com/robertosantosx2/LEONES/actions/runs/49422192393). The FWHT-only initial gate also passed in [run #49421687165](https://github.com/robertosantosx2/LEONES/actions/runs/49421687165). These are compile-only results; no GPU execution, device-vs-CPU numerical parity, Strata FWHT ordering, graph-capture behavior, runtime integration or performance is established. The kernels remain standalone prototypes.

The snapshot codec now exposes SnapshotCodec::encoded_size(), validating the snapshot and checking all size arithmetic before reserve(); see [PR #349](https://github.com/robertosantosx2/LEONES/pull/349). GCC, Clang, CTest, pinned Huawei golden comparison, V1 and runtime-v11 regression gates passed in [run #49421939520](https://github.com/robertosantosx2/LEONES/actions/runs/49421939520). The CUDA/refill compile PR #350 also passed the full CPU/golden and regression matrix in [run #49422192364](https://github.com/robertosantosx2/LEONES/actions/runs/49422192364), [run #49422192349](https://github.com/robertosantosx2/LEONES/actions/runs/49422192349) and [run #49422192510](https://github.com/robertosantosx2/LEONES/actions/runs/49422192510).

All three implementation PRs are merged into the LEONES KVarN research branch. The selected-lane implementation was first proposed as #348, then rebased as #350 after the concurrent CUDA workflow change caused a merge conflict; #348 was closed as superseded.


## Native CUDA device parity — 2026-12-15

The standalone CUDA prototypes and their integrated fixed-profile pipeline have now been exercised on the MSI NVIDIA GeForce RTX 3050 Laptop GPU (SM86), using native `nvcc -arch=sm_86` compilation.

| Component | Native device result |
|---|---|
| 256-point normalized FWHT | K max abs 9.53674e-7; V max abs 0; no values outside tolerance |
| Selected-lane K4V2 decoder | 0 max abs error for tested pages 0, 1, 15, 30 and 31, both KV heads |
| K4V2 packer | 0 mismatches across the complete 32,768-byte record |
| Sinkhorn | K/V balanced matrices and all scale vectors within 5e-4 tolerance; observed max abs below 7.2e-7 |
| Integrated FWHT → Sinkhorn → packer | **0 mismatches / 32,768 bytes** against the pinned upstream record |

The integrated harness is `kvarn_cuda_e2e_parity.cu`; its fixture exporter uses only raw FP16 K/V and the expected final canonical record from the upstream NPZ. The actual CUDA stages produce the intermediate rotated/balanced values and packed record. The harness reports:

```text
GPU: NVIDIA GeForce RTX 3050 Laptop GPU compute 8.6
K4V2 end-to-end record byte mismatches: 0/32768
KVarN CUDA END-TO-END PARITY: PASS
```

The implementation and CI gates were merged in [PR #355](https://github.com/robertosantosx2/LEONES/pull/355), merge commit [`a16f901`](https://github.com/robertosantosx2/LEONES/commit/a16f901def6e917bec8f4589c4c10063aef8ecda). All seven PR-head checks passed before merge. Post-merge workflow runs are tracked separately and must be checked before declaring the merge CI complete.

This remains a fixed-geometry numerical/serialization result, not a production Strata encoder. No claim is made for tile staging/publication, snapshot ABI, host/VRAM coherence, graph capture, concurrency, model quality or performance.


## Strata ConversationKv snapshot-envelope adapter — 2026-12-15

`kvarn_strata_snapshot_adapter.hpp` models the audited Strata `ConversationKv` five-part envelope while preserving the existing outer session-file v1 structure. It maps complete aligned K4V2/G128 records to `k`, FP16 sink plus incomplete tail to `v`, leaves `k_scale`/`v_scale` empty because metadata is embedded in each record, and preserves QSA indexer rows in `pooled`. The proposed format tag is reserved only in this LEONES reference; it is not an upstream Strata identifier and must be reconciled with the selected fork before runtime use.

Prefix restore keeps only complete packed tiles. If the requested extent ends inside a published tile, an injected decoder must materialize the requested leading tokens into FP16 staging; if it ends in the source's incomplete FP16 tail, those bytes are copied directly. Validation and decoder failure leave the destination unchanged. Tests cover 128/129/255/256/257/384/385 boundaries, two-head record sizing, QSA page rounding, indexer spare rows, malformed metadata/part extents, checked arithmetic and transactional failure.

The CTest target `kvarn_strata_snapshot_adapter` passed on GCC and Clang, together with the pinned upstream golden comparison, V1 regression and runtime-v11 regression, at PR #358 head `e97b9dee45d5e33ca959d9f270a8507d8ecf0972` (CPU reference run [#49558316907](https://github.com/robertosantosx2/LEONES/actions/runs/49558316907), V1 [#49558316855](https://github.com/robertosantosx2/LEONES/actions/runs/49558316855), runtime-v11 [#49558317003](https://github.com/robertosantosx2/LEONES/actions/runs/49558317003)). This is a host-only envelope contract, not actual Strata session-file, runtime snapshot, prefix-restore, allocator or CUDA integration. See [PR #358](https://github.com/robertosantosx2/LEONES/pull/358).


## Atomic QSA append/publication/residency lifecycle — 2026-12-15

`kvarn_qsa_lifecycle.hpp` composes the accepted-token boundary, complete 128-token KVarN tile encoding, canonical host publication and four-token QSA resident-lane lifecycle into one host-only transaction model. Draft tokens remain isolated until acceptance. The encoder is invoked only for complete tiles; every completed tile in a batch is encoded and size-validated before committed state changes. Canonical-map updates are prepared off to the side and swapped only after all encoding and allocation succeeds, so a failed multi-tile batch leaves pending tokens, accepted extent, staging, canonical records and resident state unchanged.

Published tiles receive ordered IDs and generations. A resident lane records the generation it was decoded from; selected-lane refill is required before read, eviction drops only residency, unrelated tiles retain their current lanes, and restore clears all resident lanes while retaining canonical host records. The test covers 127/128-token publication, rejected draft at the boundary, multi-tile encoder failure and retry, exact canonical record sizing, selective refill, independent tile residency, restore invalidation and eviction.

CTest target: `kvarn_qsa_lifecycle`. This remains a deterministic CPU contract with injected encoder/decoder callbacks. It does not execute the CUDA encoder/decoder, Strata CLOCK allocator, pinned-host storage, stream ordering, graph capture, concurrent readers, MTP ring or runtime snapshots. In particular, real runtime publication still needs a device/host synchronization and generation protocol that prevents in-flight attention reads from observing mixed tile generations.


## QSA reader quiescence and generation publication — 2026-12-15

`kvarn_qsa_reader_quiescence.hpp` adds a host-only publication gate for the race left outside the append/residency lifecycle model. Readers acquire an RAII lease that pins one tile generation. A replacement publication for that tile is refused while any lease remains active; after the final reader releases, publication atomically swaps the canonical record and advances its generation. Reader counts and publication are protected by a mutex, and unrelated tiles can progress independently.

The CTest target `kvarn_qsa_reader_quiescence` covers multiple readers, deferred publication, final-reader quiescence, generation visibility, independent tile progress, invalid-record rejection and cross-model lease rejection.

This is a deterministic host contract, not CUDA stream/event synchronization or a Strata attention-reader integration. The runtime must still connect lease lifetime to actual in-flight QSA kernels, establish producer/consumer stream ordering, handle cancellation/error paths, and remain graph-capture compatible. A mutex-based model is not a proposed CUDA hot-path implementation.


## Ten-layer session lifecycle composition — 2026-12-15

`kvarn_qsa_session_lifecycle.hpp` and its CTest target compose accepted/draft
append state, ten independent per-layer canonical stores, 4-token resident
pages, generation-bound read leases, global maintenance, aggregate snapshots
and prefix restore. The model fixes the record scope explicitly:

- 65,536 bytes per QSA layer/tile (2 KV heads × 32 KiB/head);
- 655,360 bytes per model tile (10 layers in ascending order);
- aggregate byte order: [tile][layer][KV head][32 KiB/head record].

A chunk is prepared for every affected layer before any layer is committed.
Injected failure in layer 9 leaves all ten canonical maps, accepted extent,
tail and pending draft unchanged; retry then publishes every layer. Snapshot
capture requires global maintenance and verifies all ten layer tile extents.
Restore is transactional and clears every layer's resident pages. Prefix tests
cover 127/128/129/255/256/257 tokens; when a prefix cuts through a packed tile,
the decoder is called independently for each layer and produces layer-specific
FP16 tail staging.

This is a host-only session coordinator contract. It deliberately does not
claim that Strata's ten CUDA streams already provide the modeled global commit
barrier, GPU reader leases, stream drain, pinned-host lifetime, graph-capture
safety, actual ConversationKv ABI compatibility, or runtime snapshot support.
The snapshot aggregation is an explicit [tile][layer] byte layout, not a
silent reinterpretation of the current per-layer ConversationKv adapter.

CTest target: `kvarn_qsa_session_lifecycle`.


The session model also treats the incomplete FP16 tail as layer-specific:
`kFp16BytesPerTokenPerLayer = 2,048` for two KV heads, K+V and D=256.
Snapshot capture rejects a non-empty tail until all ten layer payloads are
provided at the exact byte extent. Prefix restore either slices each layer's
existing FP16 tail or decodes the boundary packed tile independently for all
ten layers. A late-layer decode failure leaves the destination session intact.


**Extent boundary:** the ten-layer session coordinator starts immediately after the fixed
128-token FP16 sink. The sink remains separately owned and is not serialized by this
post-sink aggregate coordinator. Its lease/maintenance state machine is single-threaded
and host-only; it is not a mutex-backed or CUDA synchronization primitive.


## Ten-layer Strata ConversationKv session adapter — 2026-12-15

`kvarn_strata_session_snapshot_adapter.hpp` bridges the aggregate ten-layer
post-sink session snapshot to Strata's actual outer representation:
`SavedConversation::kv` is one `ConversationKv` per QSA layer, followed by
an optional draft entry. This was checked against pinned
`Niko1221/Strata@68d642db54d4e41054f74ff09d9d173dbcaa446d`.

Export transposes `[tile][layer][KV head][32 KiB/head]` into ten independent
per-layer `k` parts, and combines each layer's supplied FP16 sink and tail
into its `v` part. Import performs the inverse mapping and keeps token IDs,
sink bytes, indexer pooled rows and FP16 tail payloads as separate caller-owned
metadata/payloads. `k_scale` and `v_scale` remain empty.

Prefix restore delegates to the existing per-layer ConversationKv prefix
adapter and passes the layer identity to the boundary decoder. The ten-layer
destination is replaced only after all ten per-layer restores succeed.
The helper adds the 128-token sink to the coordinator's post-sink extent.
MTP/draft K/V is intentionally excluded from the initial main-session target.

CTest target: `kvarn_strata_session_snapshot_adapter`. Host-only format and
ordering contract; not upstream Strata ABI acceptance or runtime integration.


## Mapped-pinned canonical resource owner — 2026-12-15

`kvarn_qsa_pinned_resources.hpp` models Strata's audited per-QSA-layer host
allocation strategy without invoking CUDA. It injects `cudaHostAllocMapped`,
`mmap + cudaHostRegisterMapped`, device-alias and release operations, then
tests fallback order and rollback if registration or alias acquisition fails.

The session owner reserves one contiguous mapped region per QSA layer with
stable offsets for sink, FP16 tail capacity and canonical tile records. This
matches the existing `QsaState` one-host-allocation-per-layer shape and
accounts for fixed tile capacity. Construction is all-layer transactional;
a failure in a later layer releases every earlier candidate. Reinitialization
is refused until the caller explicitly drains and releases the current owner.

The pinned Strata source comment describes its existing KV host copy as
process-lifetime; `session_release()` does not free/unregister it. The model's
explicit release hook is therefore a proposed stronger ownership contract, not
a claim about existing Strata behavior. The caller must drain GPU readers and
DMA before release.

CTest target: `kvarn_qsa_pinned_resources`. Fake-backend host tests only.


## Pinned-backed canonical tile store — 2026-12-15

`kvarn_qsa_pinned_canonical_store.hpp` connects the fixed per-layer pinned
resource regions to the canonical KVarN tile lifecycle. It writes the FP16
sink, tail staging and complete aligned records directly into the CPU view of
the mapped allocation; tile views point into the same allocation's record
range, not a second heap copy. Per-layer generation counters remain host
metadata, and record capacity is fixed at resource creation.

The view is deliberately sequential and host-only. It does not provide
cross-thread reader synchronization, CUDA visibility guarantees, or a lease
that protects a tile pointer from concurrent replacement. The resource owner
must outlive every view and reader, and can be released only after the external
GPU/DMA drain. CTest target: `kvarn_qsa_pinned_canonical_store`.


## Pinned canonical reader quiescence — 2026-12-15

`kvarn_qsa_pinned_reader_quiescence.hpp` wraps the pinned-backed canonical
store with a mutex-protected lease manager. A read lease pins one
(layer,tile,generation); replacement of that tile is refused until its final
reader releases, while unrelated layers/tiles remain independently writable.
A global maintenance lease succeeds only at zero readers and blocks all new
reads/publications for its full lifetime.

This is a host synchronization model around CPU-visible mapped storage. It
does not synchronize CUDA streams, GPU readers or DMA and must not be used as
a substitute for the runtime event/fence protocol. The resource owner must
outlive the store and every lease. CTest target:
`kvarn_qsa_pinned_reader_quiescence`.


CI note: `kvarn-reference.yml` is published on `main` and its pull-request path filter now runs only when files under this reference tree change. Workflow-only PRs no longer attempt to build this tree against a base branch that does not contain it.

## Geometry-sized host lifecycle and model commit contracts — 2026-12-16

The host reference now separates the q4_lite ten-layer fixture from the selected QSA layer count:

- `kvarn_qsa_session_lifecycle.hpp` provides `SessionLifecycleModelT<Layers>` and `SnapshotT<Layers>`; legacy ten-layer aliases remain for q4_lite compatibility.
- `kvarn_qsa_model_generation.hpp` models a two-phase model-generation barrier. A candidate remains invisible until every QSA layer has been submitted, prepared and completed. Failed candidates remain owned until all submitted operations are explicitly drained.
- `kvarn_strata_session_snapshot_adapter.hpp` provides geometry-sized `SessionPartsT<Layers>` and `LayerBytesT<Layers>` for aggregate-to-per-layer ConversationKv conversion.

Regression instantiations cover 1, 2, 10 and 12 QSA layers. Snapshot import rejects a per-layer count mismatch. These are compile-time host-reference contracts; they do not discover the loaded model's layer count at runtime. Production must read the actual model metadata and fail closed unless the selected adapter geometry matches it.

The CTest suite labels `kvarn_strata_session_snapshot_adapter` with `kvarn;geometry`. The KVarN reference workflow is now also present on the repository default branch via PR #443, so later reference-tree pull requests can run GCC, Clang, full CTest and the pinned Huawei upstream-golden comparator.
