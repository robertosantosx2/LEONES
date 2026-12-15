# Atomic KVarN canonical publication and reader acquisition

Date: 2026-12-15

Status: host-side pinned-store concurrency contract; no CUDA stream/event behavior is implemented here.

## Problem

The runtime must protect canonical KVarN bytes while the selected-lane CUDA refill decoder reads them. Protecting only the later attention read is insufficient: a writer replacing the same layer/tile between decoder submission and decoder completion could mutate the mapped-pinned source under an in-flight GPU read.

The existing separate calls `try_publish()` and `begin_read()` leave a gap between their mutex critical sections. A competing writer could replace the tile in that gap, so the subsequent lease might refer to a different generation than the one the caller intended to refill.

## API

`QuiescentCanonicalStore::try_publish_and_begin_read(layer, tile, record)` performs the following under one mutex acquisition:

1. Rejects publication during session maintenance or while the same tile has active readers.
2. Reserves the reader-count entry before mutating canonical storage, so allocation failure cannot occur after publication but before lease creation.
3. Publishes the complete aligned record and obtains its committed generation.
4. Installs the reader count and returns a move-only `ReadLease` together with the exact `CanonicalTileView` for that generation.

The caller holds the returned lease from before submitting any asynchronous decoder that reads the canonical record, through refill, page-table visibility and attention completion. It releases the lease only after the CUDA attention completion event has been synchronized. A failed refill may be retried against the same committed generation while retaining the lease; it must not republish or expose a partial resident lane.

Other tiles and layers remain independent. Session maintenance remains global and is refused while any lease is active.

## Failure guarantees

- Maintenance or an existing same-tile reader returns an empty optional without publishing.
- Invalid record geometry/size throws before any canonical bytes are changed; a newly reserved zero-count reader entry is removed.
- Successful publication and reader acquisition are one atomic host critical section; no competing store operation can replace the tile between them.
- The returned view and lease carry the same generation. The view's pointer remains valid only while the lease and owning pinned resources remain alive.

## Validation

The C++17 tests cover successful atomic publication, generation/view agreement, same-tile writer exclusion, unrelated-tile independence, lease release, subsequent generation replacement, maintenance refusal, and invalid-record failure without leaked reader counts.

This is still a mutex-backed host model. It does not prove GPU cache coherence, DMA completion, CUDA event ordering, thread-safe access outside this store API, or Strata runtime integration.
