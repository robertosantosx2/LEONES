# Strata — desarrollo e integración de motores

**Propósito:** espacio de desarrollo LEONES para auditorías, integración, optimización y validación del runtime Strata. Los informes distinguen los modelos y formatos realmente probados; no se mezclan checkpoints ni cuantizaciones.

## Expedientes

- [Betelgeuse → STRATA: auditoría de transferencia de innovaciones (2026-12-12)](../../research/experiments/betelgeuse-strata-transfer-20261212/README.md) — investigación archivada y actualizada con auditoría del motor Qwen4. Prioriza un Routing Oracle Qwen4 frente a ExpertHeat y al lookahead determinista; reutiliza las políticas `ExpertSource::warm_scored` (confianza/deadline/budget) adaptadas a `ExpertSlices`, sin duplicar scheduler. BasinKV queda como investigación secundaria; DFlash2 ya existe en la rama Qwen4.
- [RFC STRATA: Betelgeuse → Qwen4 Routing Oracle](https://github.com/robertosantosx2/Strata/tree/research/betelgeuse-qwen4-oracle-20261212) — diseño específico basado en `docs/qwen4-omp-mtp-msi-experiment-2026-12-08` (`a763751...`). Los colectores fork #5/#6/#7 quedaron cerrados como líneas históricas; la contribución canónica es [upstream PR #9677](https://github.com/Niko1221/Strata/pull/9677), basada en upstream `main`, con CUDA/CPU, Qwen4Exp, aceptación DFlash2 y publicación UBTree validadas.
- [Qwen4-35B-A3B GSQ-RCO IQ3_XXS — inferencia CUDA/CPU en MSI (2026-12-08)](QWEN4-35B-A3B-GSQ-RCO-IQ3-XXS-MSI-2026-12-08.md) — inferencia física completada; 15,47 tok/s prefill y 6,34 tok/s decode en una ejecución de 320 tokens. Respuesta semántica correcta; cierre limpio de turno y speculative decoding pendientes.
- [Inkling 2 Mini GSQ-RCO — expediente completo de desarrollo, CUDA SM86 y validación MSI (2026-11-28)](INKLING-2-MINI-GSQ-RCO-CUDA-PR1-PR2-2026-11-28.md) — GGUF original IQ2_S, integridad SHA-256, corrección CPU GGUF cold-store (PR #1), CUDA Managed Trunk y heurística de expertos fríos (PR #2), A/B real en RTX 3050, selección automática pageable => CPU y generación semántica con logits finitos. PR #2 abierto y listo para revisión, no fusionado.
- [Strata + Inkling-2-Mini SQ-10 — validación local en MSI (2026-11-23)](../../benchmarks/strata-inkling-sq10-2026-11-23.md) — experimento distinto, checkpoint nativo `.strata` SQ-10; no es el GGUF GSQ-RCO.

## Reglas de registro

1. Registrar el SHA-256 del artefacto original antes y después de cada campaña; no modificar ni convertir el fichero investigado.
2. Separar `.gguf`, `.strata`, safetensors y otros contenedores: no asumir que sus offsets, loaders o cuantizaciones son intercambiables.
3. Diferenciar build, selfcheck, benchmark, inferencia funcional, generación semántica, CI y aceptación.
4. Clasificar las métricas por hardware, contexto, prompt, generación, KV, workers, política de memoria y lane CPU/GPU.
5. Una observación en arena pageable no demuestra comportamiento con memoria pinned-direct.
6. Los resultados comunicados desde el MSI deben conservar su procedencia y sus límites; no declarar que logs binarios están archivados en Git si no se han subido.
7. Los cambios de runtime se desarrollan en ramas/PR y se mantienen separados de la integración upstream hasta revisión y autorización.

## Plataforma física de referencia

MSI Thin 15 B12UC, Intel Core i7-12650H, 14 GiB RAM, swap 32 GiB, NVIDIA RTX 3050 Laptop 4 GiB (sm_86), driver 580.178.04, CUDA Toolkit 13.4.92. Consultar cada expediente para el entorno exacto de su campaña.
