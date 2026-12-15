# Strata — desarrollo e integración de motores
- [KVarN mapped-pinned CUDA QSA runtime test](KV-KVARN-CUDA-PINNED-RUNTIME-TEST-2026-12-15.md) — executable multi-stream test of the real mapped host/device alias, canonical refill, page-table visibility, attention completion, cancellation drain and reader lease release; requires GPU execution for hardware validation.
- [KVarN CUDA QSA event-chain adapter](KV-KVARN-CUDA-QSA-EVENT-CHAIN-2026-12-15.md) — CUDA event primitives for eager per-operation encode, canonical publish, refill, page-table visibility and attention ordering; compile/link gate only, not GPU validation or Strata integration.
- [KVarN per-layer asynchronous runtime coordinator](KV-KVARN-QSA-ASYNC-RUNTIME-COORDINATOR-2026-12-15.md) — host-only state machine for per-layer encode/publication/refill/page-table/attention ordering, independent layer progress, and global maintenance drain; not CUDA runtime proof.
- [KVarN QSA asynchronous publication and reader-ordering contract](./KV-KVARN-QSA-ASYNC-ORDERING-CONTRACT-2026-12-15.md)
- [Strata QSA runtime ordering audit](./KV-KVARN-STRATA-RUNTIME-ORDERING-AUDIT-2026-12-15.md) — source audit at the pinned upstream commit: same-stream resolver/refill/attention ordering, pinned dual-address host backing, graph-capture constraints, missing cross-stream reader quiescence, and implementation gates.
- [Strata prefill, snapshot, and lifecycle audit](./KV-KVARN-STRATA-PREFILL-SNAPSHOT-LIFECYCLE-AUDIT-2026-12-15.md) — traces the prefill `kv_released`/`kv_ready` event protocol, chunked K/V append, asynchronous snapshot parking, restore/prefix/swap, and session teardown boundaries.

**Propósito:** espacio de desarrollo LEONES para auditorías, integración, optimización y validación del runtime Strata. Los informes distinguen los modelos y formatos realmente probados; no se mezclan checkpoints ni cuantizaciones.

- [KVarN QSA session lifecycle composition audit](KV-KVARN-SESSION-LIFECYCLE-COMPOSITION-AUDIT-2026-12-15.md) — identifies the 10× scope mismatch between per-layer lifecycle/ConversationKv adapter records (64 KiB/tile) and the aggregate ten-layer snapshot codec (640 KiB/tile), and specifies the explicit session coordinator and validation gates.
- [KVarN QSA snapshot/reader quiescence](KV-KVARN-QSA-SNAPSHOT-READER-QUIESCENCE-2026-12-15.md) — exclusive maintenance lease composing snapshot encode/restore with global QSA reader quiescence and publication exclusion.
- [KVarN QSA chunked-prefill transaction model](KV-KVARN-QSA-CHUNKED-PREFILL-TRANSACTION-2026-12-15.md) — host-only contract for arbitrary prompt chunks, FP16 incomplete tails, multi-tile atomic publication and retry after encoder failure.

## Expedientes

