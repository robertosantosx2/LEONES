# KVarN / Strata upstream drift audit — 2026-12-15

Date: 2026-12-15

## Purpose

Refresh the KVarN runtime-integration assumptions against the current Strata upstream after the earlier audit pinned `Niko1221/Strata@68d642db54d4e41054f74ff09d9d173dbcaa446d`.

Current upstream `main` is `99c01cf004ee0a05b36e8a26722b5b5bb1c3888c`. The current main is a descendant of the audited revision and contains 392 commits after it (0 commits behind). This note is a scoped re-check of the QSA storage, resolver, session, graph and snapshot boundaries; it is not a full review of all 392 commits.

## Source-pinned findings at current upstream main

### 1. QSA storage contract remains mode-based

In `engine/include/strata/core/layer.hpp`, `QsaState` still defines:
- `kv_mode == 0`: all logical pages resident in VRAM;
- `kv_mode == 1`: streamed mode, authoritative K/V in host storage, selected pages resolved into VRAM slots;
- `kv_mode == 2`: MTP ring mode, with a separate modulo-mapped window and host copy for resume.

The state retains `host`, `host_cpu_base`, `host_device_base` and allocation extent fields. CPU serialization and CUDA device access must continue to use their respective address spaces; do not assume the mapped device alias is a CPU pointer.

### 2. Pinned host allocation is more nuanced than a single allocator call

In `engine/src/core/layer.cpp`, the current allocator supports both mapped `cudaHostAlloc` and mapped `cudaHostRegister` paths, with platform/WSL-specific selection and fallback. The state records the CPU base and device alias separately.

A KVarN allocator must compose with this policy or use a separately justified allocator. It must not bypass pinned-memory accounting, registration tracking, WSL limits, or the existing release path.

### 3. Ordinary QSA resolution remains same-stream resolve-then-copy

At current main, `qsa_kv_resolve()` still dispatches `kv_stream_resolve()` for `kv_mode == 1`, passing the caller's stream through.

In `engine/src/kernels/cuda/kv_stream.cu`, `kv_stream_resolve()` launches the resolve kernel and then the copy kernel on that same stream. The fast path does the equivalent resolve/copy sequence on the supplied stream. A grouped resolver also exists, but its existence is not evidence that KVarN publication or reader lifetime is protected across streams.

This provides stream FIFO ordering for work submitted to that stream. It does not provide a reader lease, cross-stream event fence, generation pin, or protection against a different stream reusing a resident slot while an earlier attention kernel is still consuming it.

### 4. Capture and replay have distinct stream lifetimes

In `engine/src/core/session.cpp`, `session_capture()` creates temporary streams to capture per-layer graphs. The capture stream is not the stream used for subsequent graph replay.

`session_replay()` launches layer graphs on the caller-supplied stream. `session_replay_full()` launches each layer's pre graph and post graph sequentially on that same stream. This confirms an ordered ordinary replay path, but it does not establish safety for other callers, concurrent sessions, prompt-prefill paths, snapshot workers, or maintenance operations.

The current source also documents that event records inside a captured body have previously been dropped in a tested capture scenario. Any KVarN event protocol must therefore identify exactly where events are recorded and prove the required dependencies under graph capture/replay; it cannot assume that inserting an event record into the captured body is sufficient.

### 5. Session release still does not establish KVarN work quiescence

At current main, `session_release()` releases deferred GDN ownership, calls `qsa_kv_host_release()`, releases owned RoPE tables and releases elastic QSA state. It does not itself drain a KVarN encoder, selected-lane refill, attention reader, or graph execution protocol.

Before a KVarN allocation can be released or unregistered, the owner/caller must prove that all graph executions and CUDA work referencing its host/device aliases have completed. The lease owner must also outlive every lease.

### 6. Snapshot format remains format-specific

The current `engine/src/core/conversation_snapshot.cpp` still derives its layout from the active QSA format flags and geometry. The existing snapshot path is not a KVarN tile format. The LEONES `ConversationKv` adapter remains a proposed host-side mapping, not proof that the upstream writer/reader accepts a KVarN format tag.

Runtime work must explicitly add format/version validation, committed extent, sink and incomplete-tail handling, complete tile records, transactional restore, resident-generation invalidation and selected-lane refill. Do not silently reinterpret KVarN records as Q4/Q8/FP16 pools.

## What the LEONES host models now cover

