# KVarN CUDA pinned tile-read coordinator

Date: 2026-12-15

Status: composition adapter over the pinned-store host contract and CUDA event-chain primitive. Compile/link coverage only; no GPU execution or Strata integration claim.

## Purpose

This adapter closes the ownership gap between the canonical pinned record and asynchronous QSA refill/attention. The canonical record must remain immutable not only while attention reads its expanded resident page, but also while the selected-lane CUDA decoder is still reading the canonical KVarN bytes.

## Operation

Create one `QsaCudaTileRead` per (layer, tile, generation) operation and keep its owning `QuiescentCanonicalStore` and `SessionResources` alive longer than the adapter.

1. Initialize the adapter and record encoder completion.
2. `publish_and_acquire()` synchronizes encoder completion, calls the store's atomic `try_publish_and_begin_read()`, and records canonical publication. The returned host view, mapped device alias and move-only reader lease refer to the same committed generation.
3. Queue the canonical-publication wait on the refill stream, submit selected-lane decode, and record refill completion.
4. Queue refill completion on the page-table stream, complete the page-table update, and record page-table visibility.
5. Queue page-table visibility on the attention stream, submit attention, and record attention completion.
6. `complete_attention()` synchronizes the actual attention event before releasing the reader lease.

On failure or cancellation, `drain_and_release()` drains the furthest downstream stream that has accepted a dependency wait before releasing the lease. A refill failure does not roll back canonical publication; retry must use the same committed generation while retaining the lease, or the request must fail without exposing a partial resident lane.

## Lifetime enforcement

The adapter is non-copyable and non-movable. Its destructor terminates if it still owns a reader lease or if an initialized event chain was not explicitly drained. This deliberately prevents silent lease release while a CUDA operation might still reference pinned canonical bytes.

Both the host canonical view and the lease-validated mapped device alias are exposed only while the lease is active. The CUDA decoder must use the device alias, not the host pointer. The caller must not cache or use either pointer after the lease is released.

## Limitations

- This does not wire the adapter into Strata's QSA CLOCK resolver, page table, attention kernels, or prefill/session lifecycle.
- It does not allocate mapped-pinned memory or own the underlying store/session resources.
- CUDA event ordering does not itself guarantee mapped-host-memory cache coherence; platform-specific host/device visibility rules remain mandatory.
- CUDA Graph capture is unsupported in this eager-path version.
- Compile/link CI validates declarations, ownership constraints and linkage only. GPU event ordering, cancellation under real asynchronous execution, races, and performance remain unvalidated.