- [KVarN K4V2 — diseño de integración y plan de pruebas de referencia (2026-12-14)](KV-KVARN-K4V2-DESIGN-2026-12-14.md) — especificación experimental opt-in K4/V2; geometría Qwen4-35B-A3B, contrato QSA/paging, referencia C++17 con paridad CPU exacta frente a Huawei KVarN y pruebas de mapeo QSA. CI GCC/Clang + golden upstream PASS (#38). Sin runtime Strata, paridad CUDA ni resultados de rendimiento.
- [Qwen4-35B-A3B GSQ-RCO IQ3_XXS — inferencia CUDA/CPU en MSI (2026-12-08)](QWEN4-35B-A3B-GSQ-RCO-IQ3-XXS-MSI-2026-12-08.md) — inferencia física completada; 15,47 tok/s prefill y 6,34 tok/s decode en una ejecución de 320 tokens. Respuesta semántica correcta; cierre limpio de turno y speculative decoding pendientes.
- [Inkling 2 Mini GSQ-RCO — expediente completo de desarrollo, CUDA SM86 y validación MSI (2026-11-28)](INKLING-2-MINI-GSQ-RCO-CUDA-PR1-PR2-2026-11-28.md) — GGUF original IQ2_S, integridad SHA-256, corrección CPU GGUF cold-store (PR #1), CUDA Managed Trunk y heurística de expertos fríos (PR #2), A/B real en RTX 3050, selección automática pageable => CPU y generación semántica con logits finitos. PR #2 abierto y listo para revisión, no fusionado.
- [Strata + Inkling-2-Mini SQ-10 — validación local en MSI (2026-11-23)](../../benchmarks/strata-inkling-sq10-2026-11-23.md) — experimento distinto, checkpoint nativo `.strata` SQ-10; no es el GGUF GSQ-RCO.

- [KVarN K4V2 — implementación de referencia C++17 (2026-12-14)](../../../research/experiments/strata-kvarn-k4v2-20261214/reference/REFERENCE.md) — primera implementación CPU independiente: Sinkhorn, K4/V2 RTN, empaquetado, metadatos FP16, reconstrucción y pruebas de layout. Compilación y test C++17 PASS en GCC y Clang mediante GitHub Actions; generador de golden vectors ejecutado con éxito en GitHub Actions #21; artefacto upstream publicado y comparación C++ PASS en GitHub Actions #29: 0 discrepancias de bytes en el tile de 32 KiB.

- [KVarN ↔ QSA — contrato de almacenamiento y auditoría de páginas/tiles (2026-12-14)](KV-KVARN-QSA-STORAGE-CONTRACT-2026-12-14.md) — auditoría del QSA real de Strata: página de 4 tokens frente a tile KVarN de 128, sink FP16, mapeo de 32 páginas por tile, coherencia host/VRAM, coste de páginas residentes FP16 y bloqueos de lifecycle antes de CUDA.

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


- [KVarN mode-1 runtime interface contract](KV-KVARN-MODE1-RUNTIME-INTERFACE-CONTRACT-2026-12-14.md) — source-audit-backed boundaries for canonical tile storage, selected four-token lane refill, generation-safe publication and versioned snapshot lifecycle; host-only gates before CUDA.

### Parallel KVarN lifecycle workstreams (2026-12-14)

- [Snapshot ABI and lifecycle audit](KV-KVARN-SNAPSHOT-ABI-AUDIT-2026-12-14.md) — compatibility requirements for save, full restore, prefix restore and conversation swap.
- [Prefix restore contract](KV-KVARN-PREFIX-RESTORE-CONTRACT-2026-12-14.md) — exact behavior when a prefix ends inside a packed 128-token tile.
- [MTP ring host model](../../../research/experiments/strata-kvarn-k4v2-20261214/reference/kvarn_mtp_ring_contract.hpp) — separate 4-token-page ring semantics and wrap-aware restore.
- [Radix CoW host model](../../../research/experiments/strata-kvarn-k4v2-20261214/reference/kvarn_radix_cow_contract.hpp) — atomic publication across two 64-token macro-pages and generation-coherent CoW detach.

All four workstreams were reviewed and merged into the KVarN research branch through LEONES PRs #320, #321, #323 and #324. The superseded PR #322 was closed after its parallel CMake append conflicted; #324 was recreated on the updated integration base. These remain host-side contracts and documentation, not Strata runtime/CUDA integration.


- [KVarN selected-lane QSA decoder](../../../research/experiments/strata-kvarn-k4v2-20261214/reference/kvarn_qsa_lane_decoder.hpp) — direct four-token K4V2 decode and multi-head resident-page assembly; CPU oracle in [PR #327](https://github.com/robertosantosx2/LEONES/pull/327).
- [KVarN FP16 sink/tail page decoder](../../../research/experiments/strata-kvarn-k4v2-20261214/reference/kvarn_qsa_fp16_pages.hpp) — separate sink and incomplete-tail reader; [PR #331](https://github.com/robertosantosx2/LEONES/pull/331).
- [KVarN canonical geometry and append hardening](https://github.com/robertosantosx2/LEONES/pull/332) — exact K4V2 record-stride validation and strong accepted-token transaction semantics.
- [KVarN snapshot geometry validation](https://github.com/robertosantosx2/LEONES/pull/333) — strict snapshot record/FP16 stride checks; GCC/Clang, CTest and upstream golden CI passed.


### CUDA/runtime readiness contracts (2026-12-14)

- [CUDA FWHT parity contract](KV-KVARN-CUDA-FWHT-PARITY-CONTRACT-2026-12-14.md) — missing basis/order/FP16 parity gate between Strata's CUDA transform and the KVarN CPU golden reference.
- [Asynchronous publication contract](KV-KVARN-ASYNC-PUBLICATION-CONTRACT-2026-12-14.md) — accepted-token staging, atomic 128-token publication, generation invalidation, stream/event ordering and graph-replay scratch lifetime.
- [Pinned-host lifecycle contract](KV-KVARN-PINNED-HOST-LIFECYCLE-CONTRACT-2026-12-14.md) — canonical/sink/tail/resident ownership, checked sizing, registration rollback, restore/swap and in-flight DMA teardown.

These three contracts were reviewed and merged as documentation-only PRs #335–#337. They define implementation gates; they do not claim CUDA, graph-capture, pinned-host or hardware validation.


### Additional CPU contract hardening (2026-12-14)

- [QSA mapping geometry and byte accounting](../../../research/experiments/strata-kvarn-k4v2-20261214/reference/kvarn_qsa_mapping.hpp) — checked size arithmetic, K4V2 record-stride derivation, integral per-token accounting and Q4_0 block-alignment rejection; [PR #339](https://github.com/robertosantosx2/LEONES/pull/339).
- [FP16 page extent overflow fix](../../../research/experiments/strata-kvarn-k4v2-20261214/reference/kvarn_qsa_fp16_pages.hpp) — validates products before multiplying and comparing byte extents; [PR #340](https://github.com/robertosantosx2/LEONES/pull/340).
- [Selected-lane layout validation](../../../research/experiments/strata-kvarn-k4v2-20261214/reference/kvarn_qsa_lane_decoder.hpp) — recomputes all record offsets/strides from geometry before decoding; [PR #341](https://github.com/robertosantosx2/LEONES/pull/341).

All three PRs passed GCC, Clang, CTest and the pinned Huawei upstream-golden comparator. They remain CPU-only validation and do not establish CUDA runtime correctness.


### Core CPU arithmetic and page-decoder hardening (2026-12-14)

- [Core K4V2 layout planner](../../../research/experiments/strata-kvarn-k4v2-20261214/reference/kvarn_k4v2_reference.hpp) now uses checked multiplication/addition, safe ceiling division and representable power-of-two alignment. See [PR #343](https://github.com/robertosantosx2/LEONES/pull/343).
- [Selected-lane QSA decoder](../../../research/experiments/strata-kvarn-k4v2-20261214/reference/kvarn_qsa_lane_decoder.hpp) now checks lane/resident-page output extents and consistent per-head bit widths. See [PR #344](https://github.com/robertosantosx2/LEONES/pull/344).
- [FP16 sink/tail page reader](../../../research/experiments/strata-kvarn-k4v2-20261214/reference/kvarn_qsa_fp16_pages.hpp) explicitly validates committed extents and page-id arithmetic and includes its standard dependencies directly. See [PR #345](https://github.com/robertosantosx2/LEONES/pull/345).

All three changes passed GCC, Clang, CTest, the pinned Huawei upstream-golden comparator, V1 regression and runtime-v11 regression. They remain CPU reference improvements; no CUDA or Strata runtime behavior is claimed.


### CUDA implementation prototypes and snapshot hardening — 2026-12-15

- [Standalone CUDA FWHT kernel](../../../research/experiments/strata-kvarn-k4v2-20261214/reference/kvarn_cuda_fwht.cu) — normalized 256-point Sylvester transform primitive; [PR #347](https://github.com/robertosantosx2/LEONES/pull/347).
- [CUDA K4V2 selected-lane QSA decoder](../../../research/experiments/strata-kvarn-k4v2-20261214/reference/kvarn_cuda_lane_decode.cu) — decodes a selected 1–4 token lane per KV head and emits FP16 resident-page data; [PR #350](https://github.com/robertosantosx2/LEONES/pull/350).
- [Snapshot encoded-size preflight](../../../research/experiments/strata-kvarn-k4v2-20261214/reference/kvarn_qsa_snapshot.hpp) — checked size arithmetic before serialization allocation; [PR #349](https://github.com/robertosantosx2/LEONES/pull/349).

PRs #347, #349 and #350 were reviewed and merged. GCC/Clang, CTest, the pinned Huawei upstream-golden comparator, V1 and runtime-v11 regressions passed. The CUDA CI compiled both .cu translation units with nvcc. This is compile evidence only: neither CUDA kernel has been executed on a GPU or compared numerically against Strata's device implementation. No Strata runtime integration, graph-capture, concurrency or performance claim is made. PR #348 was closed as superseded after its branch conflicted with the concurrently merged CUDA workflow; its implementation was rebased and merged as #350.