The research branch has merged the following contracts:
- #359: accepted-token append, atomic complete-tile publication and resident-lane generation coherence;
- #360: global reader quiescence for maintenance;
- #361: asynchronous publication ordering contract;
- #362–#364: Strata resolver/stream, prefill and snapshot lifecycle source audits;
- #365: chunked-prefill publication transaction;
- #366: snapshot/restore gated on global reader quiescence;
- #368–#369: ten-layer session lifecycle and aggregate-to-per-layer snapshot adapter;
- #370–#372: mapped-pinned resource ownership, per-layer canonical storage and tile-scoped reader leases;
- #373: per-layer asynchronous operation coordinator and global session-maintenance drain (host-only model).

The research branch subsequently merged PR #373, adding a deterministic per-layer async operation coordinator and session-wide maintenance gate. Its merge commit is `bc6b57087d51faaace573e5bd5c1feb436445ee7`. The coordinator is still host-only: it does not create CUDA events, wait across streams, prove mapped-pinned visibility, manage real CLOCK/page-table state, drain GPU work, or establish graph-capture safety. The PR #373 C++17 test validates the host transition model only. The latest merged research-branch head at the time of this audit is `bc6b57087d51faaace573e5bd5c1feb436445ee7` (PR #373).

## Integration decision

Do not begin a broad runtime port from the older audit revision. The next implementation must be based on a deliberate source pin and a clean comparison against current upstream. The existing contributor-fork `main` head (`5b855388e995d2856d4f435460d7a51555edee3a`) is not the audited current-upstream revision; no ancestry/portability claim is made here.

The first runtime milestone, if/when started, remains deliberately narrow:
1. Qwen4-35B-A3B audited geometry only: ten ordinary main-session QSA layers, two KV heads, D=256, four-token QSA pages and 128-token KVarN tiles.
2. Ordinary main-session streaming only (`kv_mode == 1`).
3. Preserve the existing QSA indexer and selected logical cell IDs.
4. Keep MTP ring (`kv_mode == 2`), Radix/CoW, shared-KV pool and unrelated formats unchanged.
5. Keep canonical KVarN tiles authoritative in host storage; decode only selected four-token lanes into existing FP16 resident pages.
6. Make canonical generation publication, lane refill, page-table visibility and attention-reader completion explicit. Use same-stream order where it is genuinely shared; use explicit event dependencies or another proven fence across streams.
7. Drain graph executions and outstanding readers before snapshot, restore, reset, cancellation, session swap, teardown or host unregistration.
8. Keep all hot-path scratch, descriptors, staging and event objects preallocated before graph capture.

## Required gates before claiming runtime support

- Re-audit all relevant call sites at the exact source pin selected for the port, including decode, prompt prefill, graph replay, non-captured execution, batch/concurrent sessions, snapshot/save/restore, cancellation and teardown.
- Implement a feature-gated runtime path without changing default KV formats or MTP behavior.
- Add CUDA tests with delayed encoder/refill/attention stages, cross-stream dependencies, concurrent readers, CLOCK eviction/reuse, failed encode/refill, restore and teardown.
- Prove graph capture/replay with stable addresses and no host allocation, pinned registration or blocking synchronization in the captured hot path.
- Validate on native hardware, then measure memory accounting, prefill/decode latency and model-quality impact against the same Q4_0 baseline.

## Explicit non-claims

This audit does not claim:
- that current upstream has KVarN runtime support;
- that current CLOCK eviction is safe across independent streams;
- that host-side reader leases fence asynchronous CUDA readers;
- that the existing session release path drains KVarN work;
- that the proposed snapshot adapter is accepted by the upstream snapshot ABI;
- CUDA Graph safety, model quality, or performance.

## Pinned references

- Current upstream main: https://github.com/Niko1221/Strata/tree/99c01cf004ee0a05b36e8a26722b5b5bb1c3888c
- QSA state and resolver declaration: https://github.com/Niko1221/Strata/blob/99c01cf004ee0a05b36e8a26722b5b5bb1c3888c/engine/include/strata/core/layer.hpp
- QSA allocation and resolver dispatch: https://github.com/Niko1221/Strata/blob/99c01cf004ee0a05b36e8a26722b5b5bb1c3888c/engine/src/core/layer.cpp
- Stream resolver: https://github.com/Niko1221/Strata/blob/99c01cf004ee0a05b36e8a26722b5b5bb1c3888c/engine/src/kernels/cuda/kv_stream.cu
- Session capture/replay/release: https://github.com/Niko1221/Strata/blob/99c01cf004ee0a05b36e8a26722b5b5bb1c3888c/engine/src/core/session.cpp
- Snapshot layout: https://github.com/Niko1221/Strata/blob/99c01cf004ee0a05b36e8a26722b5b5bb1c3888c/engine/src/core/conversation_snapshot.cpp
