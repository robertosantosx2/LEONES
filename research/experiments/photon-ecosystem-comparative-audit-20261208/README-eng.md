# LEONES — Comparative audit of the PHOTON ecosystem and related architectures

**Date:** 2026-12-08 (expanded update synchronized with the Spanish research edition; includes Fujitsu/Kozuchi initiatives, PHOTON 35B, community projects, X references, and LEONES integration hypotheses)  
**Status:** comparative documentary research; this does not constitute execution validation or integration acceptance. The expanded material is documentary REVIEWED evidence; third-party performance claims remain unreplicated.  
**Scope:** fifteen repositories cloned under `~/LEONES/` (ten initial repositories + five added on 2026-12-08), plus PHOTON-JP as an external reproduction/model card and one mention without a verified public repository.  
**Method:** GitHub-first, following the LEONES HDAE process.  
**Research question:** what each project does, its strengths/weaknesses/opportunities/threats, and which concrete assets are worth leveraging in Strata, TensorFold/LoopCD-Cortheon, LLM.asm, and the LEONES research lab.

---

## 1. Executive summary

**Expanded-edition note:** this English edition is synchronized with the expanded Spanish report at commit `2fad473532b40ddb9631dbb56b8388ab9e43f354`. It preserves the English edition's additional technical audits of Strata PHOTON v3 and Fujitsu OneCompression, while adding the wider Fujitsu ecosystem, community research, and X-source register.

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



## 17. Strata — PHOTON v3 post-L2 prefill compression (`feat/add-photon-support` branch)

