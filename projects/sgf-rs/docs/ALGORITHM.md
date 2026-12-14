# Algorithm roadmap

This document separates implemented behavior from hypotheses.

## Implemented

- Exact source record and provenance types.
- Bounded FIFO exact recent window.
- Append-only durable store with framing and accidental-corruption checksum.
- Deterministic lexical recall baseline.

## Not implemented

- Semantic centroid/well aggregation.
- Mass correction or attention approximation.
- Merge-cost optimization.
- Pre-RoPE aggregation or bounded positional frame.
- Surprisal/write gates.
- Semantic recall ranking.
- KV capture, restoration or runtime integration.

## Experimental hypotheses

Any future aggregator must retain a mapping from every compressed unit to source record IDs and ranges. Merge decisions must be deterministic and reversible from exact source records. Quality must be evaluated against the original attention/output baseline. No equation in this project should be described as the paper's undisclosed implementation unless directly specified in the paper.
