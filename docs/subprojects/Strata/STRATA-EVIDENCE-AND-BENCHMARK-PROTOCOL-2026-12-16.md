# Strata — evidence and benchmark protocol

**Date:** 2026-12-16  
**Applies to:** KVarN, QSA/KV tiering, Adaptive DMA, GGUF ColdStore, WYN, Qwen4Exp Oracle, managed trunk, MTP and Inkling experiments.  
**Purpose:** make every technical claim traceable to an immutable source revision and a reproducible run.

## 1. Evidence states

Use these labels independently; do not infer one from another.

| State | Meaning | Minimum evidence |
|---|---|---|
| SOURCE-AUDITED | Source and interfaces inspected | Repository, exact commit, paths and findings |
| CONTRACT-DEFINED | Ownership/lifetime/format/error contract specified | Versioned contract and boundary cases |
| BUILT | Compilation completed | Exact command, preset/toolchain, commit, exit status |
| UNIT-TESTED | Deterministic tests passed | Test names/counts, command, logs, commit |
| RUNTIME-SMOKE | Real runtime path executed | Hardware/backend, command, exit status, route counters |
| SEMANTICALLY-VALIDATED | Output is correct for declared task | Prompt/input, expected result, output, exact model/artifact |
| BENCHMARKED | Controlled performance measurement | Paired baseline, repeated runs, raw results and statistics |
| QUALITY-EVALUATED | Quality impact measured | Declared dataset/tasks, baseline, metric and methodology |
| CI-PASS | Required repository CI passed | Workflow/run/job URLs and commit SHA |
| UPSTREAM-ACCEPTED | Maintainer merged the change | Upstream PR URL and merge commit |

A documentation review is not a build. A build is not a runtime test. A runtime smoke test is not a quality evaluation or benchmark. A PR being open is not upstream acceptance.

## 2. Required run manifest

Every run used as evidence must record the following fields. If a field does not apply, write null and explain why; do not silently omit material context.

```yaml
schema: strata-evidence-v1
run_id: "<unique stable identifier>"
date_utc: "<ISO-8601>"
lane: "<KVarN|Adaptive-DMA|WYN|Oracle|ColdStore|KV-tiering|MTP|Inkling>"
purpose: "<single claim this run tests>"

source:
  repository: "<owner/repo>"
  branch: "<branch>"
  commit: "<full SHA>"
  base_repository: "<owner/repo>"
  base_commit: "<full SHA>"
  pull_request: "<URL or null>"
  dirty_tree: false

feature:
  flags: ["<all relevant feature flags>"]
  kv_format: "<fp16|int8|fp8|q4_0|k8v4|kvarn-k4v2|none>"
  kv_mode: "<resident|streamed|ring|none>"
  expert_source: "<resident|experts.bin|GGUF-mmap|GGUF-adapter|none>"
  routing_mode: "<default|WYN|other>"
  speculative_mode: "<none|MTP|DFlash2|UBTree|other>"

model:
  name: "<exact model/checkpoint>"
  quantization: "<exact quantization>"
  files:
    - path_or_artifact_id: "<name>"
      sha256: "<full SHA-256>"
  tokenizer_or_adapter_sha256: "<full SHA-256 or null>"

workload:
  prompt_id: "<stable ID; do not publish secrets>"
  prompt_sha256: "<hash>"
  prompt_tokens: 0
  context_tokens: 0
  generated_tokens: 0
  batch_size: 1
  concurrency: 1
  seed: 0
  sampling: "<exact settings>"
  max_context: 0

hardware:
  cpu: "<model>"
  ram_bytes: 0
  gpu: "<model>"
  gpu_arch: "<e.g. sm_86>"
  vram_bytes: 0
  driver: "<version>"
  cuda_or_rocm_or_oneapi: "<version>"
  os_kernel: "<version>"

execution:
  command: "<exact command>"
  exit_code: 0
  elapsed_seconds: 0
  logs:
    - "<immutable URL or repository path>"
  workflow_runs:
    - "<CI run URL or empty>"

result:
  evidence_state: "<one or more states above>"
  passed: []
  failed: []
  not_run: []
  limitations: []
  metrics: {}
```

## 3. Memory accounting

Report these separately in bytes. Never collapse them into one "memory used" figure.

### GPU
- VRAM allocated by the process.
- VRAM resident for model weights.
- VRAM resident for KV pages/tiles.
- Expert cache slots and per-layer residency.
- Attention/indexer scratch.
- CUDA graph/private pool allocations.
- Transient H2D/D2H staging.
- Fragmentation/reserve and free VRAM.

### Host
- Process RSS and peak RSS.
- Pinned host memory.
- Device-mapped host memory.
- Canonical compressed KV bytes.
- FP16 sink and incomplete tail.
- Expert arena resident and virtual/mapped bytes.
- File-backed resident pages.
- Swap used and PSI/memory pressure.

