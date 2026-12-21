# Strata — desarrollo e integración de motores

**Propósito:** espacio de desarrollo LEONES para auditorías, integración, optimización y validación del runtime Strata. Los informes distinguen los modelos y formatos realmente probados; no se mezclan checkpoints ni cuantizaciones.

## Plan maestro y protocolo de evidencia

- [STRATA-OPTIMIZATION-MASTER-PLAN-2026-12-16.md](STRATA-OPTIMIZATION-MASTER-PLAN-2026-12-16.md) — plan de ejecución común para KVarN, Adaptive DMA, WYN/Oracle, GGUF ColdStore, KV tiering/CoRE-APP y observabilidad/benchmarks. Coordina seis hilos (#412–#417).
- [STRATA-EVIDENCE-AND-BENCHMARK-PROTOCOL-2026-12-16.md](STRATA-EVIDENCE-AND-BENCHMARK-PROTOCOL-2026-12-16.md) — manifiesto reproducible, estados de evidencia, contabilidad de memoria, protocolo de benchmarks y validación de calidad.

## Expedientes

- [Strata KV mainline and KVarN upstream review (2026-12-21)](../../../research/experiments/strata-kv-mainline-review-20261221/README.md) — current upstream shared paged KV/checkpoint/spill architecture and upstream KVarN #10071 evidence; source review only, no LEONES runtime or performance run.
- [KVarN → llm.asm mainstream trace (2026-12-18)](KV-KVARN-LLM-ASM-MAINSTREAM-TRACE-2026-12-18.md) — auditoría de paged-KV, scheduler ABI y límites de representación/persistencia; no propone duplicar el scheduler ni afirma integración KVarN en llm.asm.

- [Watch Your Norms — auditoría, diseño de integración y plan de validación (2026-12-12)](WATCH-YOUR-NORMS-AUDIT-AND-IMPLEMENTATION-PLAN-2026-12-12.md) — investigación y matriz de aceptación para calibración MoE Top-K `token_alpha`. La implementación canónica está en [upstream PR #9680](https://github.com/Niko1221/Strata/pull/9680): CUDA SM86, 6/6 tests focalizados y smokes MTP K=4/K=8 validados; faltan calidad, rendimiento controlado, CUDA Graph sostenido y sanitizers.
- [Betelgeuse → STRATA: auditoría de transferencia de innovaciones (2026-12-12)](../../research/experiments/betelgeuse-strata-transfer-20261212/README.md) — investigación de arquitectura Qwen4 y evaluación de Routing Oracle; los colectores fork #5/#6/#7 quedaron cerrados y la contribución canónica es [upstream PR #9677](https://github.com/Niko1221/Strata/pull/9677), con captura Qwen4Exp, aceptación DFlash2 y publicación UBTree validadas.
- [CoRE / APP — residencia coordinada KV y desalojo adaptativo de prefijos (2026-12-16)](../../research/experiments/coordinated-kv-residency-adaptive-prefix-eviction-20261216/README.md) — expediente documental `RESEARCH_ONLY / REVIEWED`; recoge invariantes y plan de simulación, sin implementación ni benchmark propio.
- [KV residency policy simulator (2026-12-16)](../../research/experiments/kv-residency-simulator-20261216/README.md) — modelo determinista CPU-only para comparar LRU con una hipótesis de residencia coordinada y prefijos obsoletos; no toca runtime ni reproduce CoRE/APP.
- [Qwen4-35B-A3B GSQ-RCO IQ3_XXS — inferencia CUDA/CPU en MSI (2026-12-08)](QWEN4-35B-A3B-GSQ-RCO-IQ3-XXS-MSI-2026-12-08.md) — inferencia física completada; 15,47 tok/s prefill y 6,34 tok/s decode en una ejecución de 320 tokens. Respuesta semántica correcta; cierre limpio de turno y speculative decoding pendientes.
- [Inkling 2 Mini GSQ-RCO — expediente completo de desarrollo, CUDA SM86 y validación MSI (2026-11-28)](INKLING-2-MINI-GSQ-RCO-CUDA-PR1-PR2-2026-11-28.md) — GGUF original IQ2_S, integridad SHA-256, corrección CPU GGUF cold-store (PR #1), CUDA Managed Trunk y heurística de expertos fríos (PR #2), A/B real en RTX 3050, selección automática pageable => CPU y generación semántica con logits finitos. PR #2 abierto y listo para revisión, no fusionado.
- [Strata + Inkling-2-Mini SQ-10 — validación local en MSI (2026-11-23)](../../benchmarks/strata-inkling-sq10-2026-11-23.md) — experimento distinto, checkpoint nativo .strata SQ-10; no es el GGUF GSQ-RCO.

## Repositorios y flujo de contribución

- Código de trabajo: [robertosantosx2/Strata](https://github.com/robertosantosx2/Strata).
- Upstream: [Niko1221/Strata](https://github.com/Niko1221/Strata).
- La auditoría Watch Your Norms fija el SHA upstream observado y documenta el estado del fork a fecha 2026-12-12. La implementación vive en una rama aislada; no mezclar los PRs previos.
- El flujo de contribución es fork → rama aislada → CI/pruebas → PR hacia upstream. LEONES conserva informes, protocolos y evidencias.

## Reglas de registro

1. Registrar el SHA-256 del artefacto original antes y después de cada campaña; no modificar ni convertir el fichero investigado.
2. Separar .gguf, .strata, safetensors y otros contenedores: no asumir que sus offsets, loaders o cuantizaciones son intercambiables.
3. Diferenciar build, selfcheck, benchmark, inferencia funcional, generación semántica, CI y aceptación.
4. Clasificar las métricas por hardware, contexto, prompt, generación, KV, workers, política de memoria y lane CPU/GPU.
5. Una observación en arena pageable no demuestra comportamiento con memoria pinned-direct.
6. Los resultados comunicados desde el MSI deben conservar su procedencia y sus límites; no declarar que logs binarios están archivados en Git si no se han subido.
7. Los cambios de runtime se desarrollan en ramas/PR y se mantienen separados de la integración upstream hasta revisión y autorización.
8. En Watch Your Norms, separar siempre `k_train` (metadata original) de `r` (Top-K de inferencia); el default de calibración será `none`.

## Plataforma física de referencia

MSI Thin 15 B12UC, Intel Core i7-12650H, 14 GiB RAM, swap 32 GiB, NVIDIA RTX 3050 Laptop 4 GiB (sm_86), driver 580.178.04, CUDA Toolkit 13.4.92. Consultar cada expediente para el entorno exacto de su campaña.

## Source checkout

LEONES tracks the exact Strata implementation commit as a Git submodule at `subprojects/Strata`. The `.gitmodules` branch entry is an update hint; the gitlink itself pins a specific commit.

- [Strata submodule in LEONES](https://github.com/robertosantosx2/LEONES/tree/docs/strata-watch-your-norms-audit-2026-12-12/subprojects/Strata)
- [Working fork branch](https://github.com/robertosantosx2/Strata/tree/research/watch-your-norms-qwen4-q4lite-2026-12-12)
- [Pinned implementation commit](https://github.com/robertosantosx2/Strata/commit/5b30e13204984e3efa25adfa6d1919cc401dc7bc)

The gitlink is updated to the implementation branch HEAD recorded above. Q4Lite remains a separate integration target; this first code pass targets the GGUF/native route used by the MSI baseline.


## Current upstream checkpoint (2026-12-21)

- [Strata KV mainline and KVarN upstream review (2026-12-21)](../../../research/experiments/strata-kv-mainline-review-20261221/README.md) — upstream `main` at `7c98495a`, shared KV pool, checkpoint/spill changes, KVarN #10071 quality/performance evidence and lane-A decision.
- [STRATA-MAINLINE-RECONCILIATION-2026-12-20.md](STRATA-MAINLINE-RECONCILIATION-2026-12-20.md) — prior reconciliation snapshot at `498e834`; retain as historical evidence, not the current upstream baseline.
