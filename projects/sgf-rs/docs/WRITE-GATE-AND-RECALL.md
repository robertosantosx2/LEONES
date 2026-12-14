# Orbital write gate and recall baseline

This is an independent policy layer. It does not claim to reproduce the paper's undisclosed surprisal gate or recall scorer.

## Write gate

An upstream runtime/application supplies normalized signals:

- surprisal in [0, 1];
- novelty against existing stored content in [0, 1];
- explicit-fact flag;
- named-entity/date/identifier flag;
- sensitivity flag.

The default policy rejects sensitive candidates before scoring. Other candidates receive a weighted score with explicit-fact and named-entity bonuses. A decision returns either Store(score, reasons), SkipSensitive, or SkipBelowThreshold. All weights and thresholds are explicit configuration.

The gate does not infer privacy or importance itself. The caller must provide trustworthy signals; a production system needs a separate privacy classifier, user controls, retention and deletion semantics.

## Recall

The current scorer performs deterministic case-insensitive lexical substring matching over exact-source payloads. Results sort by descending overlap and then ascending record ID, making ties reproducible. It is intentionally not called semantic recall and does not embed text or claim semantic equivalence.

The next recall experiment should compare lexical, entity-aware, vector-similarity and hybrid ranking on a labelled query/source dataset, reporting recall@k, precision@k, false positives and p50/p95 latency.
