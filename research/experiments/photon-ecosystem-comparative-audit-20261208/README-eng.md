# LEONES — Comparative audit of the PHOTON ecosystem and related architectures

**Date:** 2026-12-08 (updated 2026-12-08 with X activity, expanded inventory, and X discussion threads)  
**Status:** comparative documentary research; this does not constitute execution validation or integration acceptance.  
**Scope:** fifteen repositories cloned under `~/LEONES/` (ten initial repositories + five added on 2026-12-08), plus PHOTON-JP as an external reproduction/model card and one mention without a verified public repository.  
**Method:** GitHub-first, following the LEONES HDAE process.  
**Research question:** what each project does, its strengths/weaknesses/opportunities/threats, and which concrete assets are worth leveraging in Strata, TensorFold/LoopCD-Cortheon, LLM.asm, and the LEONES research lab.

---

## 1. Executive summary

These projects are not interchangeable implementations of PHOTON. They cover different layers:

- **Inference engines and runtimes:** Lux, PHOTON Rebuilt, openphoton, photon2.
- **PHOTON reference implementations and validation:** photon-experiment and verify-photon.
- **Model conversion and distillation:** openphoton, OpenPHOTON; PHOTON Rebuilt contributes GGUF packaging.
- **KV compression for frozen weights:** Lux, photon-plugin, Photon-unofficial, photon2.
- **Recurrent Transformer architecture, not equivalent to PHOTON:** Recurloop.
- **Metal/MLX attention kernels:** mlx-photon.
- **Context compression for decision models:** qwen4-photon-decision.
- **Community mentions without a verified public repository:** photon-nova.

**Conclusion:** do not select a single winner. Build a component and contract map, preserve the separation between architecture, KV compression, conversion, runtime, and kernels, and validate every combination with a common protocol covering quality, physical memory, and performance.

### Preliminary decisions

1. **Lux** is the broadest source of ideas for KV management, dynamic retrieval, prefetching, and inference optimization.
2. **photon-plugin** is a focused reference for pyramid compression, adapters, and selective restoration with frozen base weights.
3. **verify-photon + photon-experiment** should form the methodological core for PHOTON validation.
4. **openphoton** stands out as a modular Rust implementation, converter, and OpenAI-compatible server.
5. **Photon-unofficial** deserves a priority code audit for its TurboQuant, sidecar, and speculative decoding techniques, but its extraordinary metrics must not be accepted without reproduction.
6. **Recurloop** is an independent architectural research direction for recurrence; Parallel KV does not automatically imply memory reduction.
7. **PHOTON Rebuilt** provides a GGUF → `.photon` bundle workflow and the Shino runtime, which should be studied separately.
8. **OpenPHOTON** is useful as a conversion and distillation laboratory, not as a production-ready model.
9. **mlx-photon** provides kernels and verification methodology, but its Metal code is not directly portable to CUDA/NASM.
10. **photon2** (IPC-PHOTON) is a promising Apache-2.0 clean-room implementation of hierarchical caching + exact k8v4 restoration from NVMe; it is a priority for evaluation.
11. **qwen4-photon-decision** provides a concrete use case (decision models / yes-no decisions over long rule sets) with context compression to 384 slots.

---

## 2. Scope, method, and evidence limitations

### 2.1 What was done

- Cloning of the ten repositories in the local LEONES environment was confirmed.
- The READMEs of the ten projects and selected documentation were reviewed.
- photon2 and qwen4-photon-decision (public repositories) were added, and the photon-nova mention was documented.
- Author claims were distinguished from this audit's conclusions.

### 2.2 What was not done

- No code execution, compilation, training, inference, or benchmarking was performed for any of the projects.
- Published figures were not reproduced, and physical VRAM/RAM consumption, bandwidth, TTFT, or tokens/s were not measured.
- No integration into Strata, TensorFold, LoopCD/Cortheon, or LLM.asm has been approved or implemented.

Therefore, this document is **REVIEWED — documentary**, not **TESTED**, **MEASURED**, or **ACCEPTED**.

### 2.3 Interpretation rules

