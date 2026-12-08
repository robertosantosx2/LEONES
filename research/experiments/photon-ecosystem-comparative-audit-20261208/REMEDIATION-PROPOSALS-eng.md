# Photon ecosystem remediation proposals — 2026-12-08

This document turns the static findings from the LEONES comparative audit into concrete, testable remediation specifications. It does not claim that upstream repositories were modified or that any tests were executed.

## 1. RelayKV — composite identity for fixed-budget KV blocks

Repository: https://github.com/rinsakamo/relay-kv  
Inspected source: [relaykv/fixed_budget_block_selection.py](https://github.com/rinsakamo/relay-kv/blob/main/relaykv/fixed_budget_block_selection.py)  
Regression tests: [tests/test_relaykv_fixed_budget_block_selection.py](https://github.com/rinsakamo/relay-kv/blob/main/tests/test_relaykv_fixed_budget_block_selection.py)

### Confirmed code-level defect

`RelayKVBlockCandidate` contains `block_id`, `layer_id`, and `kv_head_group`. However, the selection implementation uses `set[int]` keyed only by `block_id`, filters candidates using only `candidate.block_id`, and emits selected, overflow, and rejected integer IDs. The input contract does not establish that `block_id` is globally unique across all layers and KV-head groups.

Therefore, if IDs are local to a layer or KV-head group, two distinct candidates can collide, causing one to be excluded from a subsequent selection class. The same flattened identity also makes the output ambiguous.

### Required correction

1. Introduce a canonical immutable identity, e.g. `BlockKey = tuple[int | None, int | None, int]`, with the documented order `(layer_id, kv_head_group, block_id)`.
2. Replace all selection, deduplication, overflow, and rejection maps and sets with this key. This includes recent, anchor, and retrieved filters; `selected_ids`; overflow-reason tracking; rejected candidates; and duplicate detection.
3. Include the composite key in JSON summaries. Retain a legacy `block_id` view only when it is unambiguous; otherwise expose a schema version and composite fields instead of silently flattening the identity.
4. Define an explicit compatibility rule for missing `layer_id` or `kv_head_group`. Reject mixed identity modes unless the caller opts into a documented legacy single-layer mode.
5. Keep this strictly as a dry-run planner; do not imply that it materializes or moves live KV pages.

### Required regression tests

- Same `block_id`, different `layer_id`: both candidates remain independently selectable.
- Same `block_id` and `layer_id`, different `kv_head_group`: both remain independently selectable.
- Same composite key repeated: deterministic duplicate handling with an explicit diagnostic.
- Selected, overflow, and rejected composite keys are disjoint; accounting covers the input candidates.
- Existing single-layer legacy tests retain their documented behavior.
- JSON round-trip preserves composite identity without lossy conversion.

Suggested focused test command from the upstream devlog: `python -m pytest -q tests/test_relaykv_fixed_budget_block_selection.py`. Not executed as part of this audit.

## 2. KV-Cache-Quantization-Benchmark — isolate encode and decode timing

Repository: https://github.com/Minato-Hayakawa/KV-Cache-Quantization-Benchmark  
Inspected source: [core_cpp/bench_main.cpp](https://github.com/Minato-Hayakawa/KV-Cache-Quantization-Benchmark/blob/main/core_cpp/bench_main.cpp)

### Confirmed benchmark defect

The interval labelled Decode iterates over the original vectors, calls `compress_fn` again, and then calls `decompress_fn`. Therefore, the reported Dec Time measures encode + decode, not isolated decompression. The precision calculations happen later, but the timing protocol itself is invalid for a decode-only column.

### Required correction

1. Build and retain a compressed record for every input vector before starting the decode timer. Each record must include the payload and all required scale/metadata.
2. Warm up encode and decode independently.
3. Time encode over the source vectors; time decode over the precomputed compressed records only.
4. Repeat independent rounds and report the median and dispersion (at least p10/p90); keep quality metrics outside the timed regions.
5. Add a test double/counter asserting that the decode loop performs zero calls to `compress`.
6. Report physical payload bytes and metadata bytes separately. Nominal bit width is not a measured storage ratio.

### RoPE-aware build gate

The current `core_cpp/include` listing contains `rope_tq.hpp` but no implementation source for `RoPEAwareTurboQuant`; `bench_main.cpp` instantiates the class and calls its methods. The header alone does not provide definitions. Unless an implementation is supplied outside the listed tree by the build system, this path is expected to fail at link time.

Before treating the row as a supported benchmark:

- Implement and compile the constructor, `compress`, `decompress`, and RoPE transform.
- Add round-trip tests at position zero and nonzero positions, including inverse-RoPE consistency.
- Ensure the clean CMake target links the benchmark executable.

If implementation is out of scope, remove or disable the row and label it unavailable rather than shipping a declaration-only algorithm.

### Scope boundary

Even after these corrections, this remains a quantizer microbenchmark. It does not demonstrate KV-cache memory savings in a live inference engine, fused-attention speedup, or decode acceleration.

## 3. Publication and validation status

- Static inspection only; no local clone, compile, CMake, pytest, model download, or MSI execution was performed for this remediation proposal.
- Attempts to create issues in the two upstream repositories were rejected by GitHub with HTTP 403 (the integration lacks permission to create issues). No upstream issue or PR was created.
- The next authorized route is to submit these proposals from an account or fork with write access, or ask upstream maintainers to enable issue/PR contributions.
- MSI validation remains gated. For RelayKV, the first validation should be the focused CPU pytest file above. For kvq-bench, first establish a clean CMake build and decode-counter test. Neither requires model weights or GPU access.
