# SGF-RS: Current Capabilities, Opportunities, and Remaining Work

**Date:** 2026-12-22  
**Classification:** RESEARCH / ARCHITECTURE REVIEW. Integration benefits described below are hypotheses, not measured results.  
**Reference implementation:** https://github.com/robertosantosx2/sgf-rs  
**Source paper:** Curtis Siemens, *Fixed Memory, Long Context: Semantic Gravity Fields for Unmodified Language Models*, arXiv:2612.17084 (2026-12-10).

## 1. Executive summary

SGF-RS is an experimental Rust prototype exploring bounded semantic memory for language models. Its central idea is to preserve a compact representation of relevant context through semantic fields or attraction wells (semantic wells), built from representations and weighted centroids. The goal is to avoid keeping the entire history in the active context while retaining the ability to retrieve historical information when a query needs it.

SGF-RS has not demonstrated that it can replace an inference engine's native KV memory. A compact semantic representation may preserve useful meaning, but it does not guarantee exact reconstruction of the original KV tensors or reproduce the model's original attention computation.

The main opportunity is to add a semantic-memory layer above existing KV mechanisms: SGF decides which historical information is worth retrieving; the engine retains authority over exact KV, pages, buffers, transfers, synchronization, and reclamation.

## 2. What SGF-RS achieves today

- Provides a Rust research implementation with separation between semantic-field logic, storage, and retrieval.
- Explores context representation through semantic wells and weighted centroids.
- Establishes an experimental foundation for bounded historical memory and selective recall.
- Makes it possible to compare approximate semantic memory with techniques that preserve exact KV blocks.
- Includes documentation covering attribution, limitations, and architectural boundaries.

### Known technical validation

