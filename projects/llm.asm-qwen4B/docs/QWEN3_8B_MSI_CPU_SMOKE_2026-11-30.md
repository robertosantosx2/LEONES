# Qwen3-8B Linux CPU-only smoke — 2026-11-30

## Result

**PASS** — real Qwen3-8B ASMBIN v2 artifact exported and loaded by the patched Linux x86-64 CPU-only inference runtime. The smoke generated one token successfully.

This validates the provisional untied-LM-head implementation path for a minimal runtime smoke only. It does not establish upstream format compatibility, logits parity, answer quality, sustained throughput, or bare-metal loading above 4 GiB.

## Reproducibility

- LEONES branch: `research/llm-asm-qwen8b-2026-11-30`
- LEONES tested commit: `b1fcac62400f42e882b460dacff2c0415f19ee9b`
- Upstream `alesha-pro/llm.asm` commit: `48feccbfd57cb669440f31ff64958d95bb8b848e`
- Checkpoint: `Qwen/Qwen3-8B`
- Pinned checkpoint revision: `e8bbd8252970581ea5b08b6a5b3e668adaf3161a`
- ASMBIN artifact: `qwen3-8b-q8_0.asmbin`
- Artifact size: `8,713,535,680` bytes
- Artifact SHA-256: `7ec60f1784797259fad13e13339f342a9fb84881cc9dd6ac4513b7777d0a5c5f`
- Export manifest SHA-256: `cc34186ab18de4404fe5afa28644b017f90596de8d30cc526809b2fc283ff391`
- Smoke summary SHA-256: `6eb1c3d8f71394e4080e5c1b0ee6fcce6f240fa76e7dfe356b2f88c7479ae55e`

## Runtime configuration and observed output

- Backend: Linux x86-64 CPU-only; no GPU/accelerator path
- Build: `make inference FAST_Q8=0`, NASM + linker successful
- Context: 128
- Maximum generated tokens: 2
- Threads: 4
- Runtime output included `READY`
- `GEN_TOKENS:45578`
- Prefill: 20 tokens / 20,093.70 ms = 1.00 tok/s
- Decode: 1 token / 233.43 ms = 4.28 tok/s
- Peak RSS: 7,869,304 KiB
- Major faults: 28,728
- Elapsed: 20.43 s
- Exit: 0
- State: `STATUS=PASS`, `EXIT_CODE=0`

The runtime process had exited when the result was collected.

## Follow-up: bounded functional inference

A second MSI run extended the one-token smoke to a 64-token Spanish generation. It completed with `STATUS=PASS`, `EXIT_CODE=0` using the same model artifact SHA-256 `7ec60f1784797259fad13e13339f342a9fb84881cc9dd6ac4513b7777d0a5c5f`.

- LEONES runner commit: `d8ddabe97a17912d55b244e485f413b6c319ebff`; upstream: `48feccbfd57cb669440f31ff64958d95bb8b848e`.
- Context 512; 4 CPU threads; 64 generated tokens.
- Prefill: 51 tokens / 30,354.73 ms = **1.68 tok/s**.
- Decode: 64 tokens / 18,891.93 ms = **3.33 tok/s**.
- Peak RSS: **7,891,476 KiB**; major faults: **69,906**; elapsed: **49.38 s**.
- Output began with concise Spanish descriptions of process and memory management; it was cut off during the second point at the configured 64-token cap.
- Exit code: 0; process exited; model SHA remained unchanged.
- Summary SHA-256: `9d64cbad8bb379a612c0e371a3f72157aa3e14862575d7bd15aa53bbc5052306`.

This is evidence of bounded natural-language generation, not a quality benchmark or numerical correctness proof.

## Scope and limitations

1. This is a minimal one-token smoke, not a benchmark or quality evaluation.
2. No logits/reference-framework parity test was run.
3. The provisional ASMBIN v2 untied-LM-head field at byte offset 112 is not an upstream-confirmed format contract; the test explicitly opted into that provisional contract.
4. This Linux process test does not validate the separate bare-metal/Multiboot-1 module-addressability problem above 4 GiB.
5. The successful run does not imply that upstream PR #28, #56, or #57 has been merged.

## Related tracking

- LEONES issue #298: https://github.com/robertosantosx2/LEONES/issues/298
- LEONES PR #299 (kept draft): https://github.com/robertosantosx2/LEONES/pull/299
- Upstream PR #28: https://github.com/alesha-pro/llm.asm/pull/28