### Transfer
- H2D/D2H bytes and count.
- PCIe throughput and duration.
- DMA submissions versus completed fences.
- Staging copies versus direct-to-slot copies.
- Cache misses, page refills, evictions and overflows.

For KVarN, report canonical packed tile bytes, metadata/alignment, pinned bytes, reconstructed FP16 QSA pages and scratch separately. A reduction in persistent bytes is not automatically a reduction in VRAM or total process memory.

## 4. Performance protocol

- Compare one feature change at a time; keep model, quantization, prompt, context, sampling, batch, concurrency and hardware identical.
- Include an unchanged baseline on the same binary base and machine.
- Separate cold-start from warm steady-state runs.
- Repeat runs; report every raw observation plus median and spread (at least p50 and p95 where sample count permits).
- Report prefill and decode independently, plus TTFT/TPOT or latency distributions when available.
- Record thermal/power state, background load, GPU clocks and memory pressure when material.
- Keep single-run results labelled SINGLE-RUN; do not generalize them into a performance claim.
- Never compare speculative runs with different acceptance rates as if their decode tok/s were equivalent.

## 5. Correctness and quality protocol

### Kernel and representation
- Exact byte parity where the representation is specified as deterministic.
- Otherwise report absolute/relative error, cosine similarity, per-channel error and finite-value checks.
- Test boundaries, malformed descriptors, overflow, cancellation, stale generations and resource teardown.

### Model behavior
- Compare identical prompts and sampling settings against FP16 and the closest supported Strata baseline (usually Q4_0 or K8V4).
- Report logits/attention-output deviation where possible.
- Report task accuracy, exact-match or perplexity only with a declared dataset and methodology.
- A coherent short answer is a semantic smoke test, not a quality benchmark.

### Routing and Oracle
- WYN: route IDs, normalization mass, K_train/runtime-K, numerical stability, prefill/decode parity and model quality.
- Oracle: accepted rows only, deterministic ordering, bounded size, zero invalid expert IDs, finite features, trace inspector result and measured overhead.
- An Oracle trace is observation data; it is not evidence that a predictor or routing policy has been implemented.

### Asynchronous memory
- DMA submission and completion are distinct.
- Every mapped source must remain registered/alive until all consuming streams have completed.
- Report event/fence failures, fallback synchronizations, unpins and retained mappings.
- For KVarN, test tile commit/rollback, accepted speculative prefixes, QSA lane reconstruction, eviction/refill and snapshot prefix restore.

## 6. Required paired baselines by workstream

| Workstream | Baseline | Feature result |
|---|---|---|
| KVarN | FP16 and existing Q4_0/K8V4 | K4V2 canonical + reconstructed QSA |
| Adaptive DMA | Existing staging/CPU fallback | Pinned and direct-to-slot paths |
| WYN | Default training/runtime top-k normalization | Token-alpha at runtime K |
| Oracle | Trace disabled | Trace enabled, same output path |
| GGUF ColdStore | Existing RAM/resident or safe reader path | Bounded adapter-backed streaming |
| Managed trunk | Existing cudaMalloc/copy path | Opt-in managed placement |
| KV tiering/CoRE | Existing QSA CLOCK and prefix behavior | Policy prototype, then runtime only if justified |
| MTP | No-draft or matched control | Same model/drafter and exact acceptance accounting |

## 7. MSI hardware policy

Use GitHub source inspection and hosted CI first. Use the MSI RTX 3050 SM86 only when:
1. Static/source review and CPU tests pass.
2. Required CUDA CI/build gates pass or are unavailable for a documented reason.
3. The hardware result changes a concrete implementation decision.
4. Model artifacts remain unchanged and have verified SHA-256.
5. Disk and memory headroom are adequate.

A hardware run must retain the exact command, commit, model hashes, stdout/stderr, exit code and relevant counters. Detached jobs must have a PID, log, state/result file and recheck time.

## 8. Reporting template

Every issue/PR update should use:

- **Current state:** one evidence label, not a vague "done".
- **Exact revision:** repository and full commit SHA.
- **Passed:** commands, result and evidence links.
- **Failed:** actual failure or "none observed".
- **Not run:** missing tests and why.
- **Limitations:** what the result does not prove.
- **Next action:** one concrete task and its dependency.

## 9. Initial application

The first source-audited run is the KVarN current-upstream source audit:
- Upstream: Niko1221/Strata @ 51c71e19b53e8628e2c54809a497d2d75525a7c5.
- Report: KV-KVARN-UPSTREAM-SOURCE-AUDIT-2026-12-16.md.
- State: SOURCE-AUDITED only; no runtime code, build, model-quality or performance claim.
