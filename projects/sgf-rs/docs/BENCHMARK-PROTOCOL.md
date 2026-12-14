# Benchmark protocol

Do not report performance claims from unit tests. Every benchmark report must record commit SHA, toolchain, OS, CPU, RAM, GPU, build profile, dataset checksum, input sizes and command line.

Report separately:
- exact recent-window payload bytes;
- store file bytes and record count;
- process RSS and GPU allocation when measured by an external harness;
- append/read latency p50 and p95;
- cold reopen/validation time;
- recall precision/recall and answer quality when a semantic dataset exists.

Compare identical input streams and retention policies. Never compare the payload-only window metric with total process memory. No long-context or model-quality claim is supported by this scaffold.