**Primary source:** [`docs/PHOTON.md`]( https://github.com/rcmorano/Strata/blob/feat/add-photon-support/docs/PHOTON.md ) in [rcmorano/Strata](https://github.com/rcmorano/Strata), branch `feat/add-photon-support`. This is distinct from PHOTON-Hopfield decode/KV proposals: it compresses prefill after Layer 2 to accelerate long prompts. The guide describes an opt-in sidecar path that leaves base model weights untouched and is enabled with `--photon <path.hfp>`.

### 17.1 Contract and scope

- Requires a pre-distilled `.hfp` adapter; Strata does not generate it. PHOTON v3 uses `HFP5` magic (header version 2 as documented), while v2 uses `HFP4` (version 1). The published example is `photon_qwen4_adapter_v3.hfp` (~112 MiB) for the Qwen4-35B-A3B q4_lite geometry.
- The loader validates model dimensions and geometry (hidden size 2048, 4 streams, 8× compression, chunk gate 256, refine 512, skip output 1152, 30 GDN layers, and 10 QSA layers). This is not a generic adapter for arbitrary models.
- The path activates only when a prefill contains at least 8,192 fresh, non-cached tokens. In serve mode, small incremental turns usually stay on the stock path; benefits target the first large prefill and one-shot RAG, summarization, or large-file QA prompts.
- While armed, the guide limits PHOTON to a single GPU and requires the non-split prefill path (no layer split). It composes with the normal drafter (MTP/dflash2) and KV settings.

### 17.2 Exact prompt layout

1. **Exact front anchor:** first 512 tokens, preserving BOS/attention sinks.
2. **8× compressed middle:** windows aligned to multiples of 8; exact L0–L2, C=8 chunker, then a coarse GDN/QSA sweep from layer 3.
3. **Exact tail:** last at least 1,024 tokens run through the stock path with drafter taps intact; it absorbs the alignment remainder.

The guide warns not to compress the anchor: doing so removes sinks needed by the first decode window. It also requires L2 normalization of coarse GDN keys after convolution and before `v_scale`; omitting it can destabilize the recurrence and produce non-finite logits (#879). With both fixes, the author reports token-for-token matching on short prompts and the expected compression error on long prompts.

### 17.3 Published performance and limitations

On a V100-class card, q4_lite GSQ-IQ3_XXS pack, cold prefill, the author's table reports approximately: 2K tokens 1750 stock / 1790 PHOTON; 4K 2320 / 1850; 9K 2850 / 4000; 32K 3050 / 7065. The crossover is around 6–8K, consistent with the fixed 8,192-token gate. These are upstream figures not reproduced by LEONES and must not be extrapolated to an RTX 3050 or other models/backends. Do not lower the threshold for short prompts: fixed overhead can make them slower. Suspiciously high speedups require checking for non-finite logits or collapsed MoE routing.

### 17.4 Relevance to LEONES / Strata

- **Reusable idea:** hybrid prefill with exact anchor and tail, windowed compression of the middle, and a gate based on fresh token count. This is a prefill acceleration path, not a general RAM/VRAM/SSD offload policy or expert manager.
- **Keep mechanisms separate:** this post-L2 PHOTON is not the same mechanism as the PHOTON-Hopfield/QSA decode residual or GQA-shared Hopfield KV/offload described in PR #8511 and #8510. They share the PHOTON name and opt-in philosophy but operate in different phases.
- **Dependency:** the pre-distilled adapter and its model-specific geometry are mandatory. Without a compatible `.hfp`, the flag cannot provide compression.
- **Pre-integration gate:** identify the exact commit and branch/PR status; verify model/adapter compatibility; run short-prompt token parity, long-context quality/needle, finite checks, TTFT/prefill, and physical-memory tests; validate threshold and stock fallback. Keep the normal path unchanged.
- **LEONES HDAE status:** **UPSTREAM-DOCUMENTED / NOT TESTED / NOT MEASURED / NOT INTEGRATION-ACCEPTED**. This audit does not claim that the branch has merged or that the feature has run on LEONES hardware.

**Decision:** add Strata PHOTON v3 post-L2 as a targeted research candidate for long-prefill acceleration on Qwen4-35B-A3B/q4_lite. Do not treat it as a general KV, offload, or expert-management solution, and do not transfer its performance figures to our hardware without reproduction.

## 18. Fujitsu OneCompression — comprehensive LLM compression and quantization framework

**Repository:** [FujitsuResearch/OneCompression](https://github.com/FujitsuResearch/OneCompression) · **Documentation:** [Fujitsu One Compression](https://FujitsuResearch.github.io/OneCompression/) · **Technical report:** [arXiv:2603.28845](https://arxiv.org/abs/2603.28845) · **Declared license:** MIT (also review dependency and model-artifact licenses).

### 18.1 What it is and what problem it solves

OneCompression (OneComp) is a Fujitsu Research Python library for compressing generative models through post-training quantization (PTQ) and subsequent quality-recovery processes. Its automated workflow can detect available GPU VRAM, estimate a per-layer precision allocation, quantize, evaluate, and save the result through a CLI (`onecomp <model>`) or API (`Runner.auto_run`). Each stage can also be configured independently.

It is not an alternative inference engine or a recurrent architecture such as PHOTON. Its primary role is to produce quantized and optimized checkpoints that can then run through Transformers, vLLM, or, for selected paths, llama.cpp.

### 18.2 Functional inventory: what each subsystem does

- **GPTQ:** second-order/Hessian-informed layer-wise post-training weight quantization. It is a conventional weight-quantization path with bit packing and Hugging Face-compatible export support.
- **RTN (Round-To-Nearest):** direct rounding-based quantization, useful as a baseline and as a straightforward preprocessing path.
- **QEP (Quantization Error Propagation):** corrects quantization error by propagating it into subsequent layers instead of treating every layer as an isolated problem. It aims to recover accuracy after quantization and can be combined with GPTQ and other supported quantizers.
- **LPCD (Layer-Projected Coordinate Descent):** a PTQ framework extending optimization from whole layers to arbitrary submodules, optimizing relaxed objectives and projecting solutions onto layer-wise quantizers.
- **JointQ:** jointly optimizes integer quantization assignments and scale parameters, including group-wise quantization (for example, 4-bit with group size 128). It avoids treating scales and quantized values as wholly separate decisions.
- **DBF (Double Binary Factorization):** represents weight matrices using binary factors and scales to reduce storage through low-precision representations.
- **MDBF (Multi-Envelope Double Binary Factorization):** extends DBF with multiple binary paths and multi-scale FP16 envelopes. It targets aggressive compression, including sub-one-bit effective schemes in selected configurations, and includes ADMM/gradient refinement, activation-aware initialization, and a GemLite-accelerated 1-bit inference path.
- **AutoBit:** assigns mixed precision per layer through integer linear programming (ILP). It estimates a bit budget from the target VRAM and seeks to minimize quantization error within the memory budget. It is an allocation policy, not an inference kernel or a guarantee that every model will fit on every GPU.
- **Configurable calibration:** accepts custom calibration datasets and parameters to adapt quantization to the expected input distribution.
- **Block-wise PTQ:** performs post-quantization distillation at Transformer-block granularity, minimizing intermediate-representation MSE against an FP16 teacher. It includes a greedy per-block optimization phase and CBQ, which optimizes sliding windows across blocks.
- **Global PTQ:** globally optimizes GPTQ scales/zeros, DBF scaling factors, and MDBF amplitudes through KL distillation against a full-precision teacher. It can include MDBF binary-factor training with STE and single-device or DeepSpeed-distributed execution.
- **MoE router fine-tuning:** after expert quantization, it can tune only router parameters using next-token loss while keeping experts and all other weights frozen. This is particularly relevant for studying routing degradation caused by quantization.
- **LoRA SFT post-processing:** can recover accuracy or inject domain-specific knowledge through LoRA adapters on a quantized model; supported paths include SFT, teacher distillation, and intermediate-block alignment.
- **Rotation preprocessing:** applies SpinQuant/OstQuant-inspired rotations before quantization, absorbing rotation/scaling matrices into model weights and registering online Hadamard hooks where required. The documentation lists Llama and Qwen3 support.
- **Checkpoint lifecycle:** saves and reloads quantized checkpoints, supports reload → post-process → save workflows, preserves post-processing metadata, and provides Hugging Face-compatible safetensors outputs.
- **vLLM plugins:** GPTQ, JointQ, and RTN can use vLLM's built-in GPTQ integration; DBF and Mixed-GPTQ have OneComp-specific plugins. Dedicated guides and examples cover GPT-OSS and MoE models.
- **GGUF and CPU export:** selected GPTQ/Mixed-GPTQ paths can be exported to GGUF for CPU execution with llama.cpp. Supported architectures and formats depend on the exact path; do not assume every quantizer or model can be exported without restrictions.
- **HPC dashboard:** a web interface for launching quantization jobs, deploying models, and validating chat inference in HPC environments.
- **Context compaction / ARC:** the repository also includes Addressable Recall Compaction examples for agents: long observations/history are archived and later retrieved through search/recall tools. This operates on an agent's external history; it is not weight quantization and is not the Transformer's internal KV-cache compression.
- **Reasoning compression:** includes policies to compare no compression, fixed policies, prompt budgets, and methods such as ThinkBrake/DEER, plus per-request vLLM inference examples. This concerns reasoning traces/policies and is distinct from weight compression and KV compression.
- **MCP integration and examples:** includes a minimal MCP client and notebooks/examples for calibration, quantization, post-processing, export, inference, and compaction.

### 18.3 Declared model and architecture coverage

The repository README lists verification for:
- Llama: TinyLlama, Llama 2, and Llama 3.
- Qwen3: 0.6B–32B.
- Gemma: Gemma 2, Gemma 3, and Gemma 4.
- GPT-OSS: 20B and 120B.
- Qwen3.6: 27B and 35B-A3B MoE.

Declared support is specific to the tested paths and does not guarantee that every algorithm, plugin, export format, and backend is available for every architecture. The README's verified-model table is upstream evidence, not independent validation by LEONES.

### 18.4 Relationship to PHOTON: complementary, not equivalent

OneComp belongs in the ecosystem map as a **weight-compression / PTQ and post-quantization optimization framework**, not as a PHOTON implementation.

| Dimension | OneCompression | PHOTON / work covered in this report |
|---|---|---|
| Primary target | Model weights; separate modules also handle agent history and reasoning policies | Context/state and KV, depending on implementation; Strata §17 specifically compresses post-L2 prefill |
| Timing | Offline checkpoint preparation and post-processing; some functions also affect serving | May operate during prefill/decode or KV retrieval during inference |
| Techniques | GPTQ, RTN, QEP, LPCD, JointQ, DBF/MDBF, AutoBit, distillation, and LoRA | Context/KV compressors and adapters, state selection/restoration, and PHOTON-specific mechanisms |
| Typical output | Quantized/mixed-precision/post-processed checkpoint, plugins, and exportable artifacts | Compressed context/KV representation or optimized prefill path |
| Must not be confused with | KV manager, expert offloader, or PHOTON architecture | General-purpose weight quantization or a direct GPTQ replacement |

A potential combination is orthogonal: start from a checkpoint quantized/optimized with OneComp, then study whether a compatible PHOTON implementation can additionally reduce context/KV cost. Compatibility must not be assumed; weight formats, scales, kernels, hooks, model geometry, calibration, and quality need joint validation.

### 18.5 Value for LEONES and its workstreams

1. **Strata / Qwen4-35B-A3B:** study AutoBit and Mixed-GPTQ as references for mixed-precision allocation and memory budgets in MoE; review router fine-tuning after expert quantization. The declared Qwen3.6-35B-A3B support does not prove Qwen4 compatibility or compatibility with the exact Strata format/recipe.
2. **LLM.asm:** extract algorithmic ideas—per-layer mixed-precision allocation, error propagation, reproducible calibration, block-level metrics, and quantization metadata—but do not import Python/PyTorch dependencies or turn OneComp into a runtime. Any implementation must respect LLM.asm's NASM contracts and rules.
3. **Quantization comparisons:** use GPTQ/RTN as baselines; QEP/LPCD/JointQ as recovery/optimization methods; DBF/MDBF as extreme-compression candidates. Measure quality and actual checkpoint size, not nominal bit width alone.
4. **MoE:** evaluate expert quantization, per-expert/layer bit allocation, and router adjustment separately. Record activation distributions, selected experts, routing loss, and final quality.
5. **CPU/GGUF:** investigate export paths for models that fit supported formats and compare them with LEONES FAST_Q8/NASM artifacts; do not assume exported GGUF preserves specialized-kernel advantages.
6. **Agents/context:** ARC may be useful for compacting external agent history while retaining addressable recall. It does not replace the model's KV cache or a PHOTON exact-retrieval algorithm.

### 18.6 Risks, limits, and validation plan

- OneComp is primarily a Python/PyTorch toolkit; it is not directly portable to NASM and is not a lightweight inference backend.
- Quantizing a model does not prove it can run within 4 GiB of VRAM: resident weights, activations, kernel workspaces, KV cache, fragmentation, and runtime memory must all be counted. AutoBit estimates/allocates a budget but does not remove these costs.
- Published results depend on model, calibration, hardware, kernels, and backend. Do not transfer vLLM/HPC metrics to the RTX 3050 Laptop or compare them directly with Strata/LLM.asm tokens/s.
- Extreme quantization may increase error, degrade experts, or alter router decisions. QEP, distillation, and LoRA are recovery mechanisms, not guarantees of parity.
- Review code, weights, datasets, and dependencies under their respective licenses. The repository's MIT license does not relicense external models or dependencies.
- GGUF, vLLM, and CPU export support is specific to each method and architecture; confirm the exact path before designing an integration.

**Proposed validation (GitHub-first):** audit code by algorithm and backend; pin commit, dependencies, and configuration; select one dense and one MoE model; run FP16/BF16 baselines and comparable quantizations; record perplexity, task quality, per-layer/block error, artifact size, peak VRAM/RAM, quantization time, TTFT, and tokens/s; verify save/load and reproducibility. Only then decide whether a local hardware test is necessary.

**HDAE status:** `UPSTREAM-DOCUMENTED / REVIEWED-DOCUMENTATION / NOT TESTED BY LEONES / NOT MEASURED / NOT INTEGRATION-ACCEPTED`. The repository is added to the documentary inventory; it is not declared cloned, executed, or integrated.



## 19. Fujitsu PHOTON announcement and industrial ecosystem

### 19.1 Official PHOTON announcement and model claims

Fujitsu announced PHOTON through its Kozuchi AI platform on 4 December 2026. The announcement describes PHOTON as a memory- and compute-efficient language-generation technology and presents it alongside a multi-model orchestration capability.

The announcement and related materials cite throughput improvements including 11.4× for Laguna S2.1 and 9.3× for Inkling2 Small 594B at approximately one-million-token context. They also describe PHOTON 35B A3B, with reported wins over Gemma 4 26B A4B in 21 of 26 benchmarks and up to 8.3× throughput. These are **Fujitsu-reported results**, not independent LEONES measurements. Hardware, concurrency, workload, quality thresholds, and baseline details must be checked before comparing them with other systems.

Primary sources:
- [Fujitsu announcement, 4 December 2026](https://global.fujitsu/en-global/pr/news/2026/12/04-02)
- [Fujitsu Tech Blog: Kozuchi Multi LLM Orchestrator](https://blog-en.fltech.dev/entry/2026/12/09/fujitsu-kozuchi-multi-llm-orchestrator-en)
- [PHOTON paper on arXiv](https://arxiv.org/abs/2512.20687)
- [Hugging Face Papers entry](https://huggingface.co/papers/2512.20687)

Historical headline figures, including claims of very large multi-query acceleration, should be attributed to the paper or Fujitsu and interpreted under their stated experimental setup. They are not portable performance guarantees.

### 19.2 PHOTON 35B A3B and the model/technology distinction

The expanded ecosystem includes the PHOTON 35B A3B model announcement. Keep three concepts separate:
1. the PHOTON hierarchical generation method;
2. a model trained or converted to use that method;
3. the runtime, adapters, and orchestration services used to serve it.

A model-level benchmark does not, by itself, establish that every PHOTON implementation or converter has equivalent behavior. Likewise, an implementation of the paper does not automatically reproduce Fujitsu's model quality or throughput.

### 19.3 Kozuchi, Takane, MAAF, and Multi LLM Orchestrator

The wider Fujitsu initiative map relevant to this audit includes:
- **Kozuchi:** Fujitsu's AI service/platform context in which PHOTON and orchestration capabilities are presented.
- **Takane:** enterprise-oriented model initiative; evaluate its role separately from the PHOTON architecture.
- **Multi AI Agent Framework (MAAF):** agent coordination and workflow composition.
- **Multi LLM Orchestrator:** selection and coordination of multiple models/services for a task.
- **Sovereign AI:** deployment, governance, and control requirements for organizations and jurisdictions.

For LEONES, these are architectural references for Cortheon and workflow planning, not dependencies or integrations already accepted. The key research question is whether routing and model selection improve task completion per unit cost while preserving verification and auditability.

### 19.4 OneCompression and adjacent Fujitsu research initiatives

The OneCompression technical audit is retained in section 18. The broader Fujitsu research landscape also includes:
- **Amalgamation AI for Vision:** combining vision capabilities and information sources.
- **Physical OS:** software/AI coordination for physical systems.
- **BRAIN** and **World Intelligence:** broader research directions referenced in Fujitsu's AI portfolio.
- **Multi-robot coordination:** orchestration across physical agents and devices.
- **Kozuchi roadmap (2.0–6.0):** evolving platform capabilities; individual roadmap claims require version-specific evidence.

These initiatives broaden the strategic context but do not imply that their code, models, or services are available for LEONES integration.

### 19.5 Security and infrastructure initiatives

The Fujitsu initiative map also includes:
- LLM Scanner and guardrails;
- AI Threat Hunting;
- Secure Inter-Agent Gateway;
- Confidential Computing;
- AI Computing Broker;
- MONAKA processors;
- AI-RAN and All Photonics Network.

Potential relevance is at the level of design patterns: model/backend brokering, secure inter-agent communication, confidential execution, and infrastructure-aware scheduling. No compatibility with the LEONES MSI, NASM runtime, or current Strata/TensorFold stacks is implied.

## 20. Additional community implementations and technical discussions

### 20.1 photon2 / IPC-PHOTON

[wrong-nebula/photon2](https://github.com/wrong-nebula/photon2) is described as a clean-room hierarchical cache implementation with a four-zone prefix compiler, a three-tier radix k8v4 cache, NVMe backing, PyTorch hooks, C11 kernels, and exact on-demand restoration.

It aligns with frozen-weight compression and dynamic retrieval. Its stated Apache-2.0 licensing must be checked at the exact commit and separately from dependencies, model artifacts, and datasets.

### 20.2 qwen4-photon-decision

[urawazakun/qwen4-photon-decision](https://github.com/urawazakun/qwen4-photon-decision) explores query-guided context compression for decision tasks, including a reported 384-slot representation for long rules and binary decisions.

Potential LEONES use: a research reference for Cortheon acceptance gates, policies, and constraints. Evaluation must include false positives/negatives, contradictory rules, robustness, and task-level correctness; slot count alone is not evidence of quality.

### 20.3 photon-nova

A post by @QWEASDQWEA45925 mentions photon-nova as an experimental converter/reimplementation combining PHOTON ideas and parts of Shino. No verifiable public repository was located in the research summarized here. Treat it as a lead to monitor, not as available code or an audited implementation.

### 20.4 Frozen-weight KV compression for Inkling-2-Small

Posts by @yu_ichi_suzuki describe lightweight KV-compression adapters added to selected long-range attention layers while keeping Inkling-2-Small 594B weights frozen. The author describes 8:1 compression, dynamic GPU/NVMe restoration, long-context concurrency, and needle-in-a-haystack results.

These are **author-reported claims** and have not been reproduced by LEONES. The precise hardware, memory accounting, test protocol, and quality criteria must be verified before treating them as benchmark evidence.

This direction is closely related to Lux, photon-plugin, and photon2: preserve base weights and learn or attach auxiliary compression/retrieval mechanisms.

### 20.5 Reimplementation cost and quality gap

The @rS_alonewolf discussion argues that reproducing PHOTON is constrained not only by runtime engineering but also by training scale and compute. It references 600M–1.2B parameter training, 8×H200, approximately 134B tokens, and a reported large perplexity degradation in an OpenPHOTON proof of concept despite KV reduction.

These values are claims in the cited discussion and must be checked against the paper, code, checkpoints, and exact configurations. The methodological conclusion is important: reducing KV slots is not a useful win if the resulting quality loss invalidates the task.

### 20.6 Licensing and legitimacy

Community discussions distinguish the license of an independent implementation from paper licenses, possible patents, trademarks, third-party contributions, model weights, and datasets. These are separate questions. A repository license does not automatically grant rights to every incorporated artifact or resolve patent questions. This report is not legal advice and does not mark any project LICENSE-CLEARED.

## 21. Reddit, Hugging Face, Kaggle, and Substack

### 21.1 Reddit

The research identified discussions in r/LocalLLaMA about hierarchical context/KV representation, PHOTON 35B A3B, implementation availability, benchmark comparability, and reproducibility, as well as r/singularity discussion of inference acceleration, throughput versus latency, speculative decoding, prefix reuse, and hierarchy-construction overhead.

Reddit is evidence of community questions and reception, not primary validation. Exact post permalinks were not retained in the source notes; this report therefore does not invent or attribute specific post URLs.

### 21.2 Hugging Face resources

The following Fujitsu resources were identified:
- [PHOTON paper entry](https://huggingface.co/papers/2512.20687)
- [agentic-rag-redteam-bench](https://huggingface.co/datasets/Fujitsu/agentic-rag-redteam-bench)
- [FieldWorkArena_Dataset](https://huggingface.co/datasets/Fujitsu/FieldWorkArena_Dataset)
- [FieldWork_Knowledge_Dataset](https://huggingface.co/datasets/Fujitsu/FieldWork_Knowledge_Dataset)
- [ForQA_Knowledge_Dataset](https://huggingface.co/datasets/Fujitsu/ForQA_Knowledge_Dataset)
- [ManufacturingRCA_Knowledge_Dataset](https://huggingface.co/datasets/Fujitsu/ManufacturingRCA_Knowledge_Dataset)
- [Kozuchi Mini SWE Agent — Qwen3.5-27B dataset](https://huggingface.co/datasets/Fujitsu/20260429_kozuchi-mini-swe-agent_qwen3.5-27b)

These are useful for agentic RAG, knowledge-intensive evaluation, security, and SWE automation. They are not PHOTON model weights or proof of a PHOTON runtime. Review each dataset card, access conditions, and license before use.

### 21.3 Kaggle

No Kaggle notebook, dataset, or benchmark was identified with sufficient confidence to connect it to PHOTON or the Fujitsu initiatives covered here. Record this as **no verifiable match located in this search**, not proof that none exists.

### 21.4 Substack

Secondary coverage identified includes ArXivIQ's PHOTON explainer and The State of Tech — European Edition (5 December 2026). Exact article permalinks were not preserved in the research notes; generic publication homepages should not be cited as if they were the specific articles. Use the paper and Fujitsu sources for primary technical claims.

## 22. LEONES synthesis: a layered research architecture

| Layer | Projects / initiatives | Research role |
|---|---|---|
| Model weights | OneCompression, QEP, LPCD, MDBF, AutoBit | Reduce parameter footprint and manage quantization error |
| Context representation | PHOTON, photon-experiment, PHOTON Rebuilt | Hierarchical representation and generation |
| KV and retrieval | Lux, photon-plugin, photon2, frozen-weight Inkling experiment | Compress, retrieve, and restore context |
| Recurrence | Recurloop, LoopCD, LEONES loops | Refine states and responses through additional passes |
| Planning | Multi LLM Orchestrator, MAAF, Cortheon | Decompose and route subtasks |
| Verification | verify-photon, gates, final branches | Measure fidelity, quality, and constraint compliance |
| Infrastructure | AI Computing Broker, MONAKA, local CPU/GPU | Allocate resources according to cost and capability |
| Security | Guardrails, RAG red-team datasets, gateways | Protect data, tools, and agents |

### 22.1 Integration hypotheses

- **PHOTON + LoopCD + Cortheon:** a more efficient context representation may reduce the cost of iterative work and verification branches. Measure total cost per completed task, not only inference tok/s.
- **PHOTON + Lux/photon2:** hierarchical context and exact retrieval may reduce resident memory. Define cache ownership and avoid duplicate compression layers.
- **OneCompression + PHOTON:** weight compression and context compression target different components of the footprint. Measure total memory, quality, latency, and conversion/decompression overhead.
- **MAAF/Orchestrator + Cortheon:** adaptive model selection and planning may determine which agent executes a task and which verification branches are justified. More models or branches do not automatically improve throughput.
- **Learned workflow policies:** record success, cost, latency, errors, and human intervention to improve future routing. Keep experience memory separate from model-weight modification.

### 22.2 Success metrics

The primary LEONES metric should remain completed-task productivity (for example, successful exits per hour), accompanied by:
- correct completion and acceptance rate;
- total token and model-call cost;
- task latency p50/p95;
- verification and rework time;
- peak physical RAM/VRAM;
- bytes read/written and cache traffic;
- number of loops and useful branches;
- human-intervention rate.

Do not claim a productivity improvement if higher exits/hour comes at a material loss of correctness or compliance.

### 22.3 Updated priorities

1. **Evaluation protocol:** verify-photon plus LEONES tasks, quality, physical memory, and cost per task.
2. **Cache/retrieval audit:** Lux, photon-plugin, and photon2.
3. **Architectural fidelity:** photon-experiment contrasted with PHOTON Rebuilt/openphoton.
4. **Orchestration:** assess Multi LLM Orchestrator/MAAF as design references for Cortheon.
5. **Weight compression:** OneCompression, starting with algorithms whose code and license are clear.
6. **Recurrence:** compare Recurloop with current loops using memory/latency ablations.
7. **Decision models:** qwen4-photon-decision as a gate research case, not an accepted component.

Keep the LEONES operating rule: GitHub-first for research and documentation; use the MSI only for essential, scoped validation.

## 23. X.com reference register

The following direct links are retained as sources for their authors' statements. They are not independent validation of the claims.

1. @rS_alonewolf — training cost and reproduction quality discussion: https://x.com/rS_alonewolf/status/2130301877241954329
2. @kusurichan_ — PHOTON Rebuilt licensing/research discussion: https://x.com/kusurichan_/status/2130261681356124426
3. @yu_ichi_suzuki — frozen-weight Inkling-2-Small experiment: https://x.com/yu_ichi_suzuki/status/2129932068402741601
4. @yu_ichi_suzuki — additional technical details: https://x.com/yu_ichi_suzuki/status/2129932244630520271
5. @Naritaasah1 — PHOTON Rebuilt license announcement: https://x.com/Naritaasah1/status/2130279250465055023
6. @QWEASDQWEA45925 — photon-nova mention: https://x.com/QWEASDQWEA45925/status/2130224414591795246
7. @hazingvoid01 — licensing/reimplementation discussion: https://x.com/hazingvoid01/status/2130297622380581014
8. @Naoki_Kouda — comments on KV/compute reduction: https://x.com/Naoki_Kouda/status/2130310688287637992

## 24. Evidence status after the expanded update

- **REVIEWED:** expanded documentary comparison, including the Fujitsu ecosystem and community material.
- **CLONED:** evidence for the original ten local repositories remains as recorded in the earlier inventory; additional community projects are not automatically considered cloned.
- **TESTED:** no new execution or runtime validation is claimed.
- **MEASURED:** no new LEONES hardware measurements are claimed.
- **LICENSE-CLEARED:** no; legal and dependency review remains open.
- **INTEGRATION-ACCEPTED:** no.
- **Decision:** retain the expanded map as a research guide. Prioritize source audits and a common evaluation protocol before proposing changes to Strata, TensorFold/LoopCD-Cortheon, or LLM.asm.

