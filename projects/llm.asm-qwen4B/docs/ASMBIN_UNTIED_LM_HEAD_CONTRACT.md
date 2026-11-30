# ASMBIN contract: tied and untied Qwen3 LM heads

**Status:** provisional implementation candidate in the Qwen3-8B CPU-only branch; upstream compatibility is not yet confirmed  
**Scope:** x86-64 CPU exporter, validator and Linux runtime  
**Upstream reference:** [llm.asm PR #28](https://github.com/alesha-pro/llm.asm/pull/28)

## 1. Existing header facts

The current 128-byte header is packed as:

`<4s9I2f4I7Q8s` (the first eight bytes of the old reserved tail are now `off_lm_head`)

Relevant fields:

| Field | Offset | Size |
|---|---:|---:|
| flags | 60 | 4 |
| off_tokenizer | 64 | 8 |
| off_embed | 72 | 8 |
| off_layers | 80 | 8 |
| layer_stride | 88 | 8 |
| off_final_norm | 96 | 8 |
| file_size | 104 | 8 |
| `off_lm_head` | 112 | 8 |
| reserved | 120 | 8 |

Current flags: `FLAG_TIED_EMB=1`, `FLAG_QK_NORM=2`, `FLAG_FP16_SCALES=4`. Existing v1/v2 tied artifacts set the tied flag and leave all 16 reserved bytes zero.

## 2. Proposed additive representation

Reuse the first 8 bytes of the reserved header tail as `off_lm_head: uint64` at byte offset 112. Keep bytes 120–127 reserved and zero.

Semantics:

| Model | `FLAG_TIED_EMB` | `off_lm_head` | Runtime pointer |
|---|---:|---:|---|
| Tied | 1 | 0 | `off_embed` |
| Untied | 0 | nonzero | `off_lm_head` |

This is an additive extension to the existing 128-byte header and does not move any existing section. The LEONES branch now implements the field in its Python writer, Python validator and native NASM validator, and includes a provisional Linux runtime patch based on upstream PR #28. The upstream main branch does not yet contain this support; the implementation remains provisional until CI validation and maintainer confirmation.

For Qwen3-8B, `lm_head.weight` is an independent Q8_0 matrix with logical shape `[vocab_size, hidden_size]`. It is not interchangeable with `model.embed_tokens.weight`.

## 3. Physical layout

Keep the existing sections in their current order:

1. 128-byte header
2. tokenizer section
3. embedding matrix
4. transformer layers
5. final RMSNorm vector
6. optional untied LM-head matrix

For tied models, no section is appended and `off_lm_head=0`; the emitted bytes must remain identical to the existing tied-model output.

For untied models:

- align `off_lm_head` to 64 bytes;
- append exactly `vocab_size × row_bytes(hidden_size, scale_dtype)` bytes;
- quantize each row using the same Q8_0 block convention as embeddings;
- pad the final file to 64-byte alignment;
- update `file_size` to the actual final file size.

For the existing row-split format:

`row_bytes(K, v1) = K + (K / 32) × 4`

`row_bytes(K, v2) = K + (K / 32) × 2`

These expressions require positive `K` divisible by 32 and within `Q8_MAX_K`.

## 4. Validation requirements

The Python validator and native NASM validator must independently enforce:

1. Tied flag set implies `off_lm_head == 0`.
2. Tied flag clear implies `off_lm_head != 0`.
3. `off_lm_head` is 64-byte aligned and at least the header size.
4. Compute row bytes and total tensor bytes with checked 64-bit arithmetic.
5. The LM-head range lies entirely inside the file.
6. The LM-head range starts after the final norm and does not overlap tokenizer, embeddings, layers, or any other section.
7. The declared file size equals the actual file size.
8. Bytes 120–127 remain zero.
9. Unknown flags remain rejected.
10. Malformed, truncated, overflowed, misaligned and overlapping layouts fail closed.

The runtime must select the embedding pointer for tied models and the independent LM-head pointer for untied models. It must never silently load an untied model while projecting logits through embeddings.

## 5. Streaming exporter requirements

The exporter must not materialize the full `lm_head.weight` tensor or a second full quantized copy in RAM.

- Inspect shape/dtype/offset metadata before writing.
- Stream rows/chunks from the relevant Safetensors shard.
- Quantize one bounded row chunk at a time.
- Release mapped tensor views/chunks deterministically.
- Include all input shard hashes and output hash in the manifest.
- Write to a temporary file; validate before atomic publication.
- Preserve any existing destination if export fails.

For `tie_word_embeddings=false`, require `lm_head.weight` and exact shape `[vocab_size, hidden_size]`. For `tie_word_embeddings=true`, retain the existing optional exact-equality check when a separate `lm_head.weight` is present.

## 6. Required synthetic fixtures

- tied model, no explicit LM-head tensor;
- tied model with exact duplicate LM-head tensor;
- tied model with mismatching LM-head tensor (reject);
- untied model with independent LM-head tensor (accept);
- untied model missing LM-head tensor (reject);
- wrong LM-head dimensions/dtype (reject);
- zero offset for untied model (reject);
- nonzero offset for tied model (reject);
- unaligned, overflowing, truncated and out-of-file LM-head ranges (reject);
- LM-head overlapping final norm or another tensor (reject);
- v1 and v2 scales;
- byte-for-byte regression for existing tied 0.6B fixture and representative 4B artifact.

## 7. CPU-only acceptance gates

All exporter, validator, runtime, correctness and performance checks run on x86-64 CPU. CPU SIMD is allowed. GPU, CUDA and accelerator paths are excluded.

The acceptance order is:

1. metadata and shape audit;
2. Python structural tests;
3. native NASM structural tests;
4. tied-model byte-for-byte regression;
5. untied synthetic export and validation;
6. runtime pointer-selection and output-matrix correctness;
7. reference-logit comparison;
8. only then, real Qwen3-8B export and a bounded CPU smoke test.

A successful file parse or model load alone is not sufficient. The runtime must demonstrably use the independent LM head and produce reference-consistent logits.

## 8. Implementation status in LEONES

- `tools/asmbin_stream_writer.py` now streams an untied `lm_head.weight` after final RMSNorm in bounded row chunks and writes `off_lm_head` at byte 112; tied outputs keep the flag and zero offset. A missing `tie_word_embeddings` field retains the legacy tied default; an explicit non-boolean value is rejected.
- `tools/asmbin_validate.py` and `tools/asmbin_validate.asm` validate tied/untied flag-offset consistency, alignment, canonical placement, size arithmetic, range and file end.
- Synthetic Python tests cover tied and untied headers and writer output; the writer's native-validator path is exercised by the existing upstream Linux CI job when its runner is available.
- `patches/upstream-untied-lm-head-runtime.patch` adds `CTX_LMHEAD_PTR` in the unused tail of the 384-byte context and directs logits projection to that pointer. It is applied after the existing model-init guard patch in the research CI workflow.
- GitHub Actions run 46412634724 passed 72 Python tests, both metadata preflights, patch application, native NASM validation, transactional writer tests and Linux/bare-metal builds for `FAST_Q8=1` and `FAST_Q8=0`. MSI validation, real Qwen3-8B export, inference and reference-logit parity remain pending.

## 9. Upstream alignment questions

Before implementing the final binary contract, confirm with the maintainer:

- whether PR #28's `off_lm_head` at byte 112 and `CTX_LMHEAD_PTR` are the canonical upstream names and offsets;
- whether the extension should remain within ASMBIN v1/v2 or require a new version/feature flag;
- how the native validator will distinguish old tied files from new untied files;
- whether #56/#57 are expected to be updated in place or superseded by follow-up PRs.

Until these questions are resolved and the CI/runtime gates pass, this is a provisional LEONES implementation candidate, not an upstream format guarantee or a support claim.
