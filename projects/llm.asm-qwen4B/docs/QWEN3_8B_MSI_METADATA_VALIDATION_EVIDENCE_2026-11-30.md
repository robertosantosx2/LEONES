# Qwen3-8B CPU-only validation — MSI evidence

**Date:** 2026-11-30  
**Status:** PASS — software, metadata, native validator and build gates only  
**Branch:** `research/llm-asm-qwen8b-2026-11-30`

## Reproducible scope

The detached MSI runner completed with `STATUS=PASS` and `EXIT_CODE=0`.

- LEONES commit: `7c49f11176e667da3723c448c6ec8a975cc4d6f1`
- Pinned upstream snapshot: `48feccbfd57cb669440f31ff64958d95bb8b848e`
- CPU-only execution: `CUDA_VISIBLE_DEVICES` empty; no accelerator used.
- Metadata-only Qwen3-8B HTTP Range preflight: PASS.
- Safetensors weight payload downloaded: **0 bytes**.
- Python tests: PASS.
- Native validator: PASS.
- Both upstream patches applied: PASS.
- Linux patched builds: PASS.
- Bare-metal compile/link builds: PASS, `FAST_Q8=1` and `FAST_Q8=0`.
- Runner exit code: 0.

Summary SHA-256 recorded by runner:
`d77166e21dc2f770e94b0a00740668a3d8f13ab6dd93fb5dcbc806a57d804118`

## Evidence interpretation

This establishes that the pinned source/patch set passed the recorded software checks on the MSI, including the metadata-only checkpoint inventory gate and native validator/build checks. It **does not** establish a real Qwen3-8B export, inference, logits parity, tokenizer parity against an exported model, performance, memory residency, or viability at any context length.

## Next blocking gates

1. Explicit native guard fixtures for untied LM-head: valid canonical placement, zero/misaligned offset, noncanonical placement, out-of-file extent, overflow, and final file extent.
2. CI for those fixtures and build variants.
3. Exporter end-to-end testing against synthetic untied tensor fixtures with streaming bounded-memory checks and transactional failure behavior.
4. Independent numerical/logits parity before any model payload is acquired.
5. Only after gates 1–4, discuss acquiring real checkpoint weights.

No model weights were downloaded during this validation.