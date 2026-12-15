# KVarN QSA session lifecycle composition audit — 2026-12-15

## Status

This is a host-contract integration audit, not a runtime implementation. It deliberately does not claim that ten QSA layers publish atomically or that the current snapshot adapter and snapshot codec serialize the same record scope.

## Executive finding

The existing reference components describe two different tile scopes:

| Component | Tile payload scope | Bytes per complete tile |
|---|---:|---:|
| `kvarn_qsa_lifecycle.hpp` | one QSA layer, two KV heads | 65,536 B |
| `kvarn_strata_snapshot_adapter.hpp` | one ConversationKv part-set, two KV heads | 65,536 B |
| `kvarn_qsa_snapshot.hpp` default geometry | ten QSA layers, two KV heads per layer | 655,360 B |

The snapshot codec explicitly computes `record_bytes_per_tile = aligned_record_bytes_per_head × kv_heads × qsa_layers`. Its default is 32,768 × 2 × 10 = 655,360 bytes. The Strata adapter computes `packed_bytes = tile_count × heads × 32,768`, with no QSA-layer multiplier. The adapter therefore models a per-layer part-set unless a caller supplies a pre-aggregated representation contrary to its documented layout. These formats must not be composed by simply copying adapter `k` into one codec tile.

This is a real contract boundary, not a cosmetic difference. A 10× mismatch can cause truncated snapshots, rejected restores, or an accidental change in the interpretation of the existing five-part envelope.

## Accepted geometry

For the Qwen4-35B-A3B q4_lite target:

- 10 full-attention/QSA layers;
- 2 KV heads per layer;
- D=256, K4/V2, G=128;
- 32 QSA pages per KVarN tile (QSA page size 4);
- 32,768 B per head/tile;
- 65,536 B per layer/tile;
- 655,360 B per aggregate model tile across all ten layers;
- 20,480 FP16 bytes per token across K+V, two heads and ten layers.

The aggregate snapshot codec geometry is internally consistent with these values. The per-layer lifecycle and ConversationKv adapter are also internally consistent at their stated scope. The missing piece is an explicit, tested boundary between them.

## Publication semantics: do not invent cross-layer atomicity

The chunked-prefill model treats one accepted input chunk as a transaction for its own model state. The per-layer lifecycle model encodes complete tiles and prepares a canonical-map swap transactionally within that model. Neither proves that Strata's ten per-layer CUDA streams can commit one global ten-layer tile atomically.

The runtime audit only established same-stream ordering for the ordinary captured main-session route. It did not establish a ten-stream commit barrier for prefill, concurrent sessions, cancellation, snapshots or maintenance.

Therefore the reference integration must distinguish:

1. **Per-layer publication:** each layer has its own canonical tile generation and resident-page generations.
2. **Session accepted extent:** one logical token extent shared by the session, advanced only after the runtime has accepted the token/chunk according to its actual cross-layer completion contract.
3. **Snapshot eligibility:** capture is allowed only after all ten layers have reached the same committed token extent, all relevant producer/refill/attention work is drained, and global reader quiescence is held.
4. **Snapshot aggregation:** a model-level tile is serialized in a documented stable layer order, with exactly one 65,536-byte record from each layer.

A host model may test the desired barrier protocol, but it must label it as a proposed contract. It cannot retroactively prove the current Strata runtime already provides it.

## Required integrated host-model invariants

The next implementation should compose existing models without collapsing their ownership boundaries:

- Draft/speculative tokens are invisible to accepted staging until accepted; rejection leaves every layer and session extent unchanged.
- Accepted chunks may cross any number of 128-token boundaries. All layer encodes for each newly completed tile are validated before the proposed session commit advances.
- Each layer retains an independent canonical generation. A tile is snapshot-eligible only when all ten layer records exist for the same logical tile and their per-layer committed extents agree.
- Resident QSA pages are layer-scoped and generation-scoped. Publication invalidates the corresponding layer's old lanes; refill decodes the selected four-token lane from that layer's canonical record.
- A reader lease identifies both layer and tile. Global maintenance requires zero readers across every layer and blocks new readers/publications while capture/restore runs.
- Snapshot codec records are assembled as `[tile][layer in ascending QSA-layer order][kv_head][32 KiB head record]`, 655,360 bytes per model tile.
- The ConversationKv adapter remains a separate envelope boundary. Its current 65,536-byte tile stride is per-layer. A session-level adapter must either aggregate ten layer payloads explicitly or define ten per-layer part-sets; it must not silently reinterpret the current `k` part.
- Prefix restore inside a published tile must invoke the canonical KVarN decoder for each affected layer and assemble FP16 tail bytes in the same layer order. Complete tiles may be retained as packed records only when all ten layer records are present.
- Restore invalidates every layer's resident QSA lanes. No pre-restore resident generation may remain readable.

## Transaction boundary and failure behavior

The reference should model the session coordinator as a prepare/commit protocol:

