# Qwen4-35B-A3B Quantization Study — MSI Thin 15 B12UC

**Date:** 2026-12-22  
**Status:** RESEARCH / RECOMMENDATION — NOT HARDWARE-VALIDATED  
**Target:** MSI Thin 15 B12UC

## 1. Objective

Select practical Qwen4-35B-A3B quantization candidates for the user's MSI laptop, balancing model fidelity, memory pressure, inference stability, and throughput.

## 2. Target hardware

- CPU: Intel Core i7-12650H (10 cores / 16 threads)
- GPU: NVIDIA GeForce RTX 3050 Laptop, 4 GiB VRAM (GA107M, SM 8.6)
- System memory: approximately 14.8 GiB
- Swap: 32 GiB
- CUDA driver: 13.0; CUDA toolkit: 13.4

The model is a mixture-of-experts architecture. Its active-parameter count per token must not be confused with the memory needed to store/load its full parameter set. A 4 GiB GPU cannot hold the full model; practical inference therefore depends on CPU/RAM residency, selective GPU offload, and runtime memory management. Swap is not a substitute for adequate working memory.

## 3. Reference material

- Kaitchup, **Qwen4-35B-A3B Quantization Guide**: https://kaitchup.substack.com/p/qwen4-35b-a3b-quantization-guide

The guide is the external comparative reference for quantization quality and efficiency. Its reported results should not be treated as measurements on this MSI: hardware, runtime, context length, offload policy, and workload can materially change the outcome. Full per-quantization benchmark details may require access to the article's subscriber-only material.

## 4. Recommended candidates

### A — Current baseline (recommended starting point)

- Main model: `Qwen4-35B-A3B-GSQ-RCO-IQ3_XXS-trunk40.gguf`
- PLE/ngram model: `Qwen4-35B-A3B-ngram-IQ4_NL.gguf`
- Runtime: Strata, with selective GPU offload and CPU residency for the remaining weights.

This is the most defensible starting configuration because it matches the artifacts already present in the user's Qwen4/Strata workflow. It is a baseline to measure, not a claim that IQ3_XXS is universally the highest-quality choice.

### B — Quality-oriented comparison

- Main model: GSQ-RCO IQ3_S, if a compatible artifact is available and fits the memory budget.
- PLE/ngram: retain IQ4_NL initially.

Measure actual peak RAM/VRAM, load time, prefill/decode throughput, and task quality before adopting it. A larger quantization can increase memory pressure enough to reduce practical throughput or stability on this host.

### C — Lower-memory fallback

Keep the existing IQ3_XXS baseline and reduce context/KV-cache pressure and GPU offload if necessary. Move to a more aggressive low-bit quantization only if the baseline cannot run reliably within the available memory; validate quality degradation explicitly.

## 5. Decision matrix

| Candidate | Role | Current decision |
|---|---|---|
| GSQ-RCO IQ3_XXS + PLE IQ4_NL | Practical baseline | Keep; measure |
| GSQ-RCO IQ3_S + PLE IQ4_NL | Quality-oriented comparison | Test if compatible artifact and memory budget permit |
| More aggressive low-bit variant | Memory fallback | Defer; quantify quality loss |
| Q4-class full-model quantization | Higher-memory option | Not a practical first choice on this 4 GiB VRAM / 14.8 GiB RAM host without evidence of adequate system-memory headroom |

## 6. Required validation before changing the default

Run all candidates under the same Strata build, prompt set, context length, sampling parameters, and offload policy. Record:

1. Exact model and PLE file names, hashes, and quantization metadata.
2. Successful load and sustained inference; no OOM, swap thrashing, or silent fallback.
3. Peak system RAM, VRAM, and swap use.
4. Prefill and decode tokens/s, plus time-to-first-token.
5. Quality on a fixed deterministic task set covering reasoning, coding, instruction following, and multilingual output.
6. Repeated-run stability and output validity.

Do not compare quality from different prompts or sampling configurations. Keep raw logs and machine-readable results with the evidence.

## 7. Conclusion

**Retain GSQ-RCO IQ3_XXS + PLE IQ4_NL as the MSI baseline.** The next useful experiment is a controlled IQ3_S comparison, not an immediate replacement. The final choice must be determined by measurements on the MSI with Strata; the article's general results alone do not establish the best quantization for this machine.

**Evidence classification:** literature-informed recommendation; no new MSI runtime, quality, or performance validation was performed for this study.
