# KVarN / Strata runtime ordering audit

Date: 2026-12-15  
Audited upstream source: `Niko1221/Strata@68d642db54d4e41054f74ff09d9d173dbcaa446d`  
Scope: ordinary CUDA QSA main-session path (`kv_mode == 1`), its graph execution, host backing storage, residency resolver, and snapshot/session lifetime. This is a source audit, not a runtime proof.

## Executive result

The existing QSA implementation provides a useful same-stream ordering foundation, but it does **not** provide the cross-stream publication and reader-quiescence contract required by KVarN. KVarN runtime integration must therefore remain blocked on an explicit ownership/event protocol and must not treat the current CLOCK resolver as concurrency-safe for asynchronous tile publication.

The viable initial integration remains:
- ordinary main-session QSA only (`kv_mode == 1`);
- keep the existing QSA indexer and its selected logical cell IDs unchanged;
- retain 128-token KVarN canonical tiles in authoritative host storage;
- retain the first 128 sink tokens and incomplete trailing tile in FP16 staging;
- refill each selected 4-token QSA page by decoding its lanes from the containing 128-token tile;
- keep the current MTP ring format and Radix/CoW path out of scope.

## Findings

### 1. Resolver and attention ordering

In `engine/src/core/layer.cpp`, `qsa_kv_resolve()` is a thin mode-1 dispatch to `kv_stream_resolve()`. The decode path calls it after QSA selection and before the attention kernel. Both receive the same `stream` argument.

In `engine/src/kernels/cuda/kv_stream.cu`, `kv_stream_resolve()` enqueues:
1. `resolve_kernel`, which marks hits, claims misses, performs CLOCK victim selection, and updates slot ownership and the logical page table;
2. `copy_kernel`, which copies the selected page runs from authoritative host storage into VRAM slots.

Both launches use the supplied CUDA stream. The following attention launch on that stream is therefore ordered after the resolver and refill by stream FIFO. This is the current safety mechanism; it is not an event-based cross-stream protocol.

The resolver's CLOCK implementation has no reader lease, reader count, or per-slot generation check. It assumes the map and its attention consumer are sequenced by the caller. A separate stream that can evict/reuse a slot while an earlier attention kernel is still reading it would need an explicit wait/quiescence protocol. Do not infer safety for that case from the existing same-stream path.

### 2. Copy granularity is incompatible with KVarN canonical storage

`runs_of()` in `kv_stream.cu` constructs byte runs using `page_size * n_head_kv` rows. The resolver copies one complete logical QSA page for every miss and assumes the host arrays and device slot arrays have identical format and page granularity.

For the target geometry, QSA pages contain 4 tokens while KVarN records contain 128 tokens per head. The existing `copy_kernel` cannot copy the KVarN record directly into a QSA slot. A dedicated selected-lane refill kernel/path must:
- map logical cell ID -> 4-token QSA page -> 128-token KVarN tile and lane range;
- read the canonical record and its metadata from the authoritative host allocation;
- decode only the selected 4-token lanes into the resident FP16 K/V page representation;
- publish the page-table mapping only when the refill has completed and the new contents are visible to attention.

The indexer and its ascending, unique selected cell IDs remain independent of KVarN encoding.

### 3. Host backing storage and pointer model

`QsaState` explicitly distinguishes `host_cpu_base` from `host_device_base`; they are not assumed to be the same address. During streamed-state initialization, `qsa_state_init()` allocates the authoritative KV copy through `kv_host_alloc()`, obtains a device alias with `cudaHostGetDevicePointer()`, and carves the typed `KvHostPools` from that device-visible alias. The CPU base, device base, and allocation byte count are retained on the state.

This establishes that the current streamed KV store is pinned/device-mapped host memory, with device kernels accessing the device alias. KVarN metadata and packed records must preserve this dual-address distinction; CPU snapshot/serialization code must use the CPU mapping, while CUDA kernels must use the device alias. Any replacement allocator must keep the allocation alive until all GPU users have completed.

The state initializer also allocates fixed-address mapped pinned staging for per-token step and position uploads. The header explains that graph replay captures these source addresses and that pageable or temporary host buffers are invalid for this use.

### 4. Graph capture constraints

