# SGF-RS — Immediate Execution Plan for Phases 1 and 2

**Date:** 2026-12-22  
**Status:** READY TO EXECUTE — plan and acceptance gates only; no experiments are claimed as run.  
**Owner:** LEONES SGF research line  
**Implementation:** https://github.com/robertosantosx2/sgf-rs  
**Parent reports:** [English report](INFORME-SGF-RS-ENGINE-OPPORTUNITIES-2026-12-22-EN.md) · [Spanish report](INFORME-SGF-RS-OPORTUNIDADES-MOTORES-2026-12-22.md)

## 1. Objective

Execute two evidence-producing phases before implementing engine adapters:

- **Phase 1 — Semantic retrieval validation:** determine whether SGF-RS preserves and retrieves useful historical information accurately, with explicit provenance and bounded cost.
- **Phase 2 — Joint memory simulator:** quantify how semantic retrieval could interact with exact KV residency, KV compression, attention-read reduction, and engine memory budgets.

The phases must establish whether SGF adds measurable value over full-context, sliding-window, and conventional RAG baselines. This plan alone does not authorize runtime integration into TensorFold, Strata, or llm.asm.

## 2. Non-negotiable invariants

1. Preserve original source records; never destroy the only source while consolidating.
2. Distinguish EXACT_SOURCE, EXACT_KV, APPROX_RECONSTRUCTED, and SEMANTIC_SUMMARY.
3. Never describe a semantic centroid or summary as an exact KV page or snapshot.
4. Every retrieved item carries source/session/segment identity, offsets where applicable, schema version, and a reason/score.
5. Unknown, incomplete, corrupt, or ambiguous records fail closed.
6. The engine remains the sole authority for physical KV allocation, compatibility, residency, synchronization, and reclamation.
7. Separate simulated results from hardware measurements and reported external results.
8. Pin commits, datasets, tokenizer/model revisions, configuration, seeds, and harness versions.
9. Keep the baseline path available as a fallback.
10. No performance or quality claim without reproducible evidence.

## 3. Phase 1 — semantic retrieval validation

### 3.1 Research questions

- Does SGF retrieve facts separated by long stretches of irrelevant context?
- Does it preserve one-off facts, exact identifiers, dates, numbers, and user decisions?
- Does it handle repeated, superseded, and contradictory facts without returning stale information as current?
- Can it abstain when the answer is absent?
- What context, storage, ingestion work, and latency does recall require?
- Does retrieving original source segments improve correctness over semantic summaries alone?

### 3.2 Dataset design

Create a deterministic synthetic corpus first, then add a small, licence-cleared public long-context corpus if suitable. Keep their results separate.

Each synthetic conversation must include:
- Stable session and message IDs.
- Ordered messages and token/character offsets.
- Ground-truth facts with source spans.
- Fact classes: unique, repeated, numeric, named entity, temporal, relational, multi-hop, revised, contradictory, and deliberately absent.
- Distractor passages and configurable distances between fact and query.
- Exact, paraphrased, multi-hop, stale-answer-trap, and unanswerable queries.
- Deterministic seed and machine-readable manifest.

Start with at least 200 conversations and 1,000 queries; scale only after the harness is stable. Split by conversation/session, not individual query, to prevent leakage. Add adversarial cases for negation, near-duplicate entities, changed dates, and corrections.

### 3.3 Baselines and experimental arms

| Arm | Memory strategy | Purpose |
|---|---|---|
| A | Full original context | Quality/recall reference; upper-bound context cost |
| B | Fixed sliding window | Simple bounded-memory baseline |
| C | Conventional RAG over original chunks | Retrieval baseline |
| D | SGF-RS semantic representation only | Isolate SGF representation |
| E | SGF-RS + original-source segment retrieval | Test provenance-backed rehydration |
| F | SGF-RS + recency/version conflict policy | Test updates and contradictory facts |

Keep chunking, tokenizer, query set, and budgets identical where applicable. Record any unavoidable configuration differences.

### 3.4 Metrics

