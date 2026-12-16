# Strata KVarN K4V2 — integration design and reference-test plan

**Date:** 2026-12-14  
**Status:** research/design with exact pinned-upstream CPU golden parity, host-side QSA lifecycle/snapshot contracts, and native SM86 CUDA end-to-end byte parity for the fixed D=256/G=128 K4V2 tile; GCC/Clang/NVCC CI passed before merge. No Strata runtime integration, model-quality result, or performance claim is included here.  
**Development boundary:** LEONES owns the research record and acceptance evidence. Runtime implementation belongs in the dedicated `robertosantosx2/Strata` fork branch, then may be proposed to `Niko1221/Strata` after validation. Do not develop on either repository's `main`.

## 1. Decision

Investigate a native, opt-in Strata KV representation named `STRATA_KV_KVARN`, initially targeting Qwen4-35B-A3B full-attention layers with K4/V2 and group/tile size 128.

Keep existing FP16, INT8, FP8, Q4_0 and K8V4 paths unchanged. Do not quantize GDN/recurrent state: this work concerns only the ten full-attention layers. Do not port the vLLM Python/Triton backend wholesale; reproduce the storage and transform semantics in Strata's native C++/CUDA architecture.

The first correctness milestone should quantize to KVarN storage, reconstruct selected K/V to FP16, and reuse the existing Strata attention implementation. A fused packed-attention path is a later optimization, justified only by measurements.

## 2. Upstream algorithm to reproduce

