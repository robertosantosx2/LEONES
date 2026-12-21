# SGF-RS Phase 1 Semantic Validation — Cross-Project Status

**Date:** 2026-12-22  
**Status:** Infrastructure integrated; real semantic evaluation is still pending pinned model embeddings and adversarial held-out data.  
**Implementation repository:** https://github.com/robertosantosx2/sgf-rs  
**Current main checkpoint:** https://github.com/robertosantosx2/sgf-rs/commit/c9b6181275429c626dde474cbe5565ef0dc2538f

## Integrated workstreams

- [PR #169 — deterministic corpus and schemas](https://github.com/robertosantosx2/sgf-rs/pull/169): merged.
- [PR #173 — native lexical and SGF vector-field adapters](https://github.com/robertosantosx2/sgf-rs/pull/173): merged.
- [PR #175 — evaluation harness and embedding artifact generator](https://github.com/robertosantosx2/sgf-rs/pull/175): merged.
- [PR #179 — full Phase 1 semantic evaluation workflow](https://github.com/robertosantosx2/sgf-rs/pull/179): merged.
- [PR #177 — metric applicability and status report](https://github.com/robertosantosx2/sgf-rs/pull/177): merged.

The common implementation point is SGF-RS main at the checkpoint above. The full CI run on the Phase 1 implementation revision passed formatting, Python corpus/harness tests, both native evaluator smoke campaigns, Clippy, workspace tests, rustdoc, and release build:
https://github.com/robertosantosx2/sgf-rs/actions/runs/50927247397

## What exists

1. Deterministic session-scoped synthetic corpus generation and versioned schemas.
2. Full-context, sliding-window, lexical RAG, and SGF lexical evaluation.
3. Native Rust batch adapter for the existing lexical scorer.
4. Native SGF vector-field adapter that consumes precomputed embeddings and preserves source provenance through well merges.
5. Exact dot-product retrieval baseline using the same embeddings.
6. Optional embedding artifact generation requiring a pinned model revision.
7. CI smoke tests and reproducible JSONL/JSON outputs.

## What has not been demonstrated

- Natural-language semantic generalization or paraphrase recall.
- Contradiction, negation, multi-hop, and stale-fact robustness at benchmark scale.
- Quality of a real embedding model on the corpus.
- SGF approximation quality under real memory pressure and meaningful field-slot sweeps.
- LLM answer quality, GPU memory savings, inference latency, throughput, or integration with TensorFold, Strata, or llm.asm.

The current CI vector smoke uses two synthetic orthogonal vectors and a field capacity that causes no merge. It validates wiring, not semantic effectiveness. The lexical smoke is also synthetic and deliberately contains lexical overlap.

## Next evidence gate

1. Use the selected initial baseline `intfloat/multilingual-e5-small` at immutable revision `614241f622f53c4eeff9890bdc4f31cfecc418b3` (384 dimensions; `passage: ` and `query: ` prefixes), and record the full preprocessing/runtime configuration. Model card: https://huggingface.co/intfloat/multilingual-e5-small.
2. Generate record and query embeddings for the complete corpus.
3. Expand the corpus with paraphrase, negation, near-duplicate entity, multi-hop, repeated, contradictory, and superseded/current fact cases.
4. Run development tuning and a frozen session-level held-out evaluation.
5. Sweep SGF field capacities and compare with exact dot-product retrieval over identical vectors.
6. Add calibrated abstention and report false positives/negatives.
7. Publish raw per-query results, aggregate metrics, model/data hashes, repeated cost measurements, and failure analysis.

**Decision:** proceed with the semantic embedding and adversarial-data campaign. Do not start live inference-engine integration or claim performance gains until this gate passes.


The metric-applicability correction in PR #177 was covered by the successful CI run for its code-equivalent predecessor PR #176 (run 50927453840); PR #177's additional delta was documentation and model-provenance recording.


## 7. Full held-out campaign is ready to dispatch

The manual [Phase 1 Semantic Evaluation workflow](https://github.com/robertosantosx2/sgf-rs/actions/workflows/phase1-semantic-evaluation.yml) is now integrated. It generates the 200-session corpus, creates embeddings with the pinned multilingual-e5-small revision, runs held-out lexical baselines, sweeps field capacities 1/4/8/16/24/32 against exact-vector retrieval, and uploads a 30-day reproducibility artifact.

The workflow has been prepared and its YAML syntax parsed successfully, but it has **not yet been dispatched**. The first full semantic held-out result therefore remains pending.
