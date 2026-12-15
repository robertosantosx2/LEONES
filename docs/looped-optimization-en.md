# Looped Optimization

**Technical report** on optimization techniques for *looped* language models (recurrent depth / model-loop).

**Date:** 15 December 2026  
**Primary sources (original prompt):**

- Minseo Kim thread (2DSD): https://x.com/minseokim0525/status/2123533353823662556
- Final-Loop Mixtures paper: https://arxiv.org/html/2612.04683v1
- LoopCD-Cortheon: https://github.com/Maxrio9/loopcd-cortheon?v=1

---

## 1. Context: looped models

*Looped language models* reuse a block of layers multiple times per token. They gain **computational depth** without increasing the number of stored parameters. Every extra loop, however, multiplies decoding latency and KV-cache size/read cost linearly.

Recent examples: Ouro (ByteDance), Dory1.0-4B (NVIDIA), Inkling 2 Mini (Thinking Machines Lab), GLM-5.4, and the retrofit **Qwen4-35B-A3B Looped** (Jason Titus).

---

## 2. Minseo Kim’s contribution — 2DSD

**2DSD: Two-Dimensional Speculative Decoding for Looped Language Models**  
Authors: Minseo Kim, Arnav Chavan et al. (UC Berkeley / SqueezeAILab)  
Code & models: https://github.com/SqueezeAILab/2DSD  
Paper: https://github.com/SqueezeAILab/2DSD/blob/main/paper/2DSD.pdf

### Problem it solves
Each loop adds KV-cache and per-loop latency. Classical speculative decoding only speculates along the *token* axis. Looped models expose a second axis: *depth* (loops).

### Proposal
2DSD combines speculation along two axes:

1. **Tokens**: a block drafter (DFlash / DFlash-2) proposes several future tokens.
2. **Depth (loops)**: starts processing later tokens from early-loop predictions (inspired by LoopSpec).

The schedule (review at $r_1$, *fork* at $r_2$ on disagreement, final verification at the last loop $R$) is **lossless**: it preserves exactly the target model’s greedy outputs and sampling distribution.

It also introduces **last-loop KV sharing** (with a local window for in-flight tokens) and, when needed, light self-distillation.

### Key results
- Up to **7.64×** (geometric mean over 7 benchmarks) greedy throughput vs native AR on H100; up to ~8.56× on L40S/A100.
- KV sharing matters most at long context (on Ouro-2.6B the speedup *rises* from ~6.6× to 8.3× when going from 2k to 32k tokens thanks to sharing).
- Works with Ouro-1.4B/2.6B, Dory1.0-4B and Inkling-2-Mini (variable-loop).

---

## 3. Final-Loop Mixtures (arXiv:2612.04683)

**Loop Deeper or Branch Wider? Final-Loop Mixtures for Looped Language Models**  
Jonathan Williams, Wenhao Chai, Esin Tureci, Karthik R. Narasimhan (Princeton)  
https://arxiv.org/html/2612.04683v1 / https://arxiv.org/pdf/2612.04683v1

### Core idea
Instead of adding one more sequential loop, **branch the last loop in parallel**:

- The first $L-1$ loops run once.
- The last loop runs $K$ times in parallel (plain state + learned offsets).
- A learned gate mixes the next-token predictions.

With $K=2$, training cost per token equals a plain $L+1$-loop model. Direct comparison shows the mixture is usually **better** (especially as models get deeper), generates faster (14–29 % less time per token at batch size 1), and gains concentrate on hard/rare tokens.

---

## 4. LoopCD-Cortheon

https://github.com/Maxrio9/loopcd-cortheon

Practical stack aimed at **local reasoning models**:

- **LoopCD-Logits**: trims silent/runaway internal thinking loops inside the engine.
- **Gated Cortheon**: routing + sandboxed verification (Python / SymPy / Z3 / code).
- **Patch 0050**: rescues stray tool calls.

On paired benchmarks (Inkling 2 Mini) it raises the rate of solved tasks (especially hard coding and math) and cuts time/tokens in agent loops, while raw decode speed drops modestly (11–18 %). It acts more on *reasoning behaviour* and verification than on pure decoding architecture.

---

## 5. Combining the techniques — expected gains

| Technique              | Main target                                       | Complementarity                            |
|------------------------|---------------------------------------------------|--------------------------------------------|
| **2DSD**               | Decode latency + KV memory in looped models       | Makes extra loops “cheap”                  |
| **Final-Loop Mixture** | How to spend extra compute (branch vs deeper loop)| Improves base looped model quality/efficiency |
| **LoopCD + Cortheon**  | Useless thinking loops + answer verification      | More correct answers, fewer tokens         |

**Promising combinations:**

- **Final-Loop Mixture + 2DSD**: a stronger looped model that also decodes 5–8× faster with lower KV.
- **2DSD + LoopCD/Cortheon**: 2DSD speeds up token generation; LoopCD stops thinking loops; Cortheon verifies. Result: more correct answers, faster, with fewer total tokens.
- Triple combination: the ideal profile for local reasoning/coding agents.

---

## 6. Applying them to Qwen4-35B-A3B Looped

**Qwen4-35B-A3B Looped** (Jason Titus / sliderforthewin and ports) is a *retrofit*: a small adapter (~23–24 MB, v2.2 with no layer LoRAs) that runs middle layers 12–27 two or three times per token on the frozen base model (prelude + looped core + coda).

### Expected impact of each technique

1. **2DSD**  
   Directly applicable. Expect a large speedup (likely 3–6× or more) over the looped model’s native AR decode, lowering the cost of running T=3. KV sharing is especially useful for an MoE of this size.

2. **Final-Loop Mixture**  
   Requires retraining/adapting the adapter. Instead of (or in addition to) a third sequential pass, branch the last core pass. According to the paper this usually yields better quality for the same training compute and generates faster.

3. **LoopCD + Cortheon**  
   Already demonstrated on similar models (Inkling). Should cut useless thinking loops, raise the rate of hard problems solved, and reduce tokens/wall time on agentic tasks.

**Practical summary:** 2DSD + LoopCD would turn the cost of T=3 from “~2× slower” into something much closer to (or even better than, in effective wall time) the base model, with lower KV and higher verified accuracy.

---

## 7. References and links

| Resource | URL |
|----------|-----|
| 2DSD thread (Minseo Kim) | https://x.com/minseokim0525/status/2123533353823662556 |
| Final-Loop Mixtures paper | https://arxiv.org/html/2612.04683v1 |
| LoopCD-Cortheon | https://github.com/Maxrio9/loopcd-cortheon |
| 2DSD code | https://github.com/SqueezeAILab/2DSD |
| 2DSD paper (PDF) | https://github.com/SqueezeAILab/2DSD/blob/main/paper/2DSD.pdf |
| 2DSD HF collection | https://huggingface.co/collections/minseo25/2dsd |
| Qwen4-35B-A3B Looped (v2.2) | https://huggingface.co/sliderforthewin/Looped-Qwen4-35B-A3B |

---

*Report generated for LEONES — Local Ecosystem of Open Neural Expert Systems.*