Reference implementation: [huawei-csl/KVarN](https://github.com/huawei-csl/KVarN), pinned for this audit to commit `9ae9c427b5e44bd1fc78161cf2a0ef4794ddb428` (latest observed upstream commit on 2026-12-14). The relevant `config.py` and `kvarn_store.py` sources were fetched from that revision; the `kvarn_store.py` blob SHA is `70a2469cdb5128ac31fc40834e07418dba0f0324`.

The K4V2 path is not simply independent scalar K4 and V2 quantization. Its relevant stages are:

1. Form token groups/tiles of 128 and apply the channel-wise Hadamard rotation.
2. Apply the iterative variance-normalization procedure (log-space/Sinkhorn-like scaling).
3. Quantize K asymmetrically to 4 bits and V asymmetrically to 2 bits using round-to-nearest.
4. Store the associated scale/zero-point or equivalent metadata required by the exact upstream layout.
5. Apply the read-side scales and inverse transform during reconstruction.

The dense backend explicitly supports head sizes 128, 256 and 512. For D=256 and G=128, K and V are non-square and `_sinkhorn_pack_kv` launches the Triton Sinkhorn operation separately for K `[N,D,G]` and V `[N,G,D]`; do not force them into a single square/batched path. The batched store helpers accept the configured bit widths, including K4/V2, while the simple single-tile helpers currently assert 4-bit and must not be mistaken for a K4V2 reference path. The K4V2 packed decode uses `PACK_K=2` and `PACK_V=4`, with low-order packed values first. The exact K/V reconstruction equations are `(q_K * s_col_K + zp_K) * s_row_K` and `(q_V * s_row_V + zp_V) * s_col_V`.

The implementation must be derived from the pinned upstream revision and its code, not from this summary. Preserve upstream ordering, rounding, saturation, metadata precision, and padding rules. Capture upstream-produced golden vectors from the batched K4V2 path before writing Strata CUDA kernels.

Relevant upstream source areas to inspect/pin:
- `vllm/v1/attention/backends/kvarn_attn.py`
- `vllm/v1/attention/ops/triton_kvarn_decode.py`
- `vllm/model_executor/layers/quantization/kvarn/config.py`
- `vllm/v1/attention/ops/kvarn_store.py`

## 3. Target geometry and corrected storage estimate

Qwen4-35B-A3B has 10 full-attention layers, 2 KV heads per such layer, and head dimension 256. The remaining layers use GDN/recurrent state and are outside this KV format.

For one 128-token group and one KV head, the raw payload estimate is:

| Component | Bytes |
|---|---:|
| K4 codes: 256 × 128 × 4 / 8 | 16,384 |
| K metadata (estimate; verify exact upstream layout) | 1,280 |
| V2 codes: 256 × 128 × 2 / 8 | 8,192 |
| V metadata (estimate; verify exact upstream layout) | 1,024 |
| **Raw total** | **26,880** |

Raw total / 128 = 210 bytes per token per head. The KVarN storage helper's alignment rule for head dimensions >=256 rounds the per-token stride to the next power of two: 210 -> 256 bytes. Therefore the aligned tile is 32,768 bytes (32 KiB) per head, not 26,880 bytes.

Across 10 layers × 2 KV heads:

- **Aligned KVarN estimate:** 5,120 bytes/token.
- **At 256K tokens:** 1.25 GiB (binary GiB), before sink/tail/runtime overhead.
- **Q4_0 reference:** 5,760 bytes/token, or 1.40625 GiB at 256K.
- **Expected saving vs Q4_0:** approximately 11.1%, not 27%.
- **FP16 sink:** if 128 tokens remain FP16, this adds 2.5 MiB per sequence.

These are layout-derived estimates, not measured allocator usage. The reference test must assert the actual serialized/aligned byte count. Report persistent compressed bytes separately from scratch buffers, staging slots, page tables, pinned-host allocation, resident VRAM, and allocator fragmentation.

The upstream tail-pool slot formula `group * heads * head_dim * 4` gives 256 KiB per layer for this geometry, or 2.5 MiB across ten full-attention layers for one pool slot. This is not a fixed two-slot total: the upstream pool reserves sink + in-progress tail per active request, plus blocks touched by chunked prefill and headroom (`max(2 * max_num_seqs + prefill_blocks + 8, 8)` slots). Its budget is taken from the post-weight usable GPU-memory envelope and caps scheduler concurrency. Strata must size an equivalent pool against its own allocator/residency budget; a 5 MiB-per-request simplification is not a safe capacity model.

## 4. Strata integration constraints

The detailed source audit and proposed host/resident storage contract are maintained in [KV-KVARN-QSA-STORAGE-CONTRACT-2026-12-14.md](KV-KVARN-QSA-STORAGE-CONTRACT-2026-12-14.md). It distinguishes Qwen4-35B-A3B's q4_lite target (40 trunk layers / 10 QSA layers) from Strata's default Flash-Next geometry (48 / 12).

Strata's QSA KV streaming path has host-pinned/device-mapped canonical storage, a device-resident page cache, page-table-based selection, eviction/refill, and capture-aware execution. The KVarN representation must preserve these semantics.

- The upstream dense KVarN backend requires one cache block to equal one complete 128-token tile (`block_size == group`). Strata's QSA pages are 4 tokens, so one KVarN tile spans 32 QSA pages. This is a genuine storage-granularity mismatch: a design that independently evicts/refills one 4-token page cannot treat each page as a self-contained KVarN record. The integration must either introduce a 128-token compression/ownership unit above the 4-token residency pages, or prove a compatible sub-tile representation without changing KVarN's normalization semantics. This is a blocking architecture question, not just an index conversion.
- Keep the canonical encoded representation stable across VRAM eviction and H2D refill. Do not silently convert the canonical copy to FP16.
- Introduce an explicit mapping from each 4-token QSA page to `(KVarN tile_id, lane_offset)`. A complete 128-token KVarN tile owns 32 QSA pages. The proposed residency model is: canonical host copy stores the immutable packed tile; VRAM page slots hold only the selected/decompressed 4-token lanes. This initial FP16-resident approach costs 8,192 B per four-token page per QSA layer, 3.56× the current Q4_0 resident page size; this VRAM trade-off must be included in the allocator budget. On a miss, gather and dequantize the requested lanes from the packed host tile. This preserves 4-token QSA residency without pretending each 4-token page is an independently quantized KVarN record. Writes remain in FP16 staging until a complete 128-token tile can be flushed. Validate this model against QSA's writer/update and page-eviction invariants before implementation. Generic `kv_stream_resolve` byte-run copies cannot be reused unchanged: KVarN canonical host tiles and expanded resident QSA pages have different granularities and representations.
- Preserve the 128-token FP16 sink, incomplete final tiles, append/update, chunked prefill, conversation resume, and ring restore.
- Preserve MTP/DFlash accepted/rejected draft lifecycle and host/device coherence.
- CUDA Graph capture must use preallocated scratch and stable addresses; no capture-time allocation, CPU synchronization, or hidden host round trips.
- First target CUDA. HIP is a separate follow-up after the storage contract and tests stabilize.

## 5. Proposed implementation sequence

1. **Pin upstream semantics.** Record KVarN repository commit, relevant source-file hashes, exact config, and license/provenance. Generate deterministic upstream golden vectors.
2. **C++ reference.** Implement a CPU reference that matches upstream transforms, quantization, metadata, inverse transform, and alignment. Keep it independent of CUDA code.
3. **Storage contract.** Define versioned metadata, tile geometry, alignment, sink/tail handling, and serialization invariants. Reject incompatible/unknown layouts explicitly.
4. **CUDA quantize/dequantize.** Port stages independently and compare every intermediate against the CPU reference and golden vectors.
5. **Strata lifecycle.** Integrate an opt-in format identifier into allocation, append, page selection, eviction, refill, restore, and graph-capture paths.
6. **FP16 reconstruction path.** Reconstruct only selected K/V values to FP16 and call the existing attention implementation.
7. **Correctness and model quality.** Run deterministic tensor tests, attention-output comparisons, then logits/perplexity or task-level comparisons against FP16 and Q4_0 baselines.
8. **Performance gate.** Benchmark prefill/decode, sparse retrieval, context length, concurrency, and all memory pools before considering fused packed attention.

Candidate paths (verify current fork layout and CMake conventions before creating files):
- `engine/include/strata/kernels/kv_kvarn.hpp`
- `engine/src/kernels/cuda/kv_kvarn_quantize.cu`
- `engine/src/kernels/cuda/kv_kvarn_dequantize.cu`
- `engine/tests/kv_kvarn_reference_test.cpp`
- `docs/KV_KVARN.md`

## 6. Required test matrix

### Reference and layout
- Fixed seeds and upstream golden vectors for D=256, group=128, 2 KV heads.
- Test supported dimensions separately; do not infer D=128/512 support without checking upstream constraints.
- Exact raw bytes, aligned bytes, metadata offsets, and deterministic encoding.
- Finite scales/normalizers; saturation and rounding edge cases; no NaN/Inf.
- Round-trip absolute/relative error, cosine similarity, and per-channel error distributions.

### Tile and lifecycle boundaries
- Tile lengths 1, 127, 128, 129; multiple tiles; append across a tile boundary.
- Sink lengths 0 and 128; incomplete final tile; chunked prefill.
- QSA sparse selections touching one lane, multiple lanes, and tile boundaries.
- Evict/refill/restore parity; pinned-host/device parity.
- MTP/DFlash draft accept and reject paths.
- CUDA Graph capture/replay with preallocated scratch.

### Model-level and performance
Compare FP16, INT8/FP8 where supported, K8V4, Q4_0, and KVarN using the same model, prompt, context, batch, and sampling settings. Report:
- persistent KV bytes/token and total bytes;
- host-pinned bytes, resident VRAM, transient staging and allocator overhead separately;
- quantize/dequantize overhead;
- prefill and decode throughput/latency;
- sparse retrieval latency and long-context retrieval quality;
- maximum concurrency under a fixed memory budget;
- logits/attention-output deviation and task-level quality.

Do not invent universal numerical error thresholds. Derive acceptance limits from the existing Q4_0 baseline and the model's measured sensitivity, and publish the exact methodology.

## 7. Acceptance gates

A prototype is not ready for upstream submission until all are true:

- CPU reference matches pinned upstream golden vectors.
- CUDA output matches the CPU reference within documented numeric tolerances.
- Actual aligned storage matches the byte accounting, including sink and tail.
- Existing formats and non-KVarN execution are unchanged.
- QSA sparse selection, eviction/refill, resume/restore, and graph capture pass.
- Model quality is not materially worse than the Q4_0 baseline.
- Memory reduction versus Q4_0 is measured end-to-end, including staging and metadata.
- No unjustified decode regression versus Q4_0; any trade-off is quantified.
- The implementation is isolated behind an explicit opt-in flag and has no default behavior change.

## 8. Current state and next action

As of 2026-12-14, development remains in LEONES and is deliberately limited to research/reference code; no Strata runtime kernel or MSI validation is claimed. The pinned CPU reference matches the Huawei KVarN fixture for D=256/G=128, K4/V2: zero quantized-code mismatches, zero FP16 metadata bit-pattern mismatches, and zero differences across the full aligned 32 KiB record. The QSA page/tile mapping test now covers every sink page and all 32 pages of each of the first two compressed tiles, plus committed-token publication boundaries. GitHub Actions [run #38](https://github.com/robertosantosx2/LEONES/actions/runs/49242167629) is fully green for GCC, Clang and upstream golden generation/comparison. Next, model tile publication and resident-page coherence explicitly in the host reference, including versioning, stale-page invalidation, refill, speculative rollback and eviction. Only after that state machine and the allocator/tail-pool budget are resolved should CUDA work begin.

## References

- KVarN upstream: https://github.com/huawei-csl/KVarN
- Strata upstream: https://github.com/Niko1221/Strata
- Strata KV streaming implementation (audited upstream revision): https://github.com/Niko1221/Strata/blob/68d642db54d4e41054f74ff09d9d173dbcaa446d/engine/include/strata/kernels/kv_stream.hpp
- Strata Qwen4 geometry: https://github.com/Niko1221/Strata/blob/main/docs/QWEN4_35B.md


## 9. CPU reference — first implementation

A standalone C++17 reference and a low-resource test target have been added under:

- [Reference implementation and test instructions](../../../research/experiments/strata-kvarn-k4v2-20261214/reference/REFERENCE.md)
- [C++ reference header](../../../research/experiments/strata-kvarn-k4v2-20261214/reference/kvarn_k4v2_reference.hpp)
- [Deterministic layout/round-trip test](../../../research/experiments/strata-kvarn-k4v2-20261214/reference/kvarn_k4v2_reference_test.cpp)

The implementation covers the tile-level K4V2 path: normalized Sylvester Hadamard rotation (FP16 operands/output), Sinkhorn balancing, K4 and V2 RTN, absorbed scales/zero-points, low-bit packing, little-endian FP16 metadata, aligned tile allocation and inverse reconstruction.

**Validation status:** compiled and tested by GCC and Clang in GitHub Actions. Its intermediate tensors, quantized codes, six FP16 metadata fields, and complete aligned 32,768-byte record match the pinned upstream CPU fixture for D=256/G=128, K4/V2, eight Sinkhorn iterations. The separate QSA mapping test also passes in both compiler jobs. This is CPU/reference parity only; CUDA FWHT parity, other geometries, Strata runtime paging, model quality and performance remain unverified.


## 10. Upstream golden fixture — generation completed

GitHub Actions [run #21](https://github.com/robertosantosx2/LEONES/actions/runs/49240354295) completed successfully on 2026-12-14. Both C++ compiler jobs (GCC and Clang) passed, and the independent `upstream-golden` job checked out Huawei KVarN at `9ae9c427b5e44bd1fc78161cf2a0ef4794ddb428`, installed CPU PyTorch plus NumPy, generated the fixture, and uploaded artifact **[kvarn-k4v2-upstream-golden](https://github.com/robertosantosx2/LEONES/actions/runs/49240354295)** (artifact ID `16729690009`, 598,200 bytes, expires 2027-01-13).

Fixture identity:
- NPZ SHA-256: `d72dc271bcf3ea81b2e1e0730a3510b436ab3567ac6cbe5df45b7b0fb2b29e4b`.
- Profile: CPU, D=256, G=128, K4/V2, eight Sinkhorn iterations.
- Storage: 26,880 raw bytes; 32,768 aligned bytes.
- Contents: raw K/V, FP16 Hadamard and rotated K/V, Sinkhorn-balanced K/V and normalization factors, unpacked integer K4/V2 codes, FP16 scales/zero-points, and final aligned byte record.

The CI debugging uncovered and fixed a concrete generator defect: `variance_normalize_batched` returns K/V scale tensors with singleton dimensions `[N,1,C]` and `[N,R,1]`; the batched storage helpers require `[N,C]` and `[N,R]`. Passing the unsqueezed tensors caused broadcasting and an invalid 353,024-byte concatenated record. The generator now removes those singleton dimensions before storage. Run #21 proves the generator completes with the expected configured record size; it does **not** prove C++ numerical or byte parity.

### Next gate: consume the fixture from C++

Add a deterministic comparator that feeds upstream FP16 rotated tiles into the C++ reference and compares, in order:
1. Sinkhorn-balanced K/V tensors and normalization factors (FP32 tolerances, with max absolute/relative error reported).
2. Quantized integer codes and all FP16 metadata fields.
3. Raw 26,880-byte record and 32,768-byte aligned record, including padding.
4. Decoded rotated tensors and inverse-rotated reconstruction metrics.

Do not hide mismatches behind broad tolerances. First identify whether they originate in variance statistics/reduction order, clipping, RTN tie behavior, metadata absorption/FP16 rounding, packing, or the Hadamard/rotation path. Only claim exact byte parity if every serialized byte matches. Otherwise document the first differing field and justified numerical tolerance. No CUDA kernel work begins until this comparison is understood.


### C++ versus upstream comparison result — PASS

GitHub Actions [run #29](https://github.com/robertosantosx2/LEONES/actions/runs/49241153307) passed the full comparator after the K-layout transpose correction. Maximum absolute differences were: Hadamard 0; K rotation `4.76837e-7`; V rotation 0; K Sinkhorn balanced `5.96046e-7`; K column factors 0; K row factors `9.53674e-7`; V Sinkhorn balanced `4.76837e-7`; V column factors `9.53674e-7`; V row factors 0. No intermediate exceeded the configured tolerances. Quantized code mismatches: 0. All six FP16 metadata fields had 0 bit-pattern mismatches. The final 32,768-byte aligned record had **0 byte mismatches**, including padding. CI printed `UPSTREAM GOLDEN PARITY: PASS`.

The first failed comparator attempt was itself useful: it exposed that the fixture's rotated K array is exposed as `[G,D]`, while the storage/Sinkhorn contract is `[D,G]`. The comparator had initially compared those flat arrays without transposing K. V and V Sinkhorn already matched exactly/within FP32 noise. The comparator now performs the explicit transpose before K comparison and encoding. This is a comparator correction, not a change to the C++ reference algorithm.

**Scope of this PASS:** deterministic CPU fixture, pinned Huawei commit, D=256/G=128, K4/V2, eight Sinkhorn iterations. It does not prove CUDA kernel parity, other geometries, Strata QSA paging/lifecycle, model quality, or performance.


## 12. QSA storage contract audit

The source-level audit is documented in [KV-KVARN-QSA-STORAGE-CONTRACT-2026-12-14.md](KV-KVARN-QSA-STORAGE-CONTRACT-2026-12-14.md). The key result is that 128-token KVarN tiles map to 32 four-token QSA pages, while the first 128 tokens remain an FP16 sink. The host copy must remain canonical packed KVarN; a custom resolve/refill path must decode only selected four-token lanes into FP16 resident pages. Tile publication must be transactional with speculative acceptance, partial tails, chunked prefill, graph capture, and host/VRAM coherence. No runtime implementation has started because those lifecycle and VRAM-budget decisions remain open.


## 13. Next implementation unit — transactional tile publication and resident-page coherence

The existing `TileLifecycle` is intentionally small: it tracks pending draft tokens, accepted committed tokens, full-tile publication count and the incomplete tail. It does **not** yet model canonical tile bytes, resident QSA page slots, page generations, eviction, refill, or concurrent readers. Do not treat it as proof of host/VRAM coherence.

The next host-only reference should make these transitions explicit:

1. A tile has a monotonically increasing generation. A newly encoded canonical record becomes visible only after the complete tile has been accepted and encoded successfully.
2. Each resident page records the tile generation from which its FP16 lane was decoded. A page is readable only when its generation equals the currently published canonical tile generation (or when it is a sink/incomplete-tail FP16 page with a matching staging version).
3. Publishing a new tile generation marks every resident page belonging to that tile stale. A stale page must not be returned by selection; it must be refilled from the new canonical record or safely evicted.
4. Refill decodes exactly the requested four-token lane and stamps the resident slot with the published generation. Nonresident lanes remain compressed in canonical storage.
5. Eviction removes residency metadata but never changes the canonical record. Refill after eviction must reproduce the same FP16 lane bytes as refill before eviction.
6. Rejected speculative tokens do not change committed tile generation, canonical bytes, or resident-page generations. Acceptance crossing a 128-token boundary publishes exactly the complete committed tile(s), leaving the partial tail staged.
7. A failed encode or failed publication leaves the previous canonical generation readable; publication must be atomic from the model's perspective.

Required tests: publish while zero/one/all pages are resident; read before and after stale invalidation; refill selected lanes from the new generation; evict then refill; append while pages are resident; reject drafts immediately before and after a tile boundary; accept multiple tiles in one commit; failed encode leaves prior generation intact; sink and incomplete-tail pages never enter the compressed-tile path. This model remains a LEONES contract simulator, not a Strata allocator or CUDA implementation.


### Host-side resident-page coherence model added

The next contract increment is now implemented in the LEONES reference tree: `kvarn_qsa_residency.hpp` and `kvarn_qsa_residency_test.cpp`. It models per-tile canonical generations and per-page resident generations. Successful publication advances the canonical generation and makes old resident pages unreadable until selected-lane refill; eviction preserves canonical bytes; failed publication preserves the previous generation. Tests cover stale reads, partial refill, eviction/refill, invalid page indices and independent tile generations. The new CTest target is included in the GCC/Clang workflow. **Status: implementation committed; the new CTest target passes on GCC and Clang in [run #41](https://github.com/robertosantosx2/LEONES/actions/runs/49242814883). The independent upstream-golden rerun is still in progress.** It remains a host-side contract simulator, not Strata runtime code or CUDA behavior.


## 14. Allocator and lifecycle audit update

The deeper Strata source audit now distinguishes three different QSA storage paths:

- Ordinary main-session streaming (`kv_mode == 1`): page-oriented pinned/device-mapped host copy is authoritative; VRAM pages are selected through the CLOCK resolver.
- MTP draft ring (`kv_mode == 2`): a separate ring state with a static modulo page table and host-backed ring restore; it is not the main CLOCK cache.
- Q4Lite Strix Halo Radix arena: a separate allocator with 64-token physical macro-pages, 16 QSA pages per macro-page, prefix deduplication and Copy-on-Write.

The 128-token KVarN record maps to 32 QSA pages and, on the Radix path, spans two physical macro-pages. That path would require a two-macro-page CoW and atomic generation-publication protocol; it is not assumed to be in scope for the initial Qwen4-35B-A3B integration.

The first runtime milestone is narrowed to ordinary main-session QSA streaming. Keep the MTP draft ring in its existing format initially. Conversation snapshots are now an explicit integration blocker: KVarN needs format/version metadata, committed extent, sink, partial-tail and tile records, plus correct restore/refill behavior. See the expanded [QSA storage contract](KV-KVARN-QSA-STORAGE-CONTRACT-2026-12-14.md).

The new host-only append transaction model passed GCC, Clang and the pinned upstream golden comparator in [CI run #44](https://github.com/robertosantosx2/LEONES/actions/runs/49244809738). This does not validate Strata runtime, CUDA, snapshots or hardware.


## 15. Host-side snapshot/restore model

LEONES now contains a CPU-only versioned snapshot contract:
`reference/kvarn_qsa_snapshot.hpp` and
`reference/kvarn_qsa_snapshot_test.cpp`. The wire format explicitly identifies
K4V2/G128 and the Qwen4 target geometry, stores the FP16 sink, complete
canonical KVarN tile records, committed-token extent and FP16 incomplete tail,
and protects the payload with CRC32. Decode is strict; restore is transactional.

Prefix restore preserves complete compressed tiles. A prefix ending inside a
published tile requires the caller's exact KVarN decoder to materialize the
partial tile as FP16 tail staging. This avoids treating an opaque packed tile
as if it could be byte-sliced. The current uncompressed tail is copied directly.
The MTP draft ring remains separate and unchanged.

This is not Strata snapshot ABI compatibility. The runtime still needs to
connect the format to conversation snapshot/save/restore/prefix/swap, validate
compatibility with the active model geometry, invalidate mode-1 resident
generations, and perform selected-lane refill. MTP ring restore and Radix
copy-on-write remain separate contracts. No CUDA, allocator, or hardware
behavior is validated by this host model.


Snapshot model CI: [LEONES run #56](https://github.com/robertosantosx2/LEONES/actions/runs/49270836651) passed GCC, Clang, all five CTest targets and the pinned-upstream golden comparator. This is host-only contract evidence, not Strata runtime/CUDA or hardware validation.


The snapshot test now also exercises resident-page invalidation after restore and selected-lane refill. [CI run #59](https://github.com/robertosantosx2/LEONES/actions/runs/49271086683) is fully green across GCC, Clang, all five CTest targets and the pinned-upstream golden comparison. Runtime restore remains unimplemented.


## 16. Native CUDA end-to-end parity — 2026-12-15

The fixed-profile CUDA encoding chain is now validated on native SM86 hardware. The integrated harness in [PR #355](https://github.com/robertosantosx2/LEONES/pull/355), merged as [`a16f901`](https://github.com/robertosantosx2/LEONES/commit/a16f901def6e917bec8f4589c4c10063aef8ecda), consumes only raw FP16 K/V inputs and the expected final record from the pinned upstream golden fixture. It does not feed precomputed rotated, balanced, or quantized intermediate tensors into the device pipeline.

The device-side chain is:

1. Normalized 256-point Sylvester FWHT for 128 K and 128 V vectors.
2. Store-orientation conversion: K transposed to [D=256,G=128], V retained as [G=128,D=256].
3. Eight-iteration log-domain variance normalization for K and V.
4. K4/V2 asymmetric round-to-nearest packing and canonical FP16 metadata serialization.
5. Full aligned-record byte comparison, including zeroed alignment padding.

Native hardware result:

| Measurement | Result |
|---|---:|
| GPU | NVIDIA GeForce RTX 3050 Laptop, SM86 |
| Compile target | `nvcc -arch=sm_86` |
| Profile | D=256, G=128, K4/V2, 8 Sinkhorn iterations |
| Canonical record | 32,768 bytes |
| Byte mismatches | **0 / 32,768** |
| Final result | `KVarN CUDA END-TO-END PARITY: PASS` |

The isolated device tests also passed: FWHT K maximum absolute error 9.53674e-7 and V 0; selected-lane decoder comparisons 0 error for tested pages and both KV heads; K4V2 packer full-record mismatches 0; Sinkhorn balanced matrices and all scale vectors remained within the explicit 5e-4 harness tolerance (observed maximum absolute error below 7.2e-7). The integrated byte-for-byte result is the stronger acceptance gate for this fixed fixture.

The PR-head CI matrix passed GCC, Clang, NVCC compile/link, fixture syntax, runtime contracts, upstream golden comparison and regression checks. Post-merge CI on `a16f901` was queued/running at the time this note was prepared; its final conclusions must be checked separately.

**Scope limits:** this proves the fixed D=256/G=128 numerical and serialization pipeline against one deterministic pinned-upstream fixture on SM86. It does not prove arbitrary shapes, Strata FWHT call-site ordering, production tile staging/publication, host/VRAM generation coherence, snapshot ABI compatibility, CUDA Graph capture, concurrent QSA reader safety, model quality, or throughput.

**Next engineering gate:** keep the initial runtime target limited to ordinary main-session QSA (`kv_mode == 1`). Before runtime CUDA integration, finish the snapshot/save/restore/prefix/swap ABI bridge and define the concrete per-sequence sink/tail allocator, accepted-token publication boundary, resident-page invalidation/refill ordering, and graph-capture-safe preallocated scratch. Keep MTP draft-ring and Radix CoW paths out of the first runtime milestone.


## 17. Integrated coordinator checkpoint — 2026-12-16

The host-side asynchronous QSA coordinator now has a consolidated lifecycle contract in the design branch.

Merged changes:
- [PR #398](https://github.com/robertosantosx2/LEONES/pull/398), merged as [`e75322e`](https://github.com/robertosantosx2/LEONES/commit/e75322e3cc023477b168add84fdf3774129f8579), records the native MSI RTX 3050 Laptop SM86 mapped-pinned CUDA runtime result: `PASS; bytes=65536; checksum=8355840`. This is evidence for the eager-path CUDA adapter only.
- [PR #399](https://github.com/robertosantosx2/LEONES/pull/399), merged as [`6a2aa7f`](https://github.com/robertosantosx2/LEONES/commit/6a2aa7f89c69e2fa4ae363c315c035a816efee2a), consolidates canonical tile leases, monotonic generation fencing, retry-safe failed-refill handling, and explicit terminal retirement after CUDA-owner-confirmed drain.
- [PR #375](https://github.com/robertosantosx2/LEONES/pull/375) was closed as superseded by #399. Its monotonic generation checks and regression intent were incorporated into #399. Its host-only `retire_superseded()` transition was deliberately not carried forward because it could retire a published generation without the explicit device-drain guarantee required by the lease contract.

The consolidated host contract now enforces:
1. A canonical lease is acquired before refill and blocks same-tile replacement until successful reader release or explicit terminal retirement after device drain.
2. Generation IDs increase monotonically for each (layer, tile); stale and duplicate operation generations cannot become canonical.
3. Refill retries retain the original lease. A failed status alone cannot release it.
4. Maintenance is blocked while any operation, reader, or canonical lease remains.
5. The host model does not itself prove CUDA quiescence; the CUDA owner remains responsible for synchronizing/draining every operation that may touch the generation before terminal retirement.

Validation:
- PR-head CI for #399 passed GCC, Clang, the upstream Huawei K4V2 golden comparator, V1 regression, and runtime-v11 regression (workflow runs 49740369025, 49740369148, 49740371114).
- Post-merge KVarN CPU-reference CI passed on merge commit `6a2aa7f` (workflow run [49740548842](https://github.com/robertosantosx2/LEONES/actions/runs/49740548842)): GCC build/test, Clang build/test, and the pinned Huawei upstream-golden generation/comparison all completed successfully.
- The physical SM86 result is the separately recorded #398 evidence. The coordinator changes are host-contract changes and did not trigger another CUDA hardware run.

Scope boundary: this checkpoint is an integrated LEONES reference/host-contract milestone. It does not claim that Strata production CLOCK resolution, QSA page-table mutation, actual refill/attention call sites, CUDA Graph execution, multi-request concurrency, model quality, or performance are integrated or validated.

Next gate: audit the concrete Strata ordinary main-session QSA (`kv_mode == 1`) call sites and implement an adapter that binds the coordinator transitions to real CUDA events, canonical tile ownership, resident-page generation invalidation/refill, and attention completion. Preserve the 128-token KVarN tile versus 4-token QSA page mapping; keep MTP draft-ring and Radix CoW paths outside this first integration milestone.


## 18. Parallel host-contract checkpoint — 2026-12-16

The next KVarN host-contract stage was split into independent review tracks and consolidated here:

- [PR #439](https://github.com/robertosantosx2/LEONES/pull/439), merge commit [`7016ce6`](https://github.com/robertosantosx2/LEONES/commit/7016ce615d672c0f9538b540be5ad4ee82b2d704): adds compile-time `SessionLifecycleModelT<Layers>` and `SnapshotT<Layers>`, retaining ten-layer q4_lite aliases. It covers 1, 2, 10 and 12 QSA layers. This is compile-time geometry selection, not runtime loaded-model discovery.
- [PR #440](https://github.com/robertosantosx2/LEONES/pull/440), merge commit [`7bd0c72`](https://github.com/robertosantosx2/LEONES/commit/7bd0c72dd58cb972caa50164b501bf7006b427fc): adds the model-generation barrier. A candidate is invisible until all QSA layers are submitted, prepared and completed; failed candidates remain owned until all submitted operations drain.
- [PR #442](https://github.com/robertosantosx2/LEONES/pull/442), merge commit [`108ca6f`](https://github.com/robertosantosx2/LEONES/commit/108ca6faad4f15cfbe1cd835089a5ae5dee57374): generalizes the per-layer snapshot adapter and round-trip tests across 1, 2, 10 and 12 layers, with fail-closed layer-count mismatch rejection.
- [PR #443](https://github.com/robertosantosx2/LEONES/pull/443), merged to `main` as [`03525f8`](https://github.com/robertosantosx2/LEONES/commit/03525f89b8956a5089133255a134751ea9bd6db7): publishes the KVarN C++17 reference workflow on the default branch.
- [PR #445](https://github.com/robertosantosx2/LEONES/pull/445), merged to `main` as [`74310c2`](https://github.com/robertosantosx2/LEONES/commit/74310c2166a33dbae660f457d9d5c23e335a6162): removes the workflow file itself from the pull-request path filter, preventing workflow-only PRs from running against a base branch without the reference tree.
- [PR #446](https://github.com/robertosantosx2/LEONES/pull/446), merged into this integration branch as [`3cde364`](https://github.com/robertosantosx2/LEONES/commit/3cde3644bf6cc079686c50980852fbf697c1938f): synchronizes the corrected workflow filter and documents the behavior.
- [PR #444](https://github.com/robertosantosx2/LEONES/pull/444), merged as [`1249a3f`](https://github.com/robertosantosx2/LEONES/commit/1249a3fc66c7c06c37c38e710e69feb0c2d7d0e0), records the parallel checkpoint.
- [PR #441](https://github.com/robertosantosx2/LEONES/pull/441) was closed as superseded by #442 because its dependent branch would have duplicated #439's squash diff. No implementation was lost.

### Validation

- #439: KVarN reference run [49914720829](https://github.com/robertosantosx2/LEONES/actions/runs/49914720829) passed GCC, Clang, CTest and pinned Huawei upstream-golden; V1 and runtime-v11 regressions also passed.
- #440: KVarN reference run [49914432704](https://github.com/robertosantosx2/LEONES/actions/runs/49914432704) passed GCC, Clang, CTest and pinned Huawei upstream-golden; V1 and runtime-v11 regressions also passed.
- #442: final PR-head KVarN reference run [49915580789](https://github.com/robertosantosx2/LEONES/actions/runs/49915580789) passed both GCC and Clang build/test jobs and the complete pinned Huawei golden generation/comparison. V1 run [49915580875](https://github.com/robertosantosx2/LEONES/actions/runs/49915580875) and runtime-v11 run [49915580822](https://github.com/robertosantosx2/LEONES/actions/runs/49915580822) also passed.
- #443's first workflow run [49916068464](https://github.com/robertosantosx2/LEONES/actions/runs/49916068464) failed because the workflow-only PR triggered a checkout on `main`, where the reference sources did not exist. This was a path-filter/configuration failure, not a C++ or golden mismatch; #445 and #446 corrected it.
- The physical CUDA SM86 result remains the separate evidence in #398. None of these host-contract changes adds CUDA hardware validation.

### Geometry and scope boundary

`Layers` is a compile-time template parameter in the host reference. It does not discover the loaded model's layer count at runtime. Production must read the actual model metadata and fail closed unless the selected adapter geometry matches it.

This is an integrated LEONES host-contract milestone, **not** production Strata integration. CLOCK eviction, real QSA page-table mutation, production refill/attention call sites, CUDA Graph execution/replay, multi-request concurrency, model quality and performance remain unvalidated.

### Next gate

Refresh the upstream Strata source map and resolve the current call sites for the ordinary main-session QSA path (`kv_mode == 1`). Then implement an opt-in adapter on the dedicated fork branch that binds the model-generation barrier to real per-layer CUDA completion events, preserves the 128-token KVarN tile / 4-token QSA page mapping, and defers eviction/free until attention completion and final drain. Keep MTP draft-ring, Radix CoW, multi-request and graph replay outside the first production integration PR until their separate lifecycle contracts are proven.
