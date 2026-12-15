# KVarN per-layer asynchronous runtime coordinator

Date: 2026-12-15

Status: host-only orchestration contract/model; not a CUDA runtime implementation.

## Purpose

This layer composes the pinned canonical storage and reader-quiescence contracts with the event ordering required by the audited Strata QSA path. It makes the dependency edges explicit while avoiding an unjustified ten-layer atomic-publication assumption.

Target: Qwen4-35B-A3B q4_lite, ten QSA layers, two KV heads, D=256, QSA pages of four tokens, KVarN tiles of 128 tokens. The model is intentionally independent of Strata's default Qwen3.8-Flash-Next geometry.

## Per-layer operation state machine

Each operation is keyed by (layer, tile, generation) and advances through:

encoding -> encoded -> canonical_published -> refilling -> resident_refilled -> page_table_visible -> attention_reading -> attention_done -> released

The corresponding runtime obligations are:

1. Encoder completion must be observed before canonical bytes are published.
2. Canonical publication is scoped to one layer/tile generation; replacement of a tile is blocked while any attention reader still holds that tile, while unrelated layer/tile streams can proceed independently.
3. Selected-lane refill must consume the exact published generation.
4. Page-table visibility is forbidden until refill completion.
5. Attention may begin only after page-table visibility.
6. The reader remains active until attention completion, and its operation is retired only after reader release.

The coordinator rejects skipped transitions, duplicate operation keys, invalid layer indices, premature page-table visibility, and release before attention completion.

## Layer independence versus session maintenance

Normal publication/refill/attention operations are tracked independently per layer and tile. This reflects the audited ordinary main-session path, where each layer has its own stream and its own ordered graph work.

Snapshot, restore, session swap, and teardown are different: they require a global maintenance lease. The lease is granted only when all tracked operations and attention readers have drained; while held, new operations are rejected. This is a conservative session-wide barrier, not a claim that ten layer publications are globally atomic.

## Failure and cancellation

- Encoder failure retires the operation before canonical publication; the prior canonical generation remains authoritative.
- Refill failure occurs after canonical publication: the new canonical generation remains authoritative, but its resident mapping is not exposed. The operation enters a retryable refill-failed state and may retry refill against the same generation.
- Cancellation/abort is permitted only before canonical publication. After publication, the runtime must finish or retry refill; it must not pretend the canonical commit was rolled back.
- Once attention is active, the operation cannot be aborted; the runtime must wait for actual GPU completion before releasing the reader.
- Maintenance cannot begin while any operation remains in flight, including an operation between producer stages.

## Graph and CUDA integration requirements

This model does not provide CUDA events, stream waits, memory fences, pinned-memory visibility, page-table atomics, CLOCK slot ownership, graph-capture safety, or GPU draining. It is a deterministic host contract for validating the order of API transitions.

A production adapter must map each transition to real completion evidence. Cross-stream dependencies require recorded events and waits (or an equally strong documented primitive). Stable buffers, descriptors, events, and page-table update storage must be allocated before graph capture. The actual attention completion event, not host launch return, releases the reader. Session maintenance must stop submissions and drain all relevant streams before acquiring the exclusive state transition.

The next implementation gate is a CUDA-backed adapter around the pinned SessionResources/QuiescentCanonicalStore, with delayed producer tests and real event dependencies. This model alone does not satisfy that gate.

## Validation scope

The C++17 test covers:
- independent layer progress while another layer has an active reader;
- global maintenance refusal until every in-flight operation and reader drains;
- prevention of skipped encode/refill/page-table/attention transitions and same-tile replacement while readers are active;
- encoder failure and same-generation refill retry paths;
- abort before visibility and rejection of maintenance while work is pending;
- rejection of new work during maintenance.

It does not prove thread safety or GPU ordering and is not a substitute for CUDA event/race tests.