- A reduction in KV slots is not equivalent to a reduction in total process memory.
- Indexed context, retrievable context, compressed state, active tokens, and resident KV are different quantities.
- Tokens/s figures involving speculative decoding, proposal acceptance, prefix reuse, or caches are not directly comparable with conventional autoregressive decoding.
- A startup/generation smoke test does not demonstrate quality, performance, or scalability.
- Declared compatibility with an architecture/model does not equal validated execution with real weights.
- An implementation faithful to an architecture does not automatically reproduce the original paper's results.

---

## 3. Repository inventory and local evidence

### 3.1 Original repositories (cloned)

| Project | Repository | Local directory | Verified HEAD |
|---|---|---|---|
| Lux | [Altena-Works/Lux](https://github.com/Altena-Works/Lux) | `~/LEONES/Lux` | `797e992c29d85b9091c99a7fd56deac0d1c3a99e` |
| PHOTON Rebuilt | [kiyo2010/Fujitsu-Kozuchi-PHOTON-Rebuilt-Ver](https://github.com/kiyo2010/Fujitsu-Kozuchi-PHOTON-Rebuilt-Ver) | `~/LEONES/Fujitsu-Kozuchi-PHOTON-Rebuilt-Ver` | `8fa8263bdae02f34e769a116f3dbd8101c2b895d` |
| Recurloop | [zgcagi/Recurloop](https://github.com/zgcagi/Recurloop) | `~/LEONES/Recurloop` | `7eeb4d84aa5f359cdac17a3511446d0c3871f0d0` |
| photon-experiment | [Chiytako/photon-experiment](https://github.com/Chiytako/photon-experiment) | `~/LEONES/photon-experiment` | `971d080ac8f8fd6ec1ce27a79db28644a7e3e889` |
| verify-photon | [arumada-5u/verify-photon](https://github.com/arumada-5u/verify-photon) | `~/LEONES/verify-photon` | `fdcd225a98d04b58d7f2802f790c1b44d7c84417` |
| openphoton | [miolini/openphoton](https://github.com/miolini/openphoton) | `~/LEONES/openphoton` | `b55bc05053ff037d3eae54e4b7e40b06d7da21a4` |
| photon-plugin | [kmizu/photon-plugin](https://github.com/kmizu/photon-plugin) | `~/LEONES/photon-plugin` | `e08d8d662fcbfe2752f26154cdc09b44b7290135` |
| OpenPHOTON | [nj-1015/OpenPHOTON](https://github.com/nj-1015/OpenPHOTON) | `~/LEONES/OpenPHOTON` | `30dd1651ff537374c841f1f5f6f902061d14d91c` |
| Photon-unofficial | [adybag14-cyber/Photon-unofficial](https://github.com/adybag14-cyber/Photon-unofficial) | `~/LEONES/Photon-unofficial` | `b7926bfeb0c20c4c5b85d5275c38f97252fd7039` |
| mlx-photon | [davedx/mlx-photon](https://github.com/davedx/mlx-photon) | `~/LEONES/mlx-photon` | `4b01f2379e62a96f8c690c4f7a715ce82438e623` |

### 3.2 Community projects with public repositories (identified 2026-12-08)

| Project | Repository | Notes / Use |
|---|---|---|
| **photon2** (IPC-PHOTON v1) | [wrong-nebula/photon2](https://github.com/wrong-nebula/photon2) | Apache-2.0 clean-room implementation. PHOTON implicit-cache engine: 4-zone prefix compiler, 3-tier radix k8v4 NVMe cache, PyTorch hooks, C11 kernels, and on-demand exact restoration. Highly aligned with the frozen-weights + dynamic retrieval direction. Priority for evaluation. |
| **qwen4-photon-decision** | [urawazakun/qwen4-photon-decision](https://github.com/urawazakun/qwen4-photon-decision) | Query-guided 384-slot ContextChunker for decision models (Qwen4-based). Long-rule compression + sidecar. MIT. Concrete use case (yes/no decisions over rule documents). Independent; not affiliated with Fujitsu. |

### 3.3 Community mentions without a verified public repository

| Project | Source | Notes |
|---|---|---|
| **photon-nova** | X post by @QWEASDQWEA45925 (2026-12-08) | Description: experimental reproduction combining a learning-based converter with part of the Shino engine (PHOTON Rebuilt). Claims to be lighter, better at long context, and more natural. **Unofficial, not affiliated with Fujitsu.** After an extensive search on GitHub, X, and the web (names photon-nova / photonnova / photon_nova + PHOTON), **no public repository was located**. It is retained only as a mention to monitor. |

**Traceability:** the commits in table 3.1 are evidence of the local state reported when cloning on 2026-12-08. Entries in 3.2 were added based on public activity on X and GitHub on the same day. Entry 3.3 documents a mention for which no public code is available.

---

## 4. Functional matrix (expanded excerpt)

The original matrix of the 10 projects is retained. Brief additions:

| Project | Core architecture / function | Training | Conversion | Inference | KV / context | Verification |
|---|---|---|---|---|---|---|
| photon2 | IPC-PHOTON: hierarchical cache + exact k8v4 restoration from NVMe | No (frozen weights) | No | PyTorch hooks + C11 + gateway | Native: 3-tier radix, fork-on-query, layer-selective | Extensive tests (52+), needle benchmarks, KL, Zero-Breaker |
| qwen4-photon-decision | Query-guided 384-slot ContextChunker for Decision Model | Lightweight sidecar | No | C++ harness + GGUF | Context compression to 384 slots | Gold/KL/FN-FP benchmarks on decision tasks |
| photon-nova | Experimental reproduction (learning converter + Shino engine) | Partial (converter) | Yes | Experimental | Long-context oriented | X statement only; **no public repository** |

---

## 14. Recent community activity on X (December 2026) and active profiles

- **photon2** and **qwen4-photon-decision** were added to the official inventory on 2026-12-08.
- **photon-nova**: mention by @QWEASDQWEA45925. After searching, **no known public repository exists**. It is documented as a pending mention.

**Methodological note:** speed and “needle accuracy” figures in X threads and new repositories are author claims under specific hardware conditions. They have not been reproduced here. The most relevant pattern for LEONES remains the **frozen-weights + lightweight KV-compression adapters** direction and clean-room implementations with exact restoration (photon2).

---

## 13. HDAE status of this document

- **REVIEWED:** comparative documentary review completed + inventory expanded.
- **CLONED:** the ten original repositories were cloned.
- **TESTED:** not executed.
- **MEASURED:** not measured on LEONES hardware.
- **LICENSE-CLEARED:** no; initial screening only, further checks remain (especially photon2 Apache-2.0 versus the Noncommercial licenses of some other projects).
- **INTEGRATION-ACCEPTED:** no.
- **Next checkpoint:** expanded Phase 1 — deep audit of Lux, photon-plugin, Photon-unofficial, and **photon2**.

---

## 16. Relevant X threads (community, reimplementations, and research) — 2026-12-08

A selection of substantive threads about PHOTON (Fujitsu), reimplementations, licensing discussions, and community research. Technical analyses and legitimacy debates are prioritized over simple announcements.

### 16.1 Analysis of limitations in personal reimplementations

**URL:** https://x.com/rS_alonewolf/status/2130301877241954329

A thread by @rS_alonewolf analyzing why personal PHOTON reimplementations face structural difficulties. The main problem is not code implementation, but the computational cost of training.

- The original paper pretrains 600M–1.2B models using 8× H200 and approximately 134.2 billion tokens. Even at 10k tokens/s on a personal PC, this would take approximately 155 days.
- In the paper, PHOTON's PPL was worse than the Transformer baseline (23.79 vs 19.68 at 1.2B).
- OpenPHOTON (conversion of Qwen3-0.6B) achieves 1/16 of the KV cache, but PPL worsens by approximately 7×; the author describes it as a proof of concept.
- Fujitsu reports conversions of large models (Laguna S 2.1 → 11.4×, Inkling 2 Small 594B → 9.3×) while maintaining accuracy. The real difference appears to lie in unpublished conversion know-how and compute resources.
- Conclusion: the challenge for independent researchers is achieving performance without large training resources. The thread links to the paper, OpenPHOTON, and the official announcement. A reply by @johndpope links photon2, qwen4-photon-decision, and PHOTON Rebuilt.

### 16.2 Ethical and licensing defense of reimplementations

**URL:** https://x.com/kusurichan_/status/2130261681356124426

A thread by @kusurichan_ defending the Shino reimplementation (PHOTON Rebuilt). The argument is that:

- Since it is unknown whether Fujitsu already holds a patent or has a pending application, publishing under a non-commercial / research license is the correct choice (rather than Apache-2.0).
- Criticizing the publication of a model is unreasonable: verifying and reproducing methods from a paper is normal and ethical research practice.
- The thread sparks debate: @urawazakun suggests that if many people create versions, Fujitsu may end up saying “I don't know what this is… it's scary…”, and that actively participating is more fun.
- Another user clarifies that the license for one's own code is independent of any potential Fujitsu patents.

This is one of the most engaged threads on the legitimacy of reproductions.

### 16.3 Independent PHOTON-style reimplementation with frozen weights (Inkling-2-Small 594B)

**Main URL:** https://x.com/yu_ichi_suzuki/status/2129932068402741601  
**Technical details:** https://x.com/yu_ichi_suzuki/status/2129932244630520271

A technical thread by @yu_ichi_suzuki. It describes an independent PHOTON-style implementation on Inkling-2-Small (594B MoE) across a cluster of four DGX-Spark-compatible machines.

Key approach:
- The model is not retrained. The 594B weights are completely frozen.
- Lightweight KV-compression adapters are added only to the 8 long-range attention layers (the other 40 are local/windowed).
- The model itself is used as the teacher to distill the compressors (8 tokens → 1 slot).
- Three strict invariants are defined: a fixed prefix anchor, a zero-degradation zone up to 9,216 tokens, and 8:1 compression only beyond that point.
- A four-stage pipeline runs entirely on GPUs (summary routing, Top-K, asynchronous restoration from NVMe, mixed attention).
- Measured results: 1M tokens × 3 parallel sequences fit in 128 GB × 4; very small conversation cache; needle retrieval 5/5 at 32K–256K; very low second-access latency.

One of the most technical and candid reports of a real reimplementation on high-end hardware.

### 16.4 PHOTON Rebuilt (Shino) license update

**URL:** https://x.com/Naritaasah1/status/2130279250465055023

Shino (@Naritaasah1), author of PHOTON Rebuilt, announces the license update to version 1.3. It explicitly adds that the copyrights of third-party contributions belong to their respective contributors. This directly addresses the licensing concerns circulating in the community.

### 16.5 Observation on the proliferation of reimplementations

**URL:** https://x.com/visionaidev/status/2130236818214019536

A brief observation that the number of personal PHOTON reimplementations demonstrates how far information technology has been democratized (and “made cheaper”).

### 16.6 Additional contextual threads

| URL | Author | Brief summary |
|-----|-------|---------------|
| https://x.com/QWEASDQWEA45925/status/2130224414591795246 | @QWEASDQWEA45925 | Announces the “photon-nova” experiment (a fusion of a learning-based converter + part of the Shino engine). No public repository. |
| https://x.com/hazingvoid01/status/2130297622380581014 | @hazingvoid01 | Clarifies the paper license (CC BY-NC-ND 4.0) and that Fujitsu could request the removal of a non-commercial reproduction. |
| https://x.com/Naoki_Kouda/status/2130310688287637992 | @Naoki_Kouda | Praises PHOTON's design philosophy (KV and compute reduction without distillation). |

**Methodological note:** The most active discussion is concentrated in the Japanese community (especially around Shino / PHOTON Rebuilt, kusurichan, rS_alonewolf, and yu_ichi_suzuki). There is relatively little deep technical discussion in English so far, beyond media announcements. The figures and results cited in these threads are author claims under specific hardware conditions and have not been reproduced in the LEONES environment.

