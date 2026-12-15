# KVarN QSA asynchronous publication and reader-ordering contract

Date: 2026-12-15

Status: design contract for the first Qwen4-35B-A3B QSA runtime; not an implementation.

## Scope

This contract closes the gap between the host-only append/residency model (#359) and reader-quiescence model (#360). It defines the ordering obligations for an asynchronous KVarN tile publication when the canonical record is host-resident and QSA consumes four-token FP16 resident pages.

Target geometry remains the audited Qwen4-35B-A3B q4_lite target: 10 full-attention/QSA layers, two KV heads, D=256, QSA page size 4, KVarN tile size 128. Do not substitute Strata's default Qwen3.8-Flash-Next geometry.

## Required happens-before chain

A tile generation G must move through the following states. Each transition is published only after its producer operation has completed successfully.

1. **Staged** — accepted tokens for the complete 128-token tile are immutable to the encoder. Speculative/rejected tokens are excluded. Incomplete tails remain FP16 and are not encoded.
2. **Encoded** — the CUDA encoder has completed FWHT, K/V orientation conversion, eight-iteration Sinkhorn, and K4V2 packing into a preallocated output buffer. The encoder completion event must be observed before any host canonical bytes are exposed.
3. **Canonical-published** — the complete aligned 64 KiB/tile/QSA-layer record (two 32 KiB head records) has been copied or transferred into its authoritative host allocation. Publication must be atomic at the descriptor/generation level; no consumer may observe a partially written record.
4. **Resident-refilled** — selected four-token lanes have been decoded from exactly generation G into their FP16 resident page slots. Refill completion must be observed before the page table advertises those slots as valid for G.
5. **Page-table-visible** — page-table entries and residency-generation tags are updated as one logical publication. A reader must never see a valid page-table entry paired with a stale or partially written resident lane.
6. **Attention-readable** — attention launch is ordered after the page-table-visible transition on the consuming stream, or waits on an explicit event recorded after that transition. The read lease/generation pin remains alive until the attention kernel has completed, not merely until its launch returns.

The ordering relation is:

`encode_done(G) -> canonical_publish(G) -> refill_done(G) -> page_table_visible(G) -> attention_read(G) -> attention_done(G) -> release_reader(G)`

If an implementation uses separate streams, every cross-stream edge above requires an explicit event wait or a stronger documented synchronization primitive. Stream-local launch order alone does not establish cross-stream order.

## Ownership and lifetime

- The accepted FP16 tile staging buffer cannot be reused until the encoder has finished reading it.
- The encoded output buffer cannot be reused until canonical host publication has completed.
- The canonical host record remains authoritative across VRAM eviction; eviction only drops resident pages.
- A resident page slot cannot be recycled until all kernels that may read its previous contents have completed.
- A generation descriptor cannot be freed while any reader lease or asynchronous producer/consumer operation references it.
- The owner of a reader lease must outlive the lease. Runtime ownership should be tied to a request/session object with explicit shutdown draining, not a temporary stack object.
- Snapshot, prefix restore, session swap, and teardown must first stop new readers and drain in-flight work before replacing or freeing canonical/staging allocations.

## Failure and cancellation rules

- Encoder failure: do not publish canonical bytes or advance generation; retain the previously committed canonical generation.
- Host-copy/publication failure: do not advertise the new generation; keep old descriptor and resident mapping valid.
- Selected-lane decode failure: do not mark the affected page valid for the new generation. A later retry may refill it.
- Page-table publication failure: roll back/invalidate all entries tentatively associated with the candidate generation before readers can observe them.
- Attention launch failure: release the reader pin only after proving no kernel was enqueued; if enqueue status is ambiguous, conservatively drain the relevant stream/event before release.
- Cancellation: stop accepting new work for the request, wait for in-flight encoder/refill/attention operations, then discard uncommitted staging. Never free buffers based only on host-side cancellation.
- Device/context error: mark affected residency invalid and rebuild from canonical host records after a known-safe synchronization boundary; do not infer completion from a failed event query.

## Graph-capture constraints

The decode/append hot path must use preallocated staging, encoder scratch, encoded buffers, event objects, lane-refill scratch, page-table update buffers, and descriptor storage. No host allocation, pinned-memory registration, blocking device synchronization, or dynamic stream/event creation may occur inside a captured region.

If a required host canonical publication cannot be performed in a graph-safe way, split the operation into an explicit graph boundary with a documented completion dependency. Do not silently insert device-wide synchronization to make the prototype pass.

## CLOCK and page-table integration

The existing QSA resolver assumes page-sized byte runs and matching host/VRAM page layouts. KVarN canonical storage is 128-token tiles, so the existing resolver cannot copy canonical records directly. The custom path must:
- resolve requested logical 4-token pages to tile ID and lane offset;
- pin the canonical tile generation while the selected-lane decoder consumes it;
- reserve destination resident slots without exposing them as valid;
- decode only requested lanes;
- wait for decode completion;
- publish page-table slot and generation metadata;
- retain the canonical record independently of CLOCK eviction.

CLOCK eviction must invalidate the page-table mapping before a resident slot is reused, and must respect in-flight attention readers. The exact synchronization mechanism must be selected from Strata's real allocator/stream ownership during runtime integration.

## Memory and performance implications

For the audited target, one KVarN tile is 64 KiB per QSA layer across two KV heads; ten QSA layers therefore encode 640 KiB per 128-token tile. The first 128 sink tokens and incomplete tail remain FP16. Initial resident pages are FP16: 8 KiB per four-token page per layer, versus 2,304 B for Q4_0. Canonical host savings do not imply resident-VRAM savings.

All staging, encoded-output, pinned-host, resident-page, page-table, event, and temporary scratch allocations must be accounted separately. Any overlap between two generations during safe publication is transient memory and must be included in the peak budget.

## Validation required before runtime implementation

1. Audit actual Strata stream ownership for append, QSA refill, attention launch, CLOCK eviction, snapshot and teardown at a pinned source commit.
2. Identify whether canonical host storage is ordinary pinned, mapped, or device-accessible memory and document visibility semantics.
3. Add CUDA event-order tests that deliberately delay each producer stage and prove consumers cannot observe it early.
4. Add concurrent reader/publication tests with multiple QSA pages from one tile and unrelated tiles.
5. Exercise cancellation, failed encoder/refill, graph capture, restore and allocator reuse.
6. Run sanitizer/race instrumentation where supported and validate on SM86 as well as the intended production architectures.
7. Benchmark graph replay and decode throughput; no host synchronization or allocation may appear in the captured hot path.

## Explicit non-claims

This document does not establish that current Strata code already provides these guarantees. It is not a CUDA implementation, not a proof of stream ordering, and not a performance claim. The host-only models in #359/#360 validate state contracts but cannot establish GPU memory visibility or kernel completion.