**Retrieval**
- Recall@1, @3, @5, @10.
- Precision@k and MRR.
- Exact Match for literal facts and identifiers.
- Token/span F1 for source-span recovery.
- Multi-hop completeness: fraction of required supporting facts retrieved.
- Abstention precision/recall on unanswerable queries.
- Stale-fact rate and contradiction-resolution accuracy.
- Provenance validity: fraction of returned facts with a resolvable source span.

**Cost**
- Ingest and consolidation latency (p50/p95).
- Recall latency (p50/p95).
- Bytes on disk per source token and per retained fact.
- Resident bytes for index/field separately from process RSS.
- Original-source bytes, index bytes, temporary/scratch bytes, and cache bytes separately.
- Tokens reintroduced into model context.
- CPU time and peak RSS where available.

**Answer quality (secondary)**
- Exact answer accuracy on synthetic ground truth.
- Supported-answer rate: each answer claim has a retrieved supporting span.
- Unsupported assertion rate.
- Abstention correctness.
- Model-based grading only as a secondary metric with fixed grader/model/version and sampled human review; it must not replace deterministic ground truth.

### 3.5 Test protocol

1. Pin SGF-RS commit, toolchain, dataset manifest, seed, and configuration.
2. Generate corpus and query manifests deterministically.
3. Verify source-span ground truth before running retrieval.
4. Run all arms on development data; tune only there.
5. Freeze configurations and run the held-out split.
6. Repeat at least three times for latency/cost, randomizing arm order where possible.
7. Export per-query JSONL, aggregate CSV, run metadata, logs, and checksums.
8. Re-run a small golden subset after every code change.
9. Publish failures, missing outputs, timeouts, and abstentions—not just successful examples.

### 3.6 Phase 1 acceptance gates

Initial gates; calibrate on development data and freeze before held-out evaluation:

- **Integrity:** 100% of returned source references resolve; no silent source loss.
- **Determinism:** same commit/config/seed produces identical retrieval IDs and ranking, except declared nondeterministic components.
- **Exact facts:** SGF plus source retrieval must be non-inferior to RAG on exact identifiers/numbers within a predeclared 2 percentage-point margin.
- **Long-distance recall:** report recall@5 by distance bucket; no aggregate-only pass.
- **Contradictions:** report stale-fact rate and ensure it is not worse than the declared baseline.
- **Abstention:** unanswerable queries must not become confident fabricated recall.
- **Cost:** report complete storage and runtime cost; set no speedup target before baseline costs exist.
- **Quality:** if SGF loses important facts or provenance, do not advance to engine integration even if memory is smaller.

A phase passes only when the held-out report and raw artifacts are available and independently reproducible.

## 4. Phase 2 — joint memory simulator

### 4.1 Purpose

Build a deterministic simulator exploring semantic relevance alongside exact KV residency without pretending to execute GPU kernels or measure physical hardware. It consumes Phase 1 traces and synthetic workload traces. It models policy choices and costs, not model attention numerics.

### 4.2 Entities

- **Session:** owner, workload class, arrival time, active/parked state.
- **Semantic record:** source identity, relevance score, recency, confidence, fidelity class, bytes, retrieval cost.
- **KV block:** opaque engine-owned identity, size, compatibility key, resident tier, pin/reference state, in-flight transfer state.
- **Memory tier:** VRAM, pinned RAM, pageable RAM, SSD/object store; capacity and bandwidth/latency assumptions.
- **Policy event:** admit, retrieve, promote, demote, pin, unpin, evict, restore, invalidate.
- **Query:** required semantic facts, eligible exact prefixes/blocks, token budget, latency budget.

SGF may recommend candidates. Only the simulated engine policy decides KV compatibility, pinning, transfer, and reclamation.

### 4.3 Policies to compare

1. Full exact KV residency, where capacity permits.
2. LRU/LFU or a simple recency baseline.
3. Fixed sliding window.
4. Semantic retrieval without KV reuse.
5. Semantic retrieval plus exact KV reuse when compatibility is true.
6. Semantic retrieval plus CoRE/APP-style residency/eviction.
7. Semantic retrieval plus KVarN representation-size model.
8. Semantic retrieval plus QSA read-traffic model.
9. Combined SGF + CoRE/APP + KVarN + QSA, only as a compositional hypothesis.

Each component must be independently switchable. Do not attribute a combined gain to SGF alone.

