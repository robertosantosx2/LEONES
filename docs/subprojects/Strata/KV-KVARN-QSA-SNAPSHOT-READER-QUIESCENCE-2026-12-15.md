# KVarN QSA snapshot and reader-quiescence composition

Date: 2026-12-15

## Problem

The existing host models covered snapshot serialization/transactional restore and per-tile reader leases independently. Calling a snapshot codec after checking an ordinary reader count would still have a check-then-act race: a new QSA reader could begin while the snapshot is traversing canonical records, or publication could mutate records during restore.

## Contract added

`ReaderQuiescenceModel` now supports an exclusive `MaintenanceLease`:

- Acquisition succeeds only when the global active-reader count is zero.
- While held, new QSA read leases are rejected.
- Canonical tile publication is refused without mutating the tile map.
- A second maintenance lease cannot be acquired.
- RAII releases the maintenance gate on normal return and exceptions.

The composition helpers hold this lease for the complete `SnapshotCodec::encode` or `restore_transactional` operation. Restore still decodes and validates a complete candidate before replacing the destination.

## Tests

- Readers on two independent tiles contribute to one global count.
- Snapshot and restore are rejected while either reader remains active.
- One reader release is insufficient; the final release permits maintenance.
- New reads and canonical publication are blocked while maintenance is active.
- Nested maintenance acquisition is refused.
- Successful snapshot/restore works at quiescence.
- Corrupt restore preserves the destination and releases the maintenance gate after failure.

## Runtime implications and limitations

This is a host-side synchronization contract, not evidence that Strata's GPU streams, graph replay, or pinned host/device aliases are protected by this mechanism. A runtime implementation must map the maintenance gate to the actual request/session lifetime and ensure all GPU work that can read or mutate canonical storage has drained before acquiring it. It must also prevent new work submission until save/restore completes. The gate does not replace CUDA events, stream synchronization, or the per-tile reader-generation protocol.

The lease owner must outlive all read and maintenance leases. Production ownership must therefore be tied to a session object whose destruction drains outstanding work and leases.
