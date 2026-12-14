# KVarN asynchronous tile publication contract

**Status:** design gate for the first ordinary QSA streaming runtime; no CUDA implementation is claimed.

## Scope

The first runtime target remains the ordinary main-session QSA path (`kv_mode == 1`) for Qwen4-35B-A3B q4_lite geometry. One canonical KVarN tile spans 128 tokens; QSA residency pages span four tokens. MTP mode 2 and the separate Q4Lite Radix allocator remain out of scope.

## State model

For each QSA layer, keep these extents distinct:

- `accepted_tokens`: monotonically increasing committed token extent.
- `published_tiles`: complete 128-token KVarN records visible to readers.
- `tail_tokens`: accepted but not-yet-published tokens, 0..127, stored in FP16.
- `canonical_generation[tile]`: generation of the authoritative packed record.
- `resident_generation[page]`: generation from which a four-token VRAM page was decoded.

A speculative/draft token is not accepted staging. Rejected tokens must never advance any committed extent or trigger publication.

## Publication protocol

1. Append accepted FP16 K/V into preallocated staging.
2. When an accepted extent completes a 128-token tile, construct the complete K4V2 record in scratch that is not visible to readers.
3. Validate record geometry, metadata and encoder completion.
4. Publish the canonical record and generation as one logical commit.
5. Mark every resident page belonging to the replaced tile stale.
6. Refill only selected four-token lanes from the newly published canonical generation.
7. Mark each resident lane current only after its decode and device write have completed on the stream that owns the refill.

A reader must never observe a mixture of old and new generations within a tile. Publication failure leaves the prior canonical record and generation intact.

## CUDA stream and graph-capture requirements

- All staging, encoder scratch, descriptors, completion flags and event storage are allocated before graph capture.
- No host allocation, device allocation, pageable-memory registration, mutex wait, stream synchronization or device-to-host status read is allowed inside the captured append/refill path.
- Cross-stream visibility must be established with explicit stream/event dependencies; host-side generation updates alone do not prove device completion.
- A graph replay must not reuse scratch while an earlier replay still consumes it. Use graph-owned or slot-indexed scratch with explicit lifetime.
- Chunked prefill may cross multiple 128-token boundaries. The append operation must handle zero, one or multiple complete tiles plus a partial tail without exposing intermediate state.
- Error paths must fail closed: do not advance committed extent, canonical generation or resident validity before all required work succeeds.

## Required tests before CUDA

- CPU transaction model: batch spanning two full tiles plus a partial tail.
- Failure injection at encode, canonical-copy and publication stages.
- Stale-page read rejection after generation change.
- Selected-lane refill makes only completed lanes current.
- Rejected speculative tokens around positions 127/128/129 and 255/256.
- Repeated graph replay with at least two staging slots and delayed completion to detect scratch reuse.
- Multi-stream producer/consumer test proving event ordering.

## Metrics and observability

Track separately: canonical packed bytes, FP16 sink, FP16 tail, expanded resident pages, encode scratch, refill scratch, page-table/control overhead, and peak transient bytes. Report allocation capacity and committed payload separately.

## Not established

This contract does not establish graph-capture compatibility, CUDA race freedom, stream ordering, pinned-host behavior, or performance. The host-only append/residency simulators are necessary but not sufficient evidence.
