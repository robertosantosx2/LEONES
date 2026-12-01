# LEONES Test Platform — Acer Aspire 5 A515-55-52ED

**Platform ID:** `acer-aspire5-a515-55-52ed`  
**Status:** profile created; local hardware/software inventory and benchmark validation pending.

## Verified baseline (provided chassis label and configuration)
- Manufacturer: Acer
- Model: Aspire 5 A515-55-52ED
- Manufacturing date: 2020-08-23
- CPU: Intel Core i5-1035G1 (10th-generation Ice Lake, 4 cores / 8 threads)
- Memory: 8 GB DDR4 (factory configuration; actual usable and current configuration to be measured)
- Storage: 512 GB NVMe SSD (factory configuration; actual capacity/free space to be measured)
- Display: 15.6-inch FHD 1920x1080
- Keyboard: Spanish layout
- Sales year: 2020

**Privacy:** chassis serial number and SNID are deliberately excluded from repository documentation. Keep identifiers in local-only records if needed.

## Purpose
Create a reproducible, lightweight baseline for LLM/runtime, CPU, memory, storage, and thermal testing on this laptop. Actual OS, kernel, CPU frequency policy, RAM/swap, SSD, thermals, and runtime availability must be captured on the test machine rather than assumed.

## Test principles
- Inventory first; do not install packages or alter system configuration during initial audit.
- CPU-only tests are the default unless an accelerator is explicitly detected and separately characterized.
- Match workload, prompt/input, output length, context, thread count, runtime version, and repetition count across comparisons.
- Preserve system responsiveness: use low priority (nice/ionice where supported), conservative memory caps, and short initial runs.
- Store results locally; only upload anonymized summaries and never hardware serial/SNID, usernames, home paths, IPs, or tokens.
- No destructive storage tests, filesystem benchmarks that write large volumes, or stress tests that exceed thermal/memory limits.

## Directory
- `profile.json`: factory baseline and measurement placeholders.
- `protocol.md`: controlled benchmark protocol.
- `scripts/inventory.sh`: read-only inventory.
- `scripts/run-smoke.sh`: safe preliminary smoke test framework (no model download).

## Start
Run inventory script and review its output before selecting tests. A measured baseline is not yet available.