1. Stage accepted tokens and derive the set of newly completed logical tile IDs.
2. Invoke the per-layer encoder for all required layer/tile pairs without publishing any result.
3. Validate every record length (65,536 B per layer/tile), tile identity, and layer identity.
4. Build candidate per-layer canonical state and candidate aggregate snapshot state.
5. Commit the session accepted extent and per-layer canonical generations only after all preparation succeeds in the host model.
6. Invalidate resident lanes for exactly the published layer/tile pairs.
7. On any failure before commit, preserve the prior accepted extent, pending draft state, tails, all canonical records/generations, and all resident lanes; permit deterministic retry.

This is a host-level desired transaction. Runtime implementation must replace this with a concrete event/fence protocol and must not assume a CPU mutex or a global synchronous commit is suitable for CUDA Graph replay.

## Snapshot/restore maintenance

The global maintenance lease from `kvarn_qsa_reader_quiescence.hpp` is suitable as a host contract gate. It is not a GPU drain. A production snapshot/restore must additionally stop new work submission for the session, wait for every relevant compute/copy stream and asynchronous D2H transfer, and hold the maintenance interval until the complete aggregate state has been captured or restored. Restore must be transactional across all ten layer stores and the outer ConversationKv/session metadata.

## Integration requirements

The integrated host model adds a session coordinator over ten independent layer states and verifies:

- accepted and rejected speculative input;
- chunk partitions such as 127+1, 64+64, 129+127, and multi-tile chunks;
- injected failure in a late layer leaves every layer and session extent unchanged;
- per-layer generations may differ only where the model explicitly permits it; snapshot eligibility rejects mixed extents or missing layers;
- aggregate tile byte order and exact 655,360-byte stride;
- layer-scoped resident invalidation/refill and global reader accounting;
- snapshot capture blocked by any reader in any layer;
- restore blocked by readers and atomically invalidating all resident layers after successful commit;
- prefix restore at 127/128/129/255/256/257 tokens, with per-layer decode for partial packed tiles;
- corrupted aggregate snapshots leave every layer and the session extent unchanged.

The implementation follow-up below records the host-model coverage and GCC/Clang CI result. The runtime and ABI non-claims below remain in force.

## Implementation follow-up

The host-only ten-layer composition model is now implemented in
`research/experiments/strata-kvarn-k4v2-20261214/reference/kvarn_qsa_session_lifecycle.hpp`
with CTest coverage in `kvarn_qsa_session_lifecycle_test.cpp` and target
`kvarn_qsa_session_lifecycle`.

The model prepares all affected layer/tile records before committing any of
them, uses independent per-layer generations and resident-page maps, tracks
global read leases, gates snapshot/restore with exclusive maintenance, and
serializes aggregate records in [tile][layer] order. Prefix restore requires
per-layer decoding when the requested boundary cuts through a packed tile.
The late-layer failure test verifies rollback across all ten layers and retry.

This model's accepted-token extent begins after the fixed 128-token FP16 sink; sink storage remains separately owned. It is a deterministic single-threaded host state machine, not a thread-safe synchronization primitive. This implementation is still a proposed host contract. It does not establish
a corresponding ten-stream CUDA commit primitive in Strata. The per-layer
ConversationKv adapter remains a separate 65,536-byte-per-layer format
boundary; this model's aggregate 655,360-byte tile is not wired into the
existing adapter ABI.

## Explicit non-claims

This audit does not establish Strata runtime compatibility, ten-stream atomic publication, actual CUDA event ordering, pinned-host allocation lifetime, graph-capture safety, actual ConversationKv ABI compatibility, concurrent GPU reader quiescence, MTP/DFlash integration, Radix CoW integration, model quality or performance.

## Strata ConversationKv vector scope — pinned-source confirmation

The pinned source at `Niko1221/Strata@68d642db54d4e41054f74ff09d9d173dbcaa446d`
resolves the adapter boundary: `SavedConversation::kv` is a
`std::vector<ConversationKv>` containing the main QSA layers followed by the
optional draft layer. The snapshot API documents `conversation_snapshot_sources`
as producing one K/V source per QSA layer and then the draft. Therefore the
existing five-part adapter is correctly a **per-layer** envelope; the outer
session owns ten such entries for the Qwen4 target, not one ten-layer packed
`ConversationKv`.

The missing bridge is the ordering conversion:
- Aggregate KVarN snapshot: `[tile][layer][KV head][32 KiB/head]`.
- Each Strata `ConversationKv::k`: `[tile][KV head][32 KiB/head]` for one layer.
- Each `ConversationKv::v`: that layer's FP16 sink followed by its FP16 tail.
- `k_scale` and `v_scale` remain empty; `pooled` remains per-layer indexer data.

The follow-up adapter `kvarn_strata_session_snapshot_adapter.hpp` now exports
and imports exactly ten per-layer five-part records, transposing the aggregate
tile/layer order without changing any record bytes. It adds the fixed 128-token
FP16 sink to the post-sink coordinator extent and accepts sink/indexer payloads
from their existing per-layer owners. Prefix restore delegates to the existing
per-layer prefix adapter, with a layer-aware decoder, and commits the ten-layer
destination only after every layer succeeds.

This confirms the intended composition boundary; it does not claim that the
reserved LEONES format tag or any KVarN byte layout is already accepted by
upstream Strata. The optional draft/MTP entry remains excluded from the initial
Qwen4 main-session target.