### 4.4 Workloads

- Single long-running conversation with sparse historical queries.
- Repeated queries over the same session.
- Many concurrent sessions with skewed access.
- Burst arrivals and memory pressure.
- Frequent updates and contradictory facts.
- Mixed short and long contexts.
- Cold restart with persistent semantic store.
- Transfer/restore delays and failed/incomplete transfers.
- Adversarial semantic false positives and false negatives.

Replay Phase 1 query traces so retrieval decisions are grounded in observed recall behaviour.

### 4.5 Cost model

For each event, record:
- Semantic lookup and source-fetch cost.
- Context tokens reintroduced and associated prefill-work proxy.
- KV bytes resident by tier.
- Promotion/demotion bytes and estimated transfer time.
- Exact-KV reuse hit/miss and invalidation reason.
- Eviction count, refaults, and reloads.
- Queueing delay and per-session latency.
- Memory-capacity violations and failed admissions.

Use explicit parameters for bandwidth, fixed transfer overhead, storage latency, page size, compression ratio, and CPU lookup cost. Label every parameter as measured, sourced, or assumed. Run sensitivity sweeps; never present assumed bandwidth as device measurements.

### 4.6 Simulator metrics

- Peak and time-weighted VRAM/RAM/storage occupancy.
- Exact KV resident hit rate and reuse rate.
- Semantic recall hit rate, false-positive rate, and false-negative rate.
- Bytes transferred and estimated transfer time.
- Evictions, refaults, and repeated-prefill-work proxy.
- p50/p95/p99 simulated query latency.
- Per-session fairness and starvation.
- Capacity violations and correctness/invariant violations.
- Total cost decomposed by SGF, KV policy, compression, and attention-read assumptions.

### 4.7 Simulator invariants

- No block may be reused when its compatibility key mismatches.
- Pinned or in-flight blocks cannot be evicted/reclaimed.
- A transfer is not complete until its completion event is observed.
- Recycled slot IDs carry a generation to prevent ABA ambiguity.
- A semantic hit does not imply a KV hit.
- Missing event history requires reconciliation from authoritative state, not guesswork.
- Simulated time and estimated latency are labelled simulated.
- Every run is deterministic from trace, configuration, and seed.

### 4.8 Phase 2 acceptance gates

- Deterministic replay and repeatable output hashes.
- Unit tests for capacity, pinning, transfer lifecycle, slot reuse/generation, invalidation, and concurrent sessions.
- Cross-check a hand-computed scenario against simulator output.
- Sensitivity analysis for uncertain cost parameters.
- Ablations isolate SGF, CoRE/APP, KVarN, and QSA contributions.
- Report wins and regressions; no aggregate score may hide correctness failures.
- Publish trace schema, simulator source, configuration, results, and reproduction instructions.

## 5. Immediate execution backlog

### Work package A — Freeze protocol and schemas
- Create versioned JSON/JSONL schemas for corpus, queries, source spans, retrieval results, run metadata, and simulator events.
- Define stable IDs and fidelity enums.
- Pin a baseline SGF-RS commit.
- Add a research phase-1 harness without changing the engine-facing API.

**Exit:** schema validation and deterministic fixture generation pass.

### Work package B — Build corpus and baseline harness
- Generate the synthetic corpus and held-out split.
- Implement full-context, sliding-window, and RAG baselines.
- Add per-query result capture and metric aggregation.

**Exit:** golden baseline results and artifact checksums exist.

### Work package C — Integrate SGF-RS into the evaluation harness
- Add adapters for semantic-only and semantic-plus-source recall.
- Record rank, provenance, fidelity, bytes, and latency.
- Add contradiction/version and abstention cases.

**Exit:** all arms run on the same held-out queries.

### Work package D — Phase 1 evaluation
- Run repeated development and held-out campaigns.
- Inspect false negatives, false positives, and stale results.
- Freeze a report and raw artifacts.

**Exit:** Phase 1 acceptance review; proceed only if gates pass.

### Work package E — Simulator core
- Define trace/event schema and tier/cost model.
- Implement deterministic event replay and policies 1–5.
- Add invariant tests and a hand-computed reference scenario.

**Exit:** simulator correctness gate passes.

