# Qwen3-8B bounded functional CPU inference — 2026-11-30

## Purpose

Move beyond the one-token loader smoke to a bounded natural-language generation using the real Qwen3-8B Q8_0 ASMBIN artifact. This remains a Linux x86-64 CPU-only test. No GPU, CUDA, or accelerator path is permitted.

## Fixed test

- Prompt: Spanish request to explain the main functions of an operating-system kernel, in concise points.
- Context: 512 tokens.
- Generation cap: 64 tokens.
- CPU threads: 4.
- Build: `make inference FAST_Q8=0`.
- Timeout: 1,800 seconds.
- Detached low-priority worker: `nice 10`, `ionice -c 2 -n 7`.
- Resource gate before launch: at least 5 GiB MemAvailable and 8 GiB free swap.
- Runtime success requires exit code 0, nonempty stdout, at least 8 generated token IDs, and unchanged model SHA-256.
- Captures stdout, stderr, token IDs, elapsed time, major faults, peak RSS, exact source commits and a SHA-256 summary.

## Interpretation

A PASS establishes a bounded natural-language generation through the provisional untied-LM-head Linux runtime. It does not establish reference-logit parity, semantic quality beyond manual inspection of this single response, sustained throughput, upstream format compatibility, or bare-metal loading above 4 GiB.

The ASMBIN byte-112 `off_lm_head` contract remains provisional and must be explicitly acknowledged when launching the runner. The profile remains planned; this test alone does not promote support status.

## Resultado MSI: inferencia funcional acotada

**PASS — 2026-11-30.** Ejecución real con el artefacto Qwen3-8B Q8_0 ya exportado; el runner terminó con `STATUS=PASS`, `EXIT_CODE=0`.

- LEONES commit ejecutado: `d8ddabe97a17912d55b244e485f413b6c319ebff`.
- Upstream commit: `48feccbfd57cb669440f31ff64958d95bb8b848e`.
- Artefacto SHA-256 sin cambios: `7ec60f1784797259fad13e13339f342a9fb84881cc9dd6ac4513b7777d0a5c5f`.
- Contexto 512; 4 hilos; 64 tokens generados; proceso CPU-only.
- Prefill: 51 tokens en 30,354.73 ms (**1.68 tok/s**).
- Decode: 64 tokens en 18,891.93 ms (**3.33 tok/s**).
- RSS máximo: 7,891,476 KiB; major faults: 69,906; tiempo total: 49.38 s.
- Salida visible: respuesta española sobre gestión de procesos y memoria; el texto queda truncado durante el segundo punto al alcanzar el límite de 64 tokens.
- Summary SHA-256: `9d64cbad8bb379a612c0e371a3f72157aa3e14862575d7bd15aa53bbc5052306`.

Esta ejecución amplía el smoke de un token a generación acotada de texto. No demuestra logits parity, calidad general/repetibilidad, benchmark sostenido ni compatibilidad upstream. El contrato de `off_lm_head` byte 112 sigue provisional; el perfil permanece `planned`.

## Runner

`tools/run_qwen3_8b_cpu_inference_msi.sh`

The runner fetches the exact LEONES branch and pinned upstream commit, reapplies the reviewed runtime patches, builds CPU-only inference, validates the local artifact/manifest and runs detached. It does not download model weights or overwrite the model.
