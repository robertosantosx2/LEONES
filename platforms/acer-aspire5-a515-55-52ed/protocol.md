# Benchmark protocol

## Phase 0 — read-only inventory
Capture distribution, kernel, CPU topology, RAM, swap, storage, available disk, temperature sensors (if available), and installed runtime/benchmark commands. Inventory must be reviewed before running workloads.

## Controlled LLM comparison
- CPU-only baseline; GPU/accelerator testing is a separate suite.
- Threads: compare 1, 2, 4; do not exceed physical core count (4) for baseline runs.
- Context: 512 tokens for smoke, then 1024 and 2048 only if memory headroom permits.
- Prompt: same fixed prompt and input token count for each runtime/model comparison.
- Generation: 128 tokens for initial tests; record actual generated tokens and stop condition.
- Repetitions: smoke run once; final runs at least 3 repetitions per configuration, randomized or alternating engine order where possible.
- Report: prompt tokens/s, generation tokens/s, wall time, peak RSS, CPU utilization, temperature and throttling indicators, errors, model format/quantization, runtime version and command.
- Avoid simultaneous benchmarks. Close unnecessary applications, but do not kill user processes.

## Safety envelope
- Start with a single short run.
- Check available memory and swap before each workload.
- If available RAM falls below 1.0 GiB, swap activity becomes sustained, system responsiveness degrades, or thermal throttling occurs, stop and reassess.
- Avoid large models that cannot fit comfortably in memory with runtime overhead and KV cache.
- Never download model weights automatically from this platform's scripts.

## Storage
Use read-only capacity checks by default. No destructive benchmarks, random writes, or bulk file creation.
