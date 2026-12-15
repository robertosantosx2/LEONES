# KVarN QSA chunked-prefill transaction model

Date: 2026-12-15

## Scope

This host-only model closes a gap in the earlier token-wise append model: Strata prompt prefill submits chunks, and a chunk can end inside a 128-token KVarN tile or span several tile boundaries. The model is deliberately independent of CUDA, QSA page tables, pinned storage, stream events, and the production encoder.

## Contract

- Each `append_chunk()` represents one already-accepted prefill chunk. Speculative/rejected tokens remain the responsibility of the existing `AppendTransactionModel` and are not passed here.
- The model concatenates the previous incomplete tail with the new accepted chunk.
- Every newly completed 128-token tile is encoded in monotonically increasing tile-ID order.
- All encoders for the chunk must succeed before the model commits the new accepted extent, tile count, or incomplete tail.
- If allocation or any encoder invocation throws, the prior committed extent, published tile count, and tail remain unchanged. The caller can retry the same chunk.
- The remaining 0–127 tokens are retained as the incomplete tail. In the runtime contract this tail must remain FP16 staging and must not be exposed as a compressed KVarN tile.

## Coverage

The C++17 test covers 127/128/129-token chunks, 64+64, 127+1, 129+127, multi-chunk partitions crossing multiple boundaries, a single 400-token chunk, and injected failure on the second encoder invocation of a multi-tile chunk followed by an exact retry.

## Limitations and next integration boundary

This is a deterministic host contract, not evidence that Strata's current prefill path implements atomic KVarN publication. It does not model cancellation after GPU work has been queued, async encode completion, resident-lane refill, reader quiescence, snapshot serialization, or rollback of external encoder side effects. A production adapter must ensure encoders are side-effect-free until commit (or write into private candidate buffers), then publish all canonical tile records as one transaction and preserve stream/event ordering.