`CapturedGraph::begin/end/launch` in `engine/src/core/graph.cpp` captures the layer body on the registry's stream and replays it on that stream. The QSA resolver kernels are designed to be capturable and are launched into that same stream.

The layer source documents a concrete capture pitfall: an event record inside a captured body was found to be silently dropped in one prior experiment; a device kernel writing mapped pinned memory was used instead for that particular host-visible signal. This does not mean all CUDA events are unusable: `CapturedGraph::launch()` records its completion event after graph launch, outside the captured body. But a KVarN design must validate exactly where each event is recorded and must not assume a captured event record supplies an ordering edge.

The current resolver path itself uses no host-side allocation or synchronization during resolve/refill; its scratch/map arrays are preallocated in `QsaState`. A KVarN graph path should preserve this property: preallocate encoder scratch, tile descriptors, lane-refill worklists, generation state, and any event objects before capture. Host callbacks, dynamic allocation, and blocking synchronization must not enter the captured decode path.

### 5. Append and tile publication

The current QSA append kernels write both the resident page (when mapped) and the authoritative host copy in the current page-oriented format. That model cannot be carried over directly because KVarN cannot produce a normalized 128-token record from an arbitrary single-token append.

The KVarN append contract remains:
- write accepted tokens to FP16 tail staging;
- do not encode or publish a partial 128-token tile;
- encode only a complete committed tile;
- validate the complete record before changing canonical generation/extent;
- make any affected resident QSA lanes coherent with the newly published canonical record, or invalidate them for refill;
- prevent attention from observing a mixture of generations.

Speculative MTP/DFlash accepted/rejected tokens must be resolved before they enter the committed KVarN tile extent. The current QSA same-stream ordering alone does not establish that transactional boundary.

### 6. Snapshot, restore, and teardown

`conversation_snapshot.cpp` treats the host pools as authoritative for streamed states and separately refreshes residency after restore. Its layout and validation logic are format-specific (FP16, INT8, Q4_0, hybrid); KVarN requires its own format tag, tile extent, metadata, sink, and FP16 tail representation. The existing five-part snapshot envelope can be retained only through the already-designed adapter contract, not by pretending KVarN records are one of the existing pool formats.

`session_release()` in `engine/src/core/session.cpp` releases deferred GDN ownership and unregisters owned RoPE tables; it does not itself drain a KVarN encoder/refill/attention protocol. The session allocation owner and callers must therefore guarantee GPU work is complete before freeing the arena or unpinning the host KV allocation. The existing lazy-host release path is explicitly invoked by session initialization rollback and MTP teardown; KVarN must audit every corresponding normal teardown, failed-init, restore, swap, and cancellation path before implementation.

Snapshot restore currently resets the streaming map and refreshes residency before attention consumes restored contents. KVarN restore must similarly commit a fully validated candidate canonical store, reset/invalidate stale resident generations, refill selected lanes, and only then allow attention to resume.

## Required KVarN happens-before protocol

The previously documented chain remains the minimum contract:

`encode_done -> canonical_publish -> selected_lane_refill -> page_table_visible -> attention_read -> attention_done -> release_reader`

Additional requirements from this audit:
- A tile generation must be immutable while any attention reader holds a lease to its resident lanes.
- CLOCK eviction/reuse must not overwrite a slot until every reader of its prior generation has completed.
- The page-table mapping must not become visible before lane refill completion.
- A failed encode/refill must leave the previous canonical generation intact and must not expose partially updated mappings.
- Stream/event dependencies must be explicit whenever producer and consumer streams differ.
- Graph replay must use stable preallocated addresses and a graph-capture-safe publication mechanism.
- Teardown, reset, snapshot, prefix restore, and cancellation must drain or fence all relevant work before releasing storage.

### 7. Main-session stream topology traced through capture and replay

A follow-up call-site trace in `engine/src/core/session.cpp` narrows the ordinary main-session path:

- `session_capture()` creates a temporary CUDA stream for each layer capture. `block_layer_pre()` receives that stream, and its call to `qsa_layer()` passes the same stream through QSA append, selection, `qsa_kv_resolve()`, and attention. The capture stream is destroyed after the graph is instantiated; it is not the stream used for subsequent graph replay.
- `session_replay()` launches each layer graph in order on the caller-supplied stream.
- `session_replay_full()` launches `pre[l]` and then `post[l]` on that same caller-supplied stream; the source explicitly relies on that order.
- `session_loop()` also uses the caller-supplied stream for graph replay and for the handoff copy of the CPU expert-pool result. The host pool overlap is a CPU/GPU handoff around the layer's router seam, not a second QSA attention stream.

