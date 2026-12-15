# SGF: Foundational Work and the Basis of Our Implementation

**Date:** 15 December 2026  
**Scope:** references used before starting SGF-RS and the subsequent engine-integration work.  
**Nature:** technical synthesis of public sources. Results attributed to their authors are not an independent reproduction by LEONES.

## Executive summary

The Semantic Gravity Fields (SGF) work we undertook starts from two complementary, but not equivalent, references:

1. **Curtis Siemens, _Fixed Memory, Long Context: Semantic Gravity Fields for Unmodified Language Models_**, a research paper published as arXiv:2612.17084.
2. **Kyle “esSOBi” Stone, the data2json/sgf repository**, a clean-room open-source implementation in PyTorch. It is not a second academic paper, but an independent engineering implementation of the ideas in Siemens’s paper.

The paper provides the hypothesis and conceptual architecture: replace the unbounded growth of the KV cache with a fixed-size resident state, preserve exact details outside that state, and retrieve them when needed. Stone’s implementation provides a concrete engineering reference, with a preallocated GPU field, hybrid attention-layer handling, and orbital memory with KV retrieval.

Our decision was not to turn either reference into a dependency or simply attempt to reproduce their results. SGF-RS was developed as an independent Rust implementation, prioritizing invariants, verifiable data structures, exact identity, and separation between semantic representation, residency policy, and physical lifecycle.

## 1. Original paper: Curtis Siemens