### Work package F — Combined policy experiments
- Add CoRE/APP, KVarN, and QSA as independent modelled dimensions.
- Run ablations and sensitivity sweeps.
- Publish policy comparisons and identify the first engine integration target.

**Exit:** Phase 2 report with explicit assumptions and no physical-performance claims.

## 6. Suggested repository layout

    research/
      sgf-phase1/
        schemas/
        corpus/
          manifests/
          generated/
        baselines/
        harness/
        results/
          raw/
          aggregate/
        reports/
      sgf-phase2/
        schemas/
        simulator/
        workloads/
        configs/
        results/
          raw/
          aggregate/
        reports/

Large raw outputs should be uploaded as versioned GitHub artifacts/releases or a dedicated evidence repository; keep concise manifests, hashes, summaries, and reproduction commands in LEONES. Do not commit generated model data or large unlicensed corpora.

## 7. Immediate stop/go decisions

**Proceed immediately with:** schemas, deterministic synthetic corpus, baseline harness, SGF adapter, and simulator specification.

**Do not proceed yet with:** TensorFold/Strata/llm.asm runtime patches, GPU kernels, direct KV manipulation, irreversible source compaction, or claims of memory/latency improvement.

**Phase 1 GO:** integrity, provenance, held-out retrieval, contradiction, abstention, and cost reports meet the frozen gates.

**Phase 2 GO:** simulator invariants and deterministic replay pass; ablations show which combinations merit real-engine work.

**Engine integration GO:** only after both phases provide evidence and target-engine maintainers agree on the observer/adapter boundary.

## 8. Required deliverables

1. Versioned schemas and deterministic corpus generator.
2. Held-out dataset manifest and ground-truth source spans.
3. Baseline harness and SGF adapters.
4. Per-query JSONL and aggregate CSV/JSON.
5. Phase 1 report with failure analysis.
6. Deterministic simulator and unit tests.
7. Workload traces, cost assumptions, and sensitivity sweeps.
8. Phase 2 report and ablation tables.
9. Decision record: proceed, revise, or stop before engine integration.

**Final rule:** a green test suite validates code behaviour within its tests; it does not establish semantic effectiveness. A simulator can compare policy hypotheses; it does not establish physical GPU performance. Only a controlled engine run can establish actual memory, latency, and throughput effects.


## 9. Execution checkpoint — 2026-12-22

Phase 1 infrastructure has been implemented and merged into [SGF-RS main](https://github.com/robertosantosx2/sgf-rs/commit/207839a58c5ab44cd198bfc5c483229c22f9d999) through [PR #169](https://github.com/robertosantosx2/sgf-rs/pull/169), [PR #173](https://github.com/robertosantosx2/sgf-rs/pull/173), and [PR #175](https://github.com/robertosantosx2/sgf-rs/pull/175).

The integrated work includes deterministic corpus generation, schemas, full-context/sliding-window/lexical baselines, native lexical and SGF vector-field adapters, external embedding artifact generation, exact-vector comparison, and CI smoke tests.

This is an infrastructure milestone, not completion of semantic validation. The CI vector smoke uses synthetic vectors with no centroid merges; the lexical smoke uses lexical-overlap synthetic queries. Real pinned-model embeddings, adversarial corpus expansion, held-out evaluation, slot-capacity sweeps, and calibrated abstention remain required.

See [Phase 1 Semantic Validation Status](PHASE1-SEMANTIC-VALIDATION-STATUS-2026-12-22.md) for the exact evidence and stop/go boundary.


## 10. Full Phase 1 campaign — ready to dispatch

The [Phase 1 Semantic Evaluation workflow](https://github.com/robertosantosx2/sgf-rs/actions/workflows/phase1-semantic-evaluation.yml) is integrated in SGF-RS. Its defaults generate 200 synthetic sessions, use the pinned multilingual-e5-small revision, run held-out lexical baselines, and compare the SGF vector field with exact dot-product retrieval at capacities 1, 4, 8, 16, 24 and 32. It uploads reproducible artifacts.

This workflow has not yet been run. The next execution action is to open the linked GitHub Actions page and select **Run workflow**. The resulting artifact must be reviewed before accepting Phase 1.