Therefore, for the ordinary captured main-session route audited here, QSA append -> selection -> resolve/refill -> attention is serialized inside one captured graph and replayed on one caller stream. This is stronger evidence than merely observing that individual kernels accept a stream argument. It closes the stream-topology question for this specific path, but it does not cover every caller, prompt-prefill path, concurrent session, snapshot worker, or maintenance operation.

The MTP drafter is a separate state with a separate ring format. Its optional dual-stream fork/join uses explicit event dependencies for parts of its input projection path; that is not evidence that the main-session KVarN canonical publisher or QSA CLOCK resolver already has cross-stream reader protection.

## Implementation gates

Do not begin production Strata runtime integration until all of these are addressed:

1. **Stream topology:** identify the actual append, graph, refill, attention, and maintenance streams for every supported execution path; document which paths share one stream and which require event edges.
2. **Reader quiescence:** integrate generation-scoped reader leases or an equivalent event-fenced slot lifetime with CLOCK eviction and slot reuse.
3. **Atomic publication:** define the canonical-record and page-table commit point, including rollback on encode/refill failure.
4. **Graph capture:** prove the complete encode/resolve/refill sequence is capture-safe with stable allocations and no forbidden host synchronization.
5. **Lifetime:** cover session teardown, failed initialization, reset, snapshot/save, restore/prefix restore, swap, and cancellation.
6. **Validation:** add CUDA tests for concurrent readers vs publication/eviction, cross-stream event ordering, graph replay, restore, and failure injection; host models alone are insufficient.

## Audited source references

All references below are pinned to `68d642db54d4e41054f74ff09d9d173dbcaa446d`:

- [`engine/include/strata/core/layer.hpp`](https://github.com/Niko1221/Strata/blob/68d642db54d4e41054f74ff09d9d173dbcaa446d/engine/include/strata/core/layer.hpp) — `QsaState`, dual host pointers, fixed-address staging, KV mode contract.
- [`engine/src/core/layer.cpp`](https://github.com/Niko1221/Strata/blob/68d642db54d4e41054f74ff09d9d173dbcaa446d/engine/src/core/layer.cpp) — `kv_plan`, `qsa_state_init`, pinned host allocation, `qsa_kv_resolve`, append and attention ordering.
- [`engine/src/kernels/cuda/kv_stream.cu`](https://github.com/Niko1221/Strata/blob/68d642db54d4e41054f74ff09d9d173dbcaa446d/engine/src/kernels/cuda/kv_stream.cu) — page-granular `runs_of`, CLOCK resolver, page-table update, refill copy.
- [`engine/src/core/graph.cpp`](https://github.com/Niko1221/Strata/blob/68d642db54d4e41054f74ff09d9d173dbcaa446d/engine/src/core/graph.cpp) — capture/replay stream, completion event, graph lifetime.
- [`engine/src/core/conversation_snapshot.cpp`](https://github.com/Niko1221/Strata/blob/68d642db54d4e41054f74ff09d9d173dbcaa446d/engine/src/core/conversation_snapshot.cpp) — format-aware snapshot pools and residency refresh.
- [`engine/src/core/session.cpp`](https://github.com/Niko1221/Strata/blob/68d642db54d4e41054f74ff09d9d173dbcaa446d/engine/src/core/session.cpp) — session state allocation, rollback and release.
- [`engine/src/core/mtp.cpp`](https://github.com/Niko1221/Strata/blob/68d642db54d4e41054f74ff09d9d173dbcaa446d/engine/src/core/mtp.cpp) — separate draft ring and dual-stream event usage.

## Explicit non-claims

This audit does not establish:
- that Strata currently supports concurrent KVarN readers and publishers;
- that current CLOCK eviction is safe across independent streams;
- that KVarN encode/refill can be captured in a production graph;
- that snapshot or session teardown currently drains KVarN work;
- numerical CUDA parity, model quality, or performance of a Strata-integrated KVarN implementation.

It is a source-level integration contract and a gate for the next implementation phase.