The repository revision [a3dab5668bbffb67adb6a96a8621464f13bdc4f9](https://github.com/robertosantosx2/sgf-rs/commit/a3dab5668bbffb67adb6a96a8621464f13bdc4f9) passed:

- cargo fmt --all -- --check
- cargo clippy --workspace --all-targets -- -D warnings
- cargo test --workspace --locked: 252 tests, 0 failures.
- cargo doc --workspace --no-deps
- cargo build --workspace --release --locked
- Final clean-working-tree gate.

This establishes the technical consistency of that revision within those commands. It does not establish GPU inference, retrieval quality, VRAM reduction, latency, or throughput. It is not a reproduction of the paper's results.

## 3. Separate memory layers

| Layer | Contents | Purpose |
|---|---|---|
| Active memory | Exact KV for the running context | Immediate attention and generation |
| Cold KV memory | Exact KV blocks outside VRAM | Restore computational state when compatible |
| SGF semantic memory | Representations, relationships, relevance, and source references | Find useful knowledge without keeping the full history active |

SGF centroids are not exact KV pages. Orbital Memory records are not KV snapshots either. KVarN changes KV representation; QSA reduces attention read traffic; CoRE/APP manages residency and eviction of exact blocks. TensorFold, Strata, and llm.asm must remain the owners of physical allocation, synchronization, transfer, and reclamation.

## 4. Opportunities by inference engine

### 4.1 llm.asm

**Opportunity:** introduce an external semantic-memory controller, decoupled from the native core.

Potential uses:
1. Semantically select historical fragments before prefill.
2. Plan retrieval from parked conversations and sessions.
3. Prioritize information to retain or reconstruct in the active context.
4. Coordinate with the page scheduler and multi-tier memory.
5. Avoid injecting entire histories when only a small fraction is relevant.

**Expected improvement, not yet measured:** fewer irrelevant prefill tokens, less recomputation in recurring sessions, and better use of constrained memory.

**Constraint:** do not introduce Rust, CUDA Runtime, or unrelated dependencies into the NASM/SASS core. SGF should run as an auxiliary service or external component through a small, versioned, cost-bounded contract.

### 4.2 Strata

**Opportunity:** add long-term semantic memory alongside its KV management, streaming, residency, and checkpoint persistence.

Potential uses:
1. Retrieve relevant fragments from parked conversations.
2. Protect important facts, decisions, and dependencies before context compaction.
3. Associate semantic results with exact KV block references when a verifiable mapping exists.
4. Share semantic knowledge across sessions with explicit isolation.
5. Prefetch likely-needed information before it becomes a bottleneck.

**Expected improvement, not yet measured:** better continuity across sessions, less repeated prefill, and less loss of useful information during compaction.

The exact cache preserves reusable computational states; SGF finds which content may be useful. These structures must remain separate. The engine must validate model, positions, layout, recurrent state, masks, and all other relevant conditions before reusing KV.

### 4.3 TensorFold

**Opportunity:** extend reuse beyond identical prefixes toward semantically related historical information, without confusing semantic similarity with KV compatibility.

Potential uses:
1. Persistent semantic memory across sessions.
2. Select candidate prefixes and segments that TensorFold can validate through its own mechanisms.
3. Build a smaller context before prefill.
4. Prioritize sessions, documents, and knowledge for persistent storage.
5. Coordinate budgets for active context, exact cache, and semantic memory.

**Expected improvement, not yet measured:** better continuity across sessions and less repeated prefill work. The adapter should remain optional and must not make SGF a required engine dependency.

### 4.4 Other engines

The pattern can be applied to engines such as llama.cpp, vLLM, and SGLang:
1. SGF maintains a persistent semantic index.
2. The engine queries it before building the context.
3. SGF returns references, scores, provenance, and a retrieval budget.
4. The engine retrieves original content and builds its normal context.
5. The engine decides which KV to retain, quantize, page, or evict.

Portability requires a common interface and engine-specific adapters; it does not require sharing internal KV implementations.

## 5. Potential improvements and their conditions

| Area | Potential improvement | Required condition |
|---|---|---|
| Prefill | Fewer irrelevant historical tokens | Accurate retrieval and shorter context |
| GPU memory | Indirectly less active KV | Less context admitted |
| RAM/storage | Better-prioritized persistence | Bounded index, consolidation, and retention |
| Long sessions | Better continuity | Reliable, traceable recall |
| Concurrent agents | Less duplicated historical knowledge | Shared index with isolation |
| Compaction | Less loss of important facts | Detection of facts, decisions, and dependencies |
| Latency | Less total work | SGF cost lower than the work avoided |
| Quality | Better access to relevant information | Accurate recall and evaluation against full context |

SGF does not automatically shrink the KV of an already-running conversation. Indirect memory reduction requires excluding irrelevant context, selectively retrieving history, consolidating information, and reusing exact KV only when the engine certifies compatibility.

## 6. Combining SGF with the KV research portfolio

| Component | Responsibility |
|---|---|
| SGF | Semantic relevance and knowledge retrieval |
| CoRE/APP | Residency and eviction of exact KV blocks |
| KVarN | Compressed KV representation |
| QSA | Reduced attention read traffic |
| TensorFold | Engine pages, budgets, and storage |
| Strata | Scheduling, residency, streaming, and sessions |
| llm.asm | Native allocation, paging, and resource control |

These combinations are hypotheses requiring compatibility tests. SGF may select a conversation; CoRE/APP may manage its resident blocks; KVarN may change their representation; QSA may reduce reads. Their formats, positions, indices, and policies must not be assumed interchangeable.

## 7. Target architecture

    Applications / agents / conversations
                     |
                     v
            SGF semantic memory layer
            - semantic index and wells
            - source records and provenance
            - retrieval and consolidation
            - explicit retention / forgetting
                     |
           versioned adapter contract
              /          |          \
             v           v           v
          llm.asm      Strata     TensorFold
             \           |           /
              v          v          v
       Engine-owned physical memory
       exact KV / compressed KV / pages /
       RAM / VRAM / storage / synchronization

A conceptual API could expose store, retrieve, consolidate, forget, explain, and estimate. Every result should include provenance and a fidelity state: exact source, exact KV, approximate reconstruction, or semantic summary.

## 8. Remaining phases

| Phase | Work | Required outcome |
|---|---|---|
| 0. Foundations | Contracts, documentation, and boundaries | Consolidated foundation |
| 1. Semantic validation | Precision, recall, information loss, stability | Evidence that retrieval is useful |
| 2. Benchmark and simulator | Memory and joint-policy comparisons | Quantified cost/benefit |
| 3. Common API | Engine-independent contract | Versioned interface |
| 4. Extended simulator | Budgets, sessions, retrieval, and eviction | Comparable policies |
| 5. First adapter | Integration with a real engine | Functional inference |
| 6. Additional adapters | TensorFold and llm.asm | Demonstrated portability |
| 7. Joint optimization | SGF plus KV techniques | Measurable improvements |
| 8. Production evaluation | Concurrency, failures, long-duration runs | Reproducible stability evidence |

### Phase 1 — Semantic validation

Build a long-conversation corpus containing unique facts, repetitions, contradictions, changing decisions, dependencies between distant facts, and unanswerable queries. Compare:
1. Full context.
2. Conventional RAG.
3. SGF-RS.
4. SGF-RS with original-segment retrieval.

Measure recall@k, precision@k, MRR, exact match, F1, provenance, false positives/negatives, reintroduced tokens, ingestion cost, and retrieval latency. Evaluate answer quality separately from retrieval quality.

### Phase 2 — Joint memory simulator

Model RAM/VRAM budgets, transfer costs, retrieval rates, KV reuse, concurrent sessions, residency policies, and selection errors. Compare baselines: full KV, sliding window, RAG, SGF, and combinations of SGF + CoRE/APP, KVarN, and QSA. Simulator outputs must be labelled simulated, never hardware-measured.

## 9. Recommended integration order

1. Demonstrate semantic retrieval and fidelity in SGF-RS.
2. Build the benchmark and simulator before changing engine kernels or formats.
3. Define a common contract that is read-only with respect to KV.
4. Test the first adapter in Strata.
5. Bring the contract to TensorFold.
6. Integrate with llm.asm through an auxiliary service, without contaminating its native core.

## 10. Success criterion

SGF-RS should only be promoted as an inference technology if a reproducible protocol demonstrates that it improves total cost or retrieval quality against relevant baselines. GPU-memory reduction must be measured in the real engine; it must not be inferred from the size of the semantic index.

**Conclusion:** SGF-RS could evolve into a common layer that decides which historical knowledge deserves to return to the active context. It is neither another KV-compression format nor a replacement for engine allocators: it is a semantic-memory policy that must coexist with native physical-memory management.

## References

- Paper: https://arxiv.org/abs/2612.17084
- SGF-RS: https://github.com/robertosantosx2/sgf-rs
- llm.asm: https://github.com/robertosantosx2/llm.asm
- Strata upstream: https://github.com/Niko1221/Strata
- TensorFold: https://github.com/ashhart/TensorFold
- TensorFold observer discussion: https://github.com/ashhart/TensorFold/issues/11092
- Strata observer discussion: https://github.com/Niko1221/Strata/issues/10592

---
**Evidence boundary:** SGF-RS technical validation at the cited revision does not establish semantic quality, model integration, GPU-memory savings, latency, throughput, or benchmark superiority.
