# Strata optimization — cross-repository PR cross-reference

**Audit date:** 2026-12-16  
**Purpose:** identify owned Strata upstream/fork PRs and LEONES PRs that directly implement, validate, inform or may later integrate with Strata optimization.  
**Classification:** direct runtime, direct design/evidence, adjacent research, shared measurement infrastructure.

An open PR, a merged LEONES research PR, a passing isolated test and an upstream-accepted feature are four different states.

## 1. Strata upstream — Niko1221/Strata

These are the owned upstream PRs identified in the repository history. All were open at the audit snapshot.

| PR | Topic | Classification | Current boundary |
|---|---|---|---|
| [#9680](https://github.com/Niko1221/Strata/pull/9680) | Watch Your Norms token-alpha routing calibration | Runtime / MoE | CUDA SM86 build and focused tests documented; quality/performance equivalence, graph and broader backend validation pending. Body says Draft while metadata was non-Draft; upstream metadata write unavailable to this integration. |
| [#9677](https://github.com/Niko1221/Strata/pull/9677) | Qwen4Exp verifier Oracle trace | Runtime / observability | Strongest evidence of the three: CPU/CUDA builds, CPU tests and Qwen4Exp/DFlash2/UBTree traces documented; dedicated CPU writer serialization test and upstream CI/review still absent. |
| [#9675](https://github.com/Niko1221/Strata/pull/9675) | PR9539 adaptive DMA and mapped-host MoE combine | Runtime / CUDA | Not merely validation: includes bounded experts.bin file pinning, adaptive DMA/direct dst2, diagnostics and a separate opt-in mapped-host combine/fused-hit path. Current PR body was still intake template; no current-head CI evidence. Scope should be split or explicitly agreed by maintainer. |
| [#9415](https://github.com/Niko1221/Strata/pull/9415) | GGUF ColdStore source adapter | Design | Documentation-only source-reader contract; no runtime enabled. |
| [#9035](https://github.com/Niko1221/Strata/pull/9035) | Live KV block tiering | Design | Distinguishes attention-time block residency from persistent conversation/prefix snapshots. Research-only. |
| [#8891](https://github.com/Niko1221/Strata/pull/8891) | Qwen4 OMP-v3 MTP compatibility | Compatibility | Source audit and conversion feasibility; compatibility is not established. |
| [#8775](https://github.com/Niko1221/Strata/pull/8775) | GGUF adapter/native ColdStore offset boundary | Evidence / docs | Documents why native physical Section 4 offsets cannot be applied to adapter-backed expert bodies. |
| [#8774](https://github.com/Niko1221/Strata/pull/8774) | Inkling CUDA SM86 validation | Validation | Hardware/backend evidence; not a new KV or expert-storage implementation. |
| [#8773](https://github.com/Niko1221/Strata/pull/8773) | Inkling SQ-10 bring-up | Validation | Separate model/format experiment; do not merge its evidence with GSQ-RCO. |
| [#8772](https://github.com/Niko1221/Strata/pull/8772) | Qwen4 GSQ-RCO MSI benchmark | Benchmark | One physical run, 15.47 tok/s prefill / 6.34 decode; not repeated benchmark, and 0/8 speculative acceptance. |
| [#7552](https://github.com/Niko1221/Strata/pull/7552) | Bounded GGUF adapter-backed ColdStore | Runtime / CUDA | Draft implementation; no current-head build, tests or runtime validation recorded. |
| [#7449](https://github.com/Niko1221/Strata/pull/7449) | CPU-preferred managed CUDA trunk | Runtime / CUDA | Separate opt-in placement mode; predecessor A/B data is not current-head validation. |
| [#7448](https://github.com/Niko1221/Strata/pull/7448) | Native ColdStore offset correctness | Runtime / CPU | Draft implementation; restricts physical Section 4 access to native .strata; CPU focused regression documented, broader gates pending. |

### Upstream relationship rules

- #7448 is the native-format safety boundary.
- #7552 is the separate adapter-backed GGUF streaming proposal.
- #9415 defines the future source-reader contract.
- #8775 is diagnostic evidence, not a replacement for #7448.
- #9035 is live KV tiering, not KVarN and not the persistent snapshot path in #8512.
- #9675 is the upstream PR9539 implementation stack; the fork #9–#12 work is a follow-on, not an independent replacement.
- #9677 observes verifier behavior; it does not itself implement a predictor.
- #9680 changes routing normalization; it must remain independent of Oracle and DMA.

The GitHub integration used for this audit cannot update metadata/body in Niko1221/Strata (403). Do not treat failed metadata updates as successful. The fork contains current-base preparation branches and internal validation PRs.

## 2. Strata fork — robertosantosx2/Strata

| PR | Topic | State at audit | Relationship |
|---|---|---|---|
| [#1](https://github.com/robertosantosx2/Strata/pull/1) | CPU GGUF ColdStore correction | Closed / superseded | Historical precursor to upstream #7448. |
| [#2](https://github.com/robertosantosx2/Strata/pull/2) | Managed CUDA trunk | Closed / superseded | Historical precursor to upstream #7449. |
| [#3](https://github.com/robertosantosx2/Strata/pull/3) | KV tiering design | Closed | Historical design antecedent to upstream #9035 and later KVarN research. |
| [#4](https://github.com/robertosantosx2/Strata/pull/4) | KV read instrumentation | Open | Measurement support; keep separate from runtime representation. |
| [#5](https://github.com/robertosantosx2/Strata/pull/5) | HY4ORCL1 first collector | Closed | First-generation Oracle collector; superseded. |
| [#6](https://github.com/robertosantosx2/Strata/pull/6) | Native Qwen4 Oracle | Open | Intermediate Oracle generation. |
| [#7](https://github.com/robertosantosx2/Strata/pull/7) | Qwen4Exp Oracle | Open | Fork-side Oracle implementation leading to upstream #9677. |
| [#8](https://github.com/robertosantosx2/Strata/pull/8) | GGUF mmap pin | Closed / superseded | Earlier precursor to segmented GGUF transfer. |
| [#9](https://github.com/robertosantosx2/Strata/pull/9) | Adaptive DMA source lifetime contract | Open | Contract/audit; same PR9539 stack. |
| [#10](https://github.com/robertosantosx2/Strata/pull/10) | Adaptive fetch admission audit | Open | Contract/audit; same PR9539 stack. |
| [#11](https://github.com/robertosantosx2/Strata/pull/11) | CUDA file-pin build/diagnostic gate | Open | Build gate and workflow; no recorded Actions run on the fork PR stack. |
| [#12](https://github.com/robertosantosx2/Strata/pull/12) | Segmented GGUF mmap role DMA | Open | Implementation based on #11; current code includes 1–3 source pieces per expert and a CUDA parity target. |
| [#13](https://github.com/robertosantosx2/Strata/pull/13) | Native ColdStore offset safety, current upstream base | Draft | New internal integration PR based on upstream SHA 51c71e1; hosted CPU focused tests passed, full suite pending. |

### Fork branch strategy

- Keep PR #9–#12 as a dependency stack; do not merge them into fork main independently.
- #12 depends on the PR9539 base and #11's build/diagnostic gate.
- #13 is a separate ColdStore source-boundary fix on a clean current-upstream integration baseline.
- integration/upstream-main-20261216 is a clean fork baseline at upstream commit 51c71e19b53e8628e2c54809a497d2d75525a7c5.
- Do not merge any research/validation branch to fork main until it has current-base review and evidence.

## 3. LEONES — direct Strata/KVarN work

### KVarN / QSA — PR #320–#411

The KVarN stack is a staged research implementation on research/strata-kvarn-k4v2-design-2026-12-14, not production Strata code.

| PR range | Work |
|---|---|
| #320–#325 | Snapshot ABI, MTP ring boundary, Radix CoW contract, prefix restore, initial mode-1 interface. |
| #326–#345 | Canonical host store, selected-lane decoder, FP16 sink/tail, snapshot geometry, append transactions, overflow/extent hardening. |
| #347–#356 | CUDA FWHT, selected-lane decoder, K4V2 packer, Sinkhorn, parity harness, end-to-end CUDA evidence. |
| #357–#374 | ConversationKv adapter, snapshot lifecycle, append/publication transactions, reader quiescence, runtime ordering audit and upstream drift audit. |
| #375–#399 | Stale generation fencing, pinned canonical store, mapped device aliases, event ordering, async coordinator, runtime test, lease-window fix. |
| #411 | Integrated coordinator checkpoint and design summary. |

Superseded/failed intermediate PRs remain historical evidence, not parallel active implementations: #322/#324, #328/#331, #329/#333, #330/#332, #348/#350, #354, #376/#377, #380/#382, #381/#382, #383/#385 and #375/#399. Prefer the merged replacement and the current branch head; do not resurrect abandoned branches.

Important KVarN evidence:
- CPU golden parity against pinned Huawei KVarN source.
- CUDA SM86 K4V2 encoder/decoder parity.
- Isolated pinned runtime smoke PASS (#398), with a 64 KiB mapped record and checksum 8355840.
- Coordinator/lease fix #399 and integrated checkpoint #411.
- None of these proves production QSA CLOCK, graph, session or model-quality integration.

Current-upstream source audit and runtime contract:
- [Source audit](https://github.com/robertosantosx2/LEONES/blob/research/strata-kvarn-k4v2-design-2026-12-14/docs/subprojects/Strata/KV-KVARN-UPSTREAM-SOURCE-AUDIT-2026-12-16.md)
- [Runtime integration contract v1](https://github.com/robertosantosx2/LEONES/blob/research/strata-kvarn-k4v2-design-2026-12-14/docs/subprojects/Strata/KV-KVARN-RUNTIME-INTEGRATION-CONTRACT-V1-2026-12-16.md)

The contract deliberately restricts v1 to a fail-closed synthetic q4_lite geometry, main-session QSA, same-stream residency, accepted-prefix staging, a model-level active-generation commit, per-layer snapshots and explicit teardown quiescence. It is not implemented yet.

## 4. LEONES — direct and adjacent Strata-related PRs

| PR | Topic | Relation | Boundary |
|---|---|---|---|
| [#316](https://github.com/robertosantosx2/LEONES/pull/316) | Watch Your Norms audit | Direct to upstream #9680 | Research/audit, not runtime. |
| [#317](https://github.com/robertosantosx2/LEONES/pull/317) | Betelgeuse-to-Strata Qwen4 transfer | Direct to Oracle/routing research | Historical transfer plan; Oracle work has moved ahead. |
| [#402](https://github.com/robertosantosx2/LEONES/pull/402) | CoRE/APP coordinated KV residency | Direct policy research | Draft; cross-session/agent residency, not a second QSA page scheduler. |
| [#293](https://github.com/robertosantosx2/LEONES/pull/293) | Inkling 2 Mini GSQ-RCO | Direct runtime/benchmark evidence | Separate GGUF model experiment; not the SQ-10 checkpoint. |
| [#282](https://github.com/robertosantosx2/LEONES/pull/282) | Inkling SQ-10 | Direct benchmark evidence | Separate model/quantization experiment. |
| [#140](https://github.com/robertosantosx2/LEONES/pull/140) | Picchio pinned-host MoE optimization | Adjacent to Adaptive DMA | Documents pinned slabs, H2D overlap and cache misses; code is in Picchio fork, no Strata implementation. |
| [#143](https://github.com/robertosantosx2/LEONES/pull/143) | DSpine llama.cpp audit | Adjacent to MTP/speculative decoding | Draft; Qwen3-8B checkpoint explicitly incompatible with current DSpine path. |
| [#158](https://github.com/robertosantosx2/LEONES/pull/158) | Initial Betelgeuse Qwen3.5 integration | Adjacent MoE research | Superseded as implementation route; keep historical only. |
| [#175](https://github.com/robertosantosx2/LEONES/pull/175) | Betelgeuse Qwen3.5 MoE runtime research | Adjacent MoE/routing | Documentation; no end-to-end inference claim. |
| [#312](https://github.com/robertosantosx2/LEONES/pull/312) | PHOTON ecosystem comparative audit | Adjacent KV/compression research | Documentary research; no benchmark reproduction or integration. |
| [#308](https://github.com/robertosantosx2/LEONES/pull/308) | Qwen3 batched-prefill + AVX-VNNI | CPU baseline | Reproducible CPU prefill evidence; decode not improved in the measured workload. |
| [#311](https://github.com/robertosantosx2/LEONES/pull/311) | Qwen4-35B-A3B MSI IQ3_XXS | Direct Strata model baseline | Physical inference; single-run, speculative acceptance 0/8 and stop-token issue documented. |
| [#314](https://github.com/robertosantosx2/LEONES/pull/314) | Inference-optimization technique audit | Adjacent architecture research | Strict llm.asm CPU-first constraints; no code import. |
| [#315](https://github.com/robertosantosx2/LEONES/pull/315) | Dense multi-token / MoE RFCs | Adjacent architecture research | llm.asm RFCs, not Strata runtime changes. |

## 5. LEONES — shared observability and benchmark infrastructure

These PRs are not Strata runtime implementations. They can provide shared capture, trace validation, benchmark and memory telemetry for the Strata lanes.

| PR | Topic | Use in Strata plan |
|---|---|---|
| [#147](https://github.com/robertosantosx2/LEONES/pull/147) | NEPENTHES MoE runtime/cache probes | RSS/HWM, PSI, PCIe, GPU/VRAM, MoE cache counters and routing trace inspection. |
| [#149](https://github.com/robertosantosx2/LEONES/pull/149) | NEPENTHES out-of-core performance/capacity roadmap | L0 GPU / L1 RAM / L2 storage / L3 swap policy and backpressure; design only, no runtime out-of-core implementation. |
| [#159](https://github.com/robertosantosx2/LEONES/pull/159) | AIPerf benchmark integration plan | Standardize TTFT/ITL/concurrency and preserve raw artifacts; documentation only. |
| #165–#174 | llama-server telemetry, typed events, submodule and import stack | Historical/shared telemetry development; several stacked PRs are superseded or Draft. |
| [#204](https://github.com/robertosantosx2/LEONES/pull/204) | Typed engine event schema v1.1 | Event metadata for memory, memcpy, sync, KV and correlation. Draft/acceptance boundary remains explicit. |
| [#210](https://github.com/robertosantosx2/LEONES/pull/210) | Shared multi-engine trace envelope validator | Common trace validation for llama.cpp, TensorFold and Tandem.cpp. |
| [#273](https://github.com/robertosantosx2/LEONES/pull/273) | Nsight Runtime correlation recovery | Exact correlation-ID joins for CUDA activity/thread identity; physical capture evidence exists. |

NEPENTHES must remain a measurement layer. It must not infer expert-transfer bytes from device-wide PCIe traffic without correlation, or treat missing telemetry as zero.

## 6. Execution/control-plane PRs created during this plan

| PR | Purpose | State |
|---|---|---|
| [#418](https://github.com/robertosantosx2/LEONES/pull/418) | Master optimization plan | Merged |
| [#419](https://github.com/robertosantosx2/LEONES/pull/419) | Shared evidence/benchmark protocol | Merged |
| [#420](https://github.com/robertosantosx2/LEONES/pull/420) | Master-plan progress update | Merged |
| [#421](https://github.com/robertosantosx2/LEONES/pull/421) | Fix source-audit link/status | Merged |
| [#422](https://github.com/robertosantosx2/LEONES/pull/422) | Record KVarN geometry/lifecycle blockers | Merged |
| [#423](https://github.com/robertosantosx2/LEONES/pull/423) | First ColdStore CI workflow iteration | Open; superseded by corrected #427 |
| [#424](https://github.com/robertosantosx2/LEONES/pull/424) | Initial Adaptive DMA CI workflow | Merged; workflow trigger follow-up pending |
| [#427](https://github.com/robertosantosx2/LEONES/pull/427) | Corrected ColdStore CPU validation workflow | Merged; focused build and 2/2 tests passed |
| [#429](https://github.com/robertosantosx2/LEONES/pull/429) | Full CPU CTest expansion | Open; run pending |
| [#430](https://github.com/robertosantosx2/LEONES/pull/430) | Adaptive DMA CUDA Docker workflow | Merged; post-merge execution trigger pending |
| [#431](https://github.com/robertosantosx2/LEONES/pull/431) | Adaptive DMA post-merge trigger PR | Open; no custom run recorded yet |

## 7. Explicitly adjacent but not part of this execution

TensorFold/LoopCD/Cortheon, PHOTON, DSpine, Picchio, Betelgeuse and llm.asm are research or comparison sources. They do not become Strata implementation dependencies without a separate design and acceptance decision. Mobile Linux/Android PRs, SGF/Rust and unrelated LEONES infrastructure are excluded.

## 8. Operational rule

The master execution plan and issues #412–#417 are authoritative for current work. This cross-reference records provenance and relevance. Update it when a PR is merged, superseded, rebased, split or gains new evidence. Never convert open, merged in LEONES, built, runtime-smoke, benchmarked or upstream accepted into interchangeable labels.


## 9. Current-main refresh — 2026-12-20

The 2026-12-16 table above is a historical inventory. Current upstream `main` is now `498e83443241ed51e7054ce5c89dcd90406aa10f`. All owned upstream PR heads listed in the 2026-12-20 reconciliation are divergent from this main; see [STRATA-MAINLINE-RECONCILIATION-2026-12-20.md](STRATA-MAINLINE-RECONCILIATION-2026-12-20.md) for exact ahead/behind counts, changed-file counts, and decisions. Do not treat the historical PR state or evidence as current-main validation.
