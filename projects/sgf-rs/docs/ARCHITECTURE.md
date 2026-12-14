# Architecture and invariants

## Data flow

Ingested source records enter the bounded exact recent window. Evicted records are candidates for durable append to the orbital store. Recall reads exact records and reports their fidelity. The first implementation does not feed records into model attention.

## Invariants

1. Token ranges are non-empty half-open intervals.
2. Session IDs are non-empty, bounded and contain no control characters.
3. Recent-window record and payload-byte limits are always respected after a successful push.
4. An oversized record is rejected without changing the window.
5. The orbital store never silently truncates or repairs a malformed tail.
6. Each stored frame is versioned by the file header and checked before it is returned.
7. Approximate/summary fidelity labels remain distinct from exact source.
8. Payload-byte metrics do not claim to represent process RSS or VRAM.

## Trust boundaries

Payloads are opaque bytes. The store validates framing, UTF-8 session identifiers, ranges and checksums, but does not authenticate writers or encrypt data. Treat store files as untrusted input.
