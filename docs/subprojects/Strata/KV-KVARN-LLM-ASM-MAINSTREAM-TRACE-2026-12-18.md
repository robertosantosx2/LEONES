# KVarN → llm.asm mainstream trace — 2026-12-18

## Decision

Follow the mainstream contribution program **Identify → Trace → Simplify → Execute**. Do not start a KVarN runtime implementation or a second scheduler/paged-KV implementation yet.

Parallel work is useful for independent audits, not for parallel runtime branches at this stage:

1. Trace the existing llm.asm KV allocator, page ownership and scheduler ABI.
2. Trace the existing payload/attention consumers and determine whether an encoded representation can be consumed without changing scheduler ownership.
3. Trace persistence and restore boundaries, distinguishing in-memory prefix sharing from durable snapshots.

These audits converge on this decision record. Only a demonstrated missing contract or reproducible defect should become a focused PR.

## Mainstream source trace

Repository: [alesha-pro/llm.asm](https://github.com/alesha-pro/llm.asm), default branch `main`.

### Existing paging and scheduling

- [PR #70](https://github.com/alesha-pro/llm.asm/pull/70) introduced the shared on-demand paged KV pool for bare-metal chat sessions. Its documented page size is 32 tokens.
- [Issue #101](https://github.com/alesha-pro/llm.asm/issues/101) recorded long-context CPU locality/performance costs associated with that layout.
- [PR #107](https://github.com/alesha-pro/llm.asm/pull/107) fixed the reported locality/performance regression with head-major Linux mapping and explicit prefetching. It is not a KVarN contribution.
- [PR #419](https://github.com/alesha-pro/llm.asm/pull/419) added demand-backed K/V virtual memory in 1 MiB increments for the Qwen4 route. It does not implement per-sequence page eviction.
- [PR #421](https://github.com/alesha-pro/llm.asm/pull/421) is the open Qwen4 two-slot consumer of the scheduler; it is not merged at this check and must be treated as a dependency proposal, not current mainline runtime behavior.
- The current [scheduler README](https://github.com/alesha-pro/llm.asm/blob/main/00-engine/runtime/scheduler/README.md) describes a fixed physical page pool, reference counts, COW, radix prefix sharing, slot admission, round-robin prefill/decode planning, cancellation and stale-completion rejection.
- The scheduler maps **16 logical tokens per physical page**. This differs from Strata QSA's 4-token pages and must not be silently conflated.

The scheduler is present as a reusable subsystem in `main`, but its Qwen4 continuous-batching consumer is not yet merged. [PR #421](https://github.com/alesha-pro/llm.asm/pull/421) is currently open, not merged, and reports `mergeable=false`; it wires the scheduler into a two-slot Qwen4 route and depends on demand-backed KV from #419. Its tests and GPU evidence are claims in that PR description, not independently reproduced in this trace. Therefore distinguish **scheduler implementation in main** from **Qwen4 serving integration proposed in #421**.

### Scheduler payload boundary

The current [scheduler ABI](https://github.com/alesha-pro/llm.asm/blob/main/00-engine/runtime/scheduler/scheduler_abi.inc) exposes:

- `sb_create(blocks, slots, max_tokens, kv_bytes_per_token, cache_nodes)`;
- `sb_kv(A, slot, pos)`, returning a borrowed read-only payload pointer;
- `sb_extend` / `sb_complete`, accepting caller-provided payload bytes;
- clone, truncate, prefix publish/match, admission, planning, release and speculative verification.

The scheduler source stores a caller-selected opaque per-token stride and copies/zeros those bytes. The ABI does not define a codec descriptor, tensor geometry, quantization metadata, decode operation or format-version negotiation. This is a potential representation boundary, not evidence that the scheduler itself needs replacement.

### Persistence boundary

The scheduler ABI has no durable KV snapshot/save/restore operation. It provides in-memory prefix sharing and sequence mutation. Other repository state-save/restore symbols must not be mistaken for a persistent compressed-KV snapshot contract. A separate source trace is required before proposing persistence changes.

### KVarN status in mainstream

A current repository search for KVarN code and open KVarN PRs returned no matches. This means no KVarN integration was found in the searched mainstream repository state; it does not prove that no private or unindexed work exists.

## Reconciled external and local evidence

- Strata fork KVarN PRs #14–#20 are host contracts, CPU codec/reference and workflow/golden infrastructure, not a production CLOCK/QSA KVarN backend.
- Strata fork [PR #21](https://github.com/robertosantosx2/Strata/pull/21) was merged on 2026-12-18 as [commit 233b611](https://github.com/robertosantosx2/Strata/commit/233b611d0a2e757189110037e4805095702c5367). It records the external Strata/Nefon comparison and the mainstream-alignment decision.
- The Huawei pinned golden evidence remains a codec reference at D=256/G=128; it does not prove compatibility with a different record geometry or with llm.asm runtime consumers.
- Anbeeld/Strata #10071 and Nefon remain external implementation references, not llm.asm dependencies and not evidence of llm.asm compatibility.

## Candidate workstreams and gates

| Workstream | Trace target | Gate before implementation |
|---|---|---|
| Representation/codec | `kv_bytes_per_token`, `sb_kv`, actual attention consumers and model geometry | Specify versioned payload descriptor, exact strides/metadata, decode ownership and a pinned golden comparison |
| Residency/scheduling | 16-token scheduler pages, pool refs, COW, prefix radix, stale completion/version rules | Demonstrate a concrete incompatibility or missing lifecycle guarantee; do not port Strata CLOCK/QSA |
| Persistence | Existing conversation/session save paths and any durable snapshot format | Identify a real durable-KV owner and transaction boundary; prove prefix/partial-tile restore requirements |

Keep representation, residency/scheduling and persistence separate. Share lifecycle contracts—ownership, lease/pin, generation, fence/event, cancellation, drain, transactional publish, rollback and accounting—rather than duplicating their implementations.

## Open work and non-actions

- [llm.asm PR #313](https://github.com/alesha-pro/llm.asm/pull/313) remains an open draft with a stale base and `mergeable=false` at this check. It concerns batched prefill, not KVarN; leave it untouched in this KVarN pass.
- [llm.asm PR #421](https://github.com/alesha-pro/llm.asm/pull/421) remains open with `mergeable=false` at this check. It is the relevant scheduler-to-Qwen4 consumer proposal; do not assume its integration is already part of `main`.
- [llm.asm PR #411](https://github.com/alesha-pro/llm.asm/pull/411) is closed and is not a KVarN dependency. Do not infer its merge state from a non-null merge SHA alone.
- No upstream issue, comment, PR, review request or maintainer notification was created by this trace.
- No local worktree, build, benchmark or MSI validation was performed.

## Next execution gate

Complete the consumer trace for `sb_kv` and the payload stride across each relevant backend, then compare the real consumer requirements with the pinned Huawei KVarN codec. If the existing consumer can support an encoded representation through a small adapter, prepare one isolated representation-only proposal. If not, record the exact blocker and ask for maintainer direction before changing the scheduler or persistence ABI.

## Evidence links

- [llm.asm scheduler README](https://github.com/alesha-pro/llm.asm/blob/main/00-engine/runtime/scheduler/README.md)
- [llm.asm scheduler ABI](https://github.com/alesha-pro/llm.asm/blob/main/00-engine/runtime/scheduler/scheduler_abi.inc)
- [llm.asm scheduler implementation](https://github.com/alesha-pro/llm.asm/blob/main/00-engine/runtime/scheduler/scheduler.asm)
- [llm.asm PR #70](https://github.com/alesha-pro/llm.asm/pull/70)
- [llm.asm PR #107](https://github.com/alesha-pro/llm.asm/pull/107)
- [llm.asm PR #419](https://github.com/alesha-pro/llm.asm/pull/419)
- [Strata KVarN landscape PR #21](https://github.com/robertosantosx2/Strata/pull/21)
