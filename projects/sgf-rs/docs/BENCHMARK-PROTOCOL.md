# Benchmark protocol

The `sgf-bench` crate provides a small exact full-attention reference for synthetic vectors and error metrics for comparing approximate outputs. It is a correctness harness, not a model inference benchmark.

Every report must record commit SHA, toolchain, OS, CPU, RAM, GPU, build profile, dataset checksum, input sizes and command line.

## Vector-level algorithm evaluation

- Generate deterministic query/key/value vectors with fixed seeds.
- Compute full uncompressed softmax attention with `full_attention`.
- Compute the field approximation using the same inputs.
- Report maximum absolute error and mean squared output error.
- Sweep resident slot budgets, key/value dimensions, key dispersion and merge weights.
- Include identical-key controls, where log-mass correction should recover exact multiplicity behavior.
- Include heterogeneous-key cases, where approximation error is expected and must be characterized.
- Verify mass and provenance conservation after repeated merges.
- Report error distributions and worst cases, not only mean error.

## Memory and persistence evaluation

Report separately:
- exact recent-window payload bytes;
- resident field vector bytes and metadata bytes;
- store file bytes and record count;
- process RSS and GPU allocation when measured by an external harness;
- append/read latency p50 and p95;
- cold reopen/validation time;
- recall precision/recall and answer quality when a semantic dataset exists.

Compare identical input streams and retention policies. Never compare the payload-only window metric with total process memory. No long-context or model-quality claim is supported by synthetic vector tests.

## Model-level evaluation (future gate)

Use the same model weights, tokenizer, prompts, positions, masks and hardware for:
1. full native KV;
2. sliding-window baseline;
3. external text retrieval baseline;
4. SGF-RS adapter.

Report per-layer/per-head layout, RoPE policy, GQA/MQA behavior, hybrid attention coverage, peak RAM/VRAM, TTFT, prefill/decode, recall latency, exact-match retrieval and answer quality. Synthetic vector parity does not establish model-level equivalence.