**Title:** _Fixed Memory, Long Context: Semantic Gravity Fields for Unmodified Language Models_  
**Author:** Curtis Siemens  
**Reference:** [arXiv:2612.17084](https://arxiv.org/abs/2612.17084)  
**Version consulted:** v1, submitted on 10 December 2026.

### Problem and core idea

In a conventional Transformer, the KV cache grows with every token read. As the history grows, so does the memory required to retain keys and values, as well as the cost of attending to that history. Common alternatives—more memory, context extension through training, sliding windows, or external retrieval—make different trade-offs.

Siemens proposes Semantic Gravity Fields as a replacement for the KV cache in pretrained models, without modifying or retraining those models.

SGF maintains a fixed-size resident representation of the processed history. It does not merely retain the most recent tokens or simply discard older ones: it incorporates the history into the field and compresses information through semantic structures.

The architecture is complemented by **Orbital Memory**, external storage that preserves exact details that may be needed later. When a query requires those details, **Orbital Recall** retrieves them and brings them back into the model’s context.

At a functional level, the proposal separates:

- **Resident state:** a bounded representation of the history, suitable for remaining in main memory and GPU memory.
- **Semantic compression:** organization of historical information into field structures rather than relying exclusively on age-based eviction.
- **Orbital memory:** preservation of exact details outside the resident field.
- **Orbital recall:** selection and reinsertion of retrieved information when a query needs it.
- **Active context:** recent and retrieved information used by the model in its next inference operation.

The paper develops semantic representation mechanisms—including anchors and wells—and addresses the positional frame so the model can operate with bounded positions within its trained range. The goal is to ensure that the effective history length does not force the resident state to grow proportionally.

### Results reported by the paper

The work evaluates Gemma 4 E2B, a model with approximately 2 billion effective parameters, trained with a 128K context.

| Context length | Reported RULER score |
|---:|---:|
| 128K | 87.1 |
| 1M | 86.3 |
| 2M | 80.7 |
| 4M | 82.4 |

The paper states that resident state remains at approximately **19 MB** from 4K to 4M tokens. It also reports two 20,000-turn conversations, of 8.4M and 9.2M tokens, and an evaluation of 424 questions about facts mentioned in passing in a four-year, two-million-token conversation, with 71% correct answers for E2B when using *thinking*.

These figures are results reported by the paper’s author. They have not been independently reproduced or verified by LEONES or SGF-RS.

### Limits on interpretation

- The results apply to the models, tasks, protocols, and conditions described in the paper; they should not automatically be extrapolated to other engines or architectures.
- A small resident memory footprint does not mean that storage, reading, search, retrieval, or rehydration costs disappear.
- Exact retrieval depends on Orbital Memory preserving the required detail and on the model correctly using the retrieved material.
- The paper identifies the method as *patent pending*. The public reference is not equivalent to a complete, reusable official implementation.

## 2. Clean-room implementation: Kyle “esSOBi” Stone

**Author:** Kyle “esSOBi” Stone  
**Repository:** [github.com/data2json/sgf](https://github.com/data2json/sgf)  
**Declared basis:** clean-room implementation of Siemens’s paper.  
**Technology:** Python, PyTorch, and Triton.  
**License stated in the repository:** Apache-2.0.

### Purpose

The repository turns SGF’s general ideas into a concrete experimental implementation. Its value as an engineering reference is that it shows how to approach memory reservation, hybrid attention, the positional frame, and exact information retrieval without depending on an official implementation of the paper.

The repository itself states that certain components are clean-room approximations, not a literal reproduction of every internal detail of the paper. In particular, the slot budget is derived from the published tables, while the pairwise merge cost, surprisal write gate, and recall scorer are implemented as independent approximations.

### Main technical decisions

1. **Preallocated GPU field:** reserves a fixed-size structure so resident memory does not grow with every token.
2. **Hybrid attention:** for Qwen3.5-0.8B, it intervenes only in the six full_attention layers identified by the project (indices 3, 7, 11, 15, 19, and 23). Gated DeltaNet linear_attention layers retain their native recurrent and convolutional states.
3. **Bounded RoPE frame:** uses bounded position mapping through torch.cummax, rather than allowing positions presented to the model to grow indefinitely.
4. **Orbital memory:** combines an in-RAM inverted index and LRU policy with SQLite3 WAL persistence.
5. **Admission and retrieval:** uses novelty/surprisal signals and staged retrieval to select historical information.
6. **KV rehydration:** reinserts retrieved candidates through prefill using the model’s shared weights, without injecting retrieved text directly into the user prompt.

### Results stated in the README

For Qwen/Qwen3.5-0.8B, the README describes a **16.63 MB** resident KV cache from 16K to 1,048,576 tokens, with approximately −0.014 MB of drift in PyTorch allocated memory over that interval. One million tokens is four times the model’s native positional limit of 262,144 tokens, as stated by the README.

The repository also publishes orbital-recall experiments, unseen-format evaluations, comparisons against full attention and RAG, 512K and 1M scaling tests, and an experimental integration with the vLLM V1 backend.

These figures must not be conflated with the paper’s results: **16.63 MB and the Qwen3.5-0.8B experiment belong to Stone’s implementation; approximately 19 MB and the Gemma 4 E2B RULER scores belong to Siemens’s paper.** They involve different models, implementations, and protocols.

The README results are reported by the repository maintainer. They are not an independent reproduction by LEONES and should not be interpreted as a performance guarantee on another GPU, model, or mobile device.

## 3. Comparison of the two references

| Dimension | Siemens: paper | Stone: implementation |
|---|---|---|
| Type of work | Research paper | Clean-room software repository |
| Contribution | SGF architecture and evaluation | Experimental PyTorch/Triton implementation |
| Resident memory | Fixed-size field | Preallocated GPU field |
| Compression | Semantic representation of history | Independently implemented merge heuristics |
| Exact memory | Orbital Memory | RAM index/LRU and SQLite WAL |
| Retrieval | Orbital Recall | Staged retrieval and KV rehydration |
| Highlighted model | Gemma 4 E2B | Qwen3.5-0.8B |
| Highlighted figure | ~19 MB; RULER up to 4M | 16.63 MB; experiment up to 1M |
| Evidence type | Results reported in the paper | Results and benchmarks published by the repository |

## 4. What we adopted as principles and what we built independently

The two references helped us identify useful principles:

- Keep the resident-memory budget bounded.
- Avoid making historical memory depend solely on a sliding window.
- Separate approximate semantic representation from exact fact preservation.
- Retrieve exact details on demand.
- Treat the positional frame as part of the model-integration contract.
- Account for differences between global-attention layers and recurrent layers in hybrid architectures.

However, we did not adopt the authors’ figures as proven facts about our implementation. Nor did we assume that a semantic structure can represent every original key and value without loss.

### Our SGF-RS line of work

We developed SGF-RS as an independent Rust project. The prototype is organized around:

- A fixed-capacity vector field.
- An exact, bounded recent window.
- An append-only store of exact source records.
- Lexical write and retrieval policies.
- A synthetic attention reference and research benchmarks.

Two complementary subsystems were developed around it:

- **APP:** access and residency policy, with request ordering and multi-tier cache simulation.
- **CoRE:** authority over physical lifecycle, replicas, generations, transfers, and evictions.

This separation is deliberate: a semantic representation must not be confused with the physical identity of a KV page. A centroid may approximately represent a set of heterogeneous keys; it is not an original page and cannot automatically reconstruct its exact KV.

### What has not yet been demonstrated in SGF-RS

The prototype is not an inference runtime or a production replacement for a KV cache. We have not yet demonstrated:

- K/V extraction from a real model.
- RoPE/frame adaptation by layer and head.
- Complete integration with GQA/MQA and hybrid models.
- Exact causal KV restoration.
- Operational GPU kernels.
- Benchmarks with real models and generation-quality evaluation.
- Live integration with TensorFold’s allocator or physical lifecycle.

The CoRE/APP contracts and replay harnesses are engineering and invariant-validation steps; they are not equivalent to inter-process transport or actual GPU-memory control.

## 5. Conclusion

The relationship between the references and our work can be summarized as follows:

- **Siemens provided the architectural hypothesis:** a fixed-size resident semantic field, accompanied by exact storage and orbital retrieval.
- **Stone provided an engineering reference:** a clean-room implementation showing concrete decisions for GPU memory, hybrid attention, bounded positions, and KV rehydration.
- **SGF-RS represents a third, independent line:** a Rust implementation focused on invariants, traceability, exact identity, and safe contracts between semantic memory, residency policy, and physical memory.

The technical conclusion is not that SGF-RS has reproduced Siemens’s or Stone’s results. It is that we have turned part of the conceptual architecture into independent, verifiable components and prepared contracts for future integration with a real engine.

The next substantive validation requires instrumenting a real engine, observing its KV-page lifecycle, and measuring both retrieval cost and generation quality. Until those stages are complete, the figures from the two foundational works must remain attributed to their respective authors.

## Primary sources

1. Curtis Siemens, [arXiv:2612.17084 — _Fixed Memory, Long Context: Semantic Gravity Fields for Unmodified Language Models_](https://arxiv.org/abs/2612.17084).
2. Kyle “esSOBi” Stone, [the data2json/sgf repository](https://github.com/data2json/sgf), especially its [README](https://github.com/data2json/sgf/blob/main/README.md).
3. [SGF-RS](https://github.com/robertosantosx2/sgf-rs), the independent Rust implementation developed in this project.
