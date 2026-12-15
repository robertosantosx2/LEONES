# KVarN CUDA QSA event-chain adapter

Date: 2026-12-15

Status: CUDA runtime event primitive with compile/link CI coverage. Not yet integrated into Strata and not yet validated on a GPU in this PR.

## Scope

This PR adds one reusable CUDA event chain for one in-flight (QSA layer, KVarN tile, generation) operation. Create one chain per operation; do not share a chain between concurrent tiles or generations. The five event objects are allocated up front and remain stable until the operation has drained.

The API provides dependency primitives only. It does not own the pinned canonical store, the QSA page table, CLOCK slots, or the reader lease. The caller must keep those owners alive and release the reader lease only after attention completion has been observed.

## Enforced dependency sequence

1. Record `encode_done` on the encoder stream.
2. Host-synchronize `encode_done` before touching/replacing the canonical pinned record.
3. Commit canonical bytes and generation on the host.
4. Record `canonical_published` on the publication stream.
5. Queue a wait for `canonical_published` on the refill stream; launch selected-lane decode/refill there; record `refill_done` on that same stream.
6. Queue a wait for `refill_done` on the page-table stream. Complete the page-table update there and record `page_table_visible` on that same stream. Alternatively, host-synchronize refill completion, perform a host page-table update, then record visibility on the chosen stream.
7. Queue a wait for `page_table_visible` on the attention stream, launch attention, and record `attention_done` on that same stream.
8. Host-synchronize `attention_done` before releasing the corresponding reader lease or allowing tile replacement.

The adapter checks that transitions are not skipped, that each event is recorded only once, and that refill/page-table/attention record calls use the same stream on which their prerequisite wait was queued. It returns CUDA errors to the caller; it does not swallow failures.

## Drain and lifetime

`drain()` synchronizes the latest recorded event, or synchronizes the furthest downstream stream that has already accepted a prerequisite wait. This also covers cancellation or an event-recording failure after downstream work was submitted but before its completion event could be recorded. The caller must successfully drain every outstanding operation before releasing pinned allocations, destroying dependent runtime state, or entering session maintenance. Event-chain destruction does not itself establish that the pinned owner or reader lease is safe to release.

A refill failure after canonical publication does not roll back canonical bytes. The caller must retry refill against the same published generation or keep the page-table mapping unavailable and fail the request safely. It must not expose a partially refilled lane.

## Explicit non-goals / limitations

- No Strata source integration or page-table/CLOCK mutation is included.
- No mapped-host-memory cache-coherency guarantee is inferred from event recording. The runtime must obey CUDA's host/device synchronization and mapped-pinned-memory visibility requirements for the actual platform and allocation mode.
- The API does not acquire/release `QuiescentCanonicalStore` reader leases automatically.
- The v1 adapter is for the eager path. Do not invoke host synchronization methods from inside CUDA Graph capture; graph-capture support needs a separate design and capture/replay tests.
- No GPU execution, race testing, performance measurement, or model-quality validation is claimed by compile/link CI.

## Validation

The CUDA workflow compiles and links the event-chain implementation with a small smoke translation unit using the CUDA 12.4.1 development container. This is a compile/link gate only; it does not run the executable or require a GPU runner.
