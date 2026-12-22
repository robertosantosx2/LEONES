# LEONES

**Local Ecosystem of Open Neural Expert Systems**

IA local con criterio: descubrir, estimar, elegir, preparar, verificar, medir y evidenciar — sin confundir ESTIMATED con MEASURED.

## Metodología rectora: Human-Directed Agentic Engineering (HDAE)

**HDAE es el método de ingeniería rector de LEONES y de todos sus subproyectos.** No es una herramienta auxiliar, una preferencia de estilo ni una automatización opcional: establece cómo se decide, ejecuta, verifica y acepta el trabajo. La referencia metodológica original es el proyecto de [Gregory M. Kurtzer: gmkurtzer/hdae](https://github.com/gmkurtzer/hdae); LEONES conserva un [fork propio](https://github.com/robertosantosx2/hdae) con un snapshot fijado para que la norma aplicada sea reproducible y no cambie silenciosamente cuando avance upstream.

### Origen: experiencia real convertida en método

HDAE nace de la experiencia de Gregory M. Kurtzer dirigiendo el desarrollo de **Ginux**, un kernel independiente capaz de ejecutar userspace de Linux. El propio proyecto HDAE identifica Ginux como su origen: el trabajo exigía mantener una dirección arquitectónica coherente, restricciones e invariantes persistentes, criterios de aceptación verificables y ciclos de implementación y diagnóstico ejecutados por agentes bajo dirección humana.

Esa experiencia se documenta en el estudio de caso [*Ginux: Building an Independent Kernel That Runs Linux Userspace through Human-Directed Agentic Engineering*](https://zenodo.org/records/23682548), y se acompaña del [relato de Gregory M. Kurtzer en X](https://x.com/gmkurtzer/status/2118146379168297443). HDAE formaliza y empaqueta esas prácticas como una metodología reutilizable y como Agent Skills; no debe confundirse el método con la instalación automática de esas skills, que requiere una decisión y configuración explícitas por entorno.

### Qué significa HDAE en la práctica

La autoridad y la responsabilidad se separan deliberadamente:

- **La persona dirige:** propósito, intención, arquitectura, restricciones, prioridades, recursos, alcance, riesgos y criterios de aceptación. Las decisiones sustanciales y la aceptación final permanecen bajo autoridad humana.
- **Los agentes ejecutan:** investigación, diseño detallado, implementación, pruebas, diagnóstico, correcciones iterativas, documentación y preparación de cambios, siempre dentro de un alcance y unas gates autorizadas.
- **El trabajo se gobierna mediante evidencia:** cada tarea sustancial parte de un resultado verificable, límites explícitos, invariantes, riesgos, pruebas/gates, artefactos que conservar y un checkpoint con condición de parada.
- **La iteración es autónoma, pero acotada:** implementar → probar → diagnosticar → corregir → repetir. El agente puede completar secuencialmente gates objetivas ya autorizadas; no puede ampliar el alcance, alterar prioridades ni declarar éxito sin evidencia.
- **El contexto sobrevive a las sesiones:** directivas, decisiones, estado, commits, pruebas, bloqueos y siguientes pasos se mantienen en documentación y checkpoints versionados, no únicamente en el historial de conversación.
- **La aceptación no se presume:** implementación, tests, CI, medición física y aceptación son estados distintos. Cada gate se cierra solo con sus criterios y evidencia correspondientes; los límites y resultados inconclusos se registran sin ocultarlos.

En LEONES, el trabajo se realiza primero en GitHub mediante ramas, commits, PRs y CI. El MSI se reserva para builds, benchmarks, capturas y validaciones físicas que requieran el hardware real. Los agentes no sustituyen la decisión humana ni convierten una prueba sintética o una ejecución remota en evidencia física.

### Precedencia y aplicación en LEONES

HDAE define **el método de trabajo**, pero no inventa prioridades de producto: el INDEX maestro expresamente designado para cada proyecto sigue siendo la única fuente de prioridades, estado y aceptación. En NEPENTHES, esa autoridad corresponde a [NEPENTHES-INDEX.md](research/moe/tandem.cpp/NEPENTHES-INDEX.md). Los roadmaps, informes, Issues, PRs y checkpoints aportan detalle y evidencia, y deben mantenerse sincronizados con el INDEX; no crean una jerarquía paralela.

La directiva es transversal a la raíz de LEONES y sus subproyectos. Su adopción efectiva en repositorios externos, forks o entornos separados solo se declara cuando exista evidencia de esa adopción; la existencia de esta directiva no demuestra por sí sola que las skills estén instaladas ni que cada subproyecto haya completado su auditoría.

- **[Directiva HDAE](docs/engineering/HDAE-DIRECTIVE.md)**: reglas normativas, autoridad, gates, evidencia, checkpoints y precedencia.
- **[Referencia HDAE fijada](docs/engineering/HDAE-REFERENCE.md)**: procedencia, snapshot y política de actualización del fork LEONES.
- **[Fork LEONES de HDAE](https://github.com/robertosantosx2/hdae/tree/12d1a3389e74642dddee47a6cc4cb217f55f1144)**: snapshot normativo fijado al commit `12d1a3389e74642dddee47a6cc4cb217f55f1144`; upstream [gmkurtzer/hdae](https://github.com/gmkurtzer/hdae) se consulta para evaluar cambios, no como referencia móvil.
- [AGENTS.md](AGENTS.md) · [Checkpoint de adopción HDAE](docs/engineering/HDAE-CHECKPOINT.md) · [Auditoría de adopción por subproyecto](docs/engineering/HDAE-SUBPROJECT-AUDIT.md).

## LEONES — Discovery Atlas

> **[EXPLORAR EL DISCOVERY ATLAS →](web/discovery-atlas.html)**  
> Catálogo general de los descubrimientos de la prospección federada de LEONES: software, repositorios, modelos y papers de GitHub, GitLab, Hugging Face, Framagit y otras forjas.

- **HTML autocontenido y offline:** incorpora el catálogo en el propio archivo; no necesita CDN, JSON remoto ni llamadas a APIs para consultarlo.
- **Actualización diaria:** [Daily Atlas Prospection](.github/workflows/daily-prospection.yml) regenera la página después de publicar el feed de descubrimientos.
- **Datos y trazabilidad:** [feed JSON de prospección](web/data/prospeccion.json) · [generador reproducible](scripts/prospection/build_discovery_atlas.py).
- Los elementos se presentan como hallazgos pendientes de revisión; descubrir un proyecto no significa aprobarlo, recomendarlo ni haberlo ejecutado.

---

## <img src="web/assets/graphics/logos/leones-agents.svg" alt="LEONES Agents" width="34" align="absmiddle"> LEONES — Agent Use Case Observatory

> **[EXPLORAR EL OBSERVATORIO DE AGENTES →](web/agent-use-cases.html)**  
> Catálogo vivo de casos concretos, repositorios de código, Agent Skills, prompts, servidores MCP, ejemplos y workflows reutilizables. Priorizamos proyectos inspeccionables y reproducibles, con procedencia y señales de evidencia visibles.

- **[Interfaz del catálogo](web/agent-use-cases.html)** · [Feed JSON](web/data/agent-use-cases.json) · [Documentación y gates](docs/subprojects/AGENT-USE-CASE-OBSERVATORY/README.md).
- Se alimenta del catálogo de prospección existente y de búsquedas diarias en GitHub mediante [Daily Atlas Prospection](.github/workflows/daily-prospection.yml).
- Registra README, licencia declarada, actividad, instrucciones de instalación y ejemplos detectados para ayudar a priorizar la revisión.
- **Descubierto ≠ aprobado.** Ningún resultado se recomienda, ejecuta o integra automáticamente; la reproducibilidad real requiere una validación explícita.

---



## Mobile-LLMs-ARM — IA local en móviles y sistemas ARM

> **[EXPLORAR MOBILE-LLMS-ARM →](web/mobile-llms-arm.html)**  
> Observatorio de LLMs e IA en Android, Linux móvil, ARM64 y sistemas embebidos: runtimes, CPU/GPU/NPU, modelos, benchmarks, eficiencia y clústeres móviles.

- [Documentación](docs/subprojects/Mobile-LLMs-ARM/README.md) · [Roadmap](docs/subprojects/Mobile-LLMs-ARM/ROADMAP.md) · [Feed JSON](web/data/mobile-llms-arm.json) · [Fuentes](research/mobile-llms-arm/sources.json).
- **Plataforma experimental secundaria:** [Samsung Galaxy S6 Edge+ SM-G928F — Exynos 7420](hardware/SAMSUNG-GALAXY-S6-EDGE-PLUS.md) · [plan Android/Linux/LLM](docs/subprojects/Mobile-LLMs-ARM/devices/SAMSUNG-GALAXY-S6-EDGE-PLUS-PLAN.md). Estado: G0 y toolchain ARM64 validados; inferencia LLM no probada. No sustituye al Xiaomi Mi 9T Pro como plataforma móvil de referencia.

- **Plataforma móvil de referencia:** [Xiaomi Mi 9T Pro — 6 GB RAM, octa-core hasta 2,84 GHz (datos comunicados; pendiente caracterización)](hardware/XIAOMI-MI-9T-PRO-6GB.md).
- Prospección diaria de GitHub y Reddit integrada en [Daily Atlas Prospection](.github/workflows/daily-prospection.yml); X mantiene búsquedas directas hasta disponer de API autorizada.
- Descubierto no significa aprobado ni medido. Las pruebas físicas requieren protocolo y evidencia.

## Mobile-Home-Servers — teléfonos como servidores domésticos

> **[EXPLORAR MOBILE-HOME-SERVERS](web/mobile-home-servers.html)** Observatorio de Android/Linux, Termux, PRoot, Linux nativo y sistemas móviles para self-hosting.

- [Documentación](docs/subprojects/Mobile-Home-Servers/README.md) · [Roadmap](docs/subprojects/Mobile-Home-Servers/ROADMAP.md) · [Feed JSON](web/data/mobile-home-servers.json).
- Prospección GitHub/Reddit; X mediante búsquedas directas. Complementa Mobile-LLMs-ARM y no implica aprobación ni validación física.

## Proyectos de investigación y arquitectura

- **[Strata — desarrollo e integración de motores](docs/subprojects/Strata/README.md)**: expediente [Qwen4-35B-A3B GSQ-RCO IQ3_XXS en MSI (2026-12-08)](docs/subprojects/Strata/QWEN4-35B-A3B-GSQ-RCO-IQ3-XXS-MSI-2026-12-08.md) — 15,47 tok/s prefill / 6,34 tok/s decode; [Inkling 2 Mini GSQ-RCO CUDA / MSI RTX 3050 (2026-11-28)](docs/subprojects/Strata/INKLING-2-MINI-GSQ-RCO-CUDA-PR1-PR2-2026-11-28.md), con PR #1 CPU GGUF ColdStore, PR #2 CUDA Managed Trunk, A/B de expertos fríos, heurística pageable y generación semántica verificada.
- **[nvdriver — driver NVIDIA experimental para Linux](docs/subprojects/nvdriver/README.md)**: submódulo upstream fijado; investigación documental únicamente, sin build ni carga del módulo en MSI.
- **[NEPENTHES — subproyecto de observabilidad](docs/subprojects/NEPENTHES/README.md)**: arquitectura y plan maestro para llama.cpp/GGML, AIPerf (runner primario), NVML/energía, latencia por token, OpenTelemetry/OTLP, adaptadores de métricas y análisis reproducible.
  - [Roadmap maestro](docs/subprojects/NEPENTHES/ROADMAP.md) · [Integración AIPerf](docs/subprojects/NEPENTHES/AIPERF-INTEGRATION.md) · [Índice histórico y validación](research/moe/tandem.cpp/NEPENTHES-INDEX.md) · [Campañas](research/moe/tandem.cpp/NEPENTHES-CAMPAIGNS.md) · [CLI e instalador](research/moe/tandem.cpp/NEPENTHES-CLI.md) · [Importador Nsight/CUPTI](research/moe/tandem.cpp/NEPENTHES-IMPORTER.md).
  - [Tandem.cpp — instrumentación universal, PR #1](https://github.com/robertosantosx2/tandem.cpp/pull/1) · [LEONES PR #153 — Nsight-only](https://github.com/robertosantosx2/LEONES/pull/153).
- **[Unkernel + Box Inference Bridge](research/unkernel-box/README.md)**: auditoría fijada de `KernelHandle`, host commands y vsock; diseño de un broker host-side compatible con OpenAI Chat Completions. La integración guest real y la conexión a llama.cpp siguen pendientes.
- **[Inference Optimization](docs/subprojects/inference-optimization/README.md)**: corpus externo de kernels, cuantización, caché, speculative decoding, scheduling, serving y medición; submódulo fijado y claims externos sin elevar a evidencia LEONES.
- **[llm.asm — campaña Qwen3-0.6B](docs/benchmarks/llm-asm-qwen3-0.6b-context-2026-11-25.md) · [investigación llm.asm móvil](research/mobile-llms-arm/llm-asm-mobile-intelligence-platform-2026-11.md)**: desarrollo experimental del motor y validaciones Qwen; consultar el inventario y los informes para distinguir builds, inferencias medidas y gates pendientes.
- **[REDIL — IA distribuida](docs/subprojects/REDIL-IA-distribuida/README.md)**: arquitectura de nodos, malla de inferencia y planificación de despliegue.
  - [Arquitectura visual](docs/subprojects/REDIL-IA-distribuida/ARQUITECTURA-VISUAL.md) · [Evaluación Distributed Llama](docs/subprojects/REDIL-IA-distribuida/DISTRIBUTED-LLAMA-EXPERIMENTAL.md) · [Comparativa de modelos locales](docs/subprojects/REDIL-IA-distribuida/COMPARATIVA-MODELOS-LOCALES-2026-11.md).
- **[Microcontroller-LLMs — dossier y prospección semanal](research/microcontroller-llms-2026-11.md)**: investigación documental de LLMs ejecutables en ESP32/MCU, Flash/PLE, MoE, cuantización, kernels, clusters y tool calling; sin validación física LEONES declarada.
- **[Índice de informes de benchmarks e inferencia](docs/reports/indice-informes-inferencia-LEONES-2026-11-11.md)**: inventario navegable de campañas, comparativas, ejecuciones y evidencias.
- **[Inventario maestro de modelos y motores](docs/benchmarks/INVENTARIO_MODELOS_Y_MOTORES.md)**: estado MEASURED/ESTIMATED, compatibilidad y referencias a resultados.

## Informes y campañas de benchmark

### Consolidaciones y comparativas
- [Informe de inferencia densa — octubre 2026](docs/benchmarks/report-inferencia-dense_Octubre26.md) · [versión inglesa](docs/reports/report-inference-dense-october-2026.md).
- [Comparativa de ejecuciones en Ubuntu/MSI — 30-10-2026](docs/benchmarks/inventario-comparativo-ejecuciones-modelos-ubuntu-2026-10-30.md).
- [Qwen3.5-4B: comparativa de tres runtimes](docs/benchmarks/qwen35-4b-three-runtimes-2026-10-20.md).
- [Qwen3-30B-A3B IQ3_XXS: head-to-head llama.cpp vs RustingStrata y artefactos](docs/benchmarks/artifacts/qwen3-30b-a3b-iq3-xxs/head-to-head-20261021/README.md).
- [Picchio: RAM dual-channel y escalado CPU](docs/reports/picchio-ram-dual-channel-msi-2026-11-08.md).

### Modelos y motores
- [TwIL-8B Q4_K_M — RTX 3050](docs/TWIL-8B-Q4_K_M-RTX3050-2026-11-05.md).
- [Pithos 0.5.0 + LFM3-1.7B](docs/PITHOS-LFM3-1.7B-RTX3050-2026-11-06.md).
- [Pithos 0.5.1 — CPU/Intel Vulkan/NVIDIA Vulkan, PP/TG y artefactos](docs/PITHOS-LFM3-1.7B-RTX3050-2026-11-07.md).
- [Qwen4-35B-A3B — Pithos 0.9.2/Vulkan y llama.cpp v1.1.1/CUDA](docs/reports/2026-12-05-pithos-vs-llama-cpp-qwen4.md): benchmark comparativo, límites metodológicos y [paquetes originales con SHA-256](docs/reports/evidence/qwen4-2026-12-05/README.md).
- [MiniCPM5-2B Q4_K_M — llama.cpp CUDA y evaluación DSpark](docs/MINICPM5-2B-RTX3050-2026-11-11.md).
- [Qwen3.5-9B — evaluación de viabilidad (ESTIMATED, no benchmark físico)](docs/QWEN3.5-9B-RTX3050-2026-11-11.md).
- [Spark-X2.6-4B-abliterated](docs/benchmarks/spark-x26-4b-abliterated-rtx3050-2026-10-30.md).
- [Ling 3.0 Tiny — MSI Ubuntu](docs/reports/ling-3.0-tiny-ubuntu-msi-rtx3050-2026-10-29.md).
- [Cosmic Lightning — informe](docs/benchmarks/cosmic-lightning/INFORME-COSMIC-LIGHTNING-2026-10-31.md).
- [TensorFold MoE — análisis forense](docs/reports/analisis-forense-tensorfold-moe-2026-10-24.md).
- [Otras campañas y estado por motor](docs/benchmarks/INVENTARIO_MODELOS_Y_MOTORES.md).

> Los enlaces agrupan resultados físicos, intentos, análisis forenses y evaluaciones documentales. Consultar cada informe para distinguir MEASURED, ESTIMATED, prueba funcional y campaña inconclusa; no comparar directamente cifras obtenidas con protocolos distintos.

## Perfiles y benchmarks de hardware

- Equipo de pruebas Ubuntu MSI Thin 15 B12UC: [perfil de hardware y software](hardware/UBUNTU-MSI-THIN-15-B12UC.md).
- TwIL-8B Q4_K_M en RTX 3050 Laptop con llama.cpp CUDA: [informe de benchmark y metodología](docs/TWIL-8B-Q4_K_M-RTX3050-2026-11-05.md).
- Pithos 0.5.0 + LFM3-1.7B Q4_K_M en RTX 3050 Laptop con Vulkan: [informe de ejecución y benchmark](docs/PITHOS-LFM3-1.7B-RTX3050-2026-11-06.md).
- Pithos 0.5.1 + LFM3-1.7B Q4_K_M: [comparativa CPU/Intel Vulkan/NVIDIA Vulkan y barrido PP/TG](docs/PITHOS-LFM3-1.7B-RTX3050-2026-11-07.md), con [CSV](artifacts/pithos-0.5.1-2026-11-07/benchmark-results.csv), [registro consolidado](artifacts/pithos-0.5.1-2026-11-07/benchmark-session.log) y [script reproducible](artifacts/pithos-0.5.1-2026-11-07/reproduce.sh).
- Qwen3.5-9B en RTX 3050 Laptop 4 GiB: [evaluación de viabilidad ES](docs/QWEN3.5-9B-RTX3050-2026-11-11.md) · [English report](docs/QWEN3.5-9B-RTX3050-2026-11-11-EN.md) (ESTIMATED; no benchmark físico 9B).
- MiniCPM5-2B Q4_K_M en RTX 3050 Laptop con llama.cpp CUDA: [informe de benchmark MEASURED y evaluación de viabilidad DSpark](docs/MINICPM5-2B-RTX3050-2026-11-11.md).

- NEPENTHES: [subproyecto y roadmap maestro](docs/subprojects/NEPENTHES/README.md) · [índice histórico de campañas](research/moe/tandem.cpp/NEPENTHES-INDEX.md).

## Inventario maestro de experimentos e investigaciones

**Corte de inventario: 2026-12-22.** Se ha recorrido recursivamente el árbol Git de `main` (2.573 entradas, sin truncamiento) y contrastado con los índices de investigación, benchmarks, subproyectos y campañas. Esta lista enlaza los expedientes canónicos y agrupa artefactos relacionados para evitar duplicar logs, CSV, binarios, snapshots o traducciones del mismo estudio. El estado de cada resultado se conserva en su expediente: documental, REVIEWED, CI-VALIDATED, TESTED, MEASURED, ESTIMATED, PENDING o inconcluso. **La inclusión en el inventario no significa que el resultado esté validado ni que se haya integrado.**

### A. Expedientes experimentales y auditorías bajo `research/experiments/`

- **Gestión de memoria, KV y residencia**
  - [MemKernel — memoria semántica persistente y relación con KV](research/experiments/memkernel-memory-management-20261222/README.md) · [upstream](https://github.com/flufy3d/MemKernel). RESEARCH_ONLY; complementa la memoria de agente, no sustituye KVarN/K4V2 ni la KV de atención.
  - [Substrate y MoE extremo en ARM64/Raspberry Pi](research/experiments/substrate-edge-moe-comparative-audit-20261222/README.md) · [Substrate](https://github.com/HarleyCoops/Substrate) · [pi-infer](https://github.com/mfranzon/pi-infer). Auditoría documental de offload NVMe, expertos, cuantización y clúster ARM.
  - [Coordinated KV residency / adaptive prefix eviction (CoRE/APP)](research/experiments/coordinated-kv-residency-adaptive-prefix-eviction-20261216/README.md).
  - [KV residency simulator](research/experiments/kv-residency-simulator-20261216/README.md).
  - [Diseño KVarN/K4V2 — Strata](research/experiments/strata-kvarn-k4v2-20261214/reference/README.md).
- **Motores, transferencia y arquitectura**
  - [FWEM-RS — referencia y validación de payloads](research/experiments/fwem-rs-reference-20261221/README.md) · [integración Strata](research/experiments/fwem-rs-reference-20261221/STRATA-INTEGRATION.md) · [integración TensorFold](research/experiments/fwem-rs-reference-20261221/TENSORFOLD-INTEGRATION.md).
  - [Betelgeuse — transferencia Strata](research/experiments/betelgeuse-strata-transfer-20261212/README.md).
  - [Compilador frente a kernel](research/experiments/compilador-vs-kernel/README.md).
  - [Photon — auditoría comparativa del ecosistema](research/experiments/photon-ecosystem-comparative-audit-20261208/README.md) · [propuestas de remediación](research/experiments/photon-ecosystem-comparative-audit-20261208/REMEDIATION-PROPOSALS.md) · [evaluación LFM3/Photon](research/experiments/photon-ecosystem-comparative-audit-20261208/lfm3-photon-assessment-20261210.md).
  - [llm.asm — batched prefill, UEFI y validación MSI](research/experiments/llm-asm-batched-prefill-uefi-msi-20261213/README.md).
- **Kernels x86, AVX2 y AVX-VNNI**
  - [Microbenchmark Q8 AVX2 frente a AVX-VNNI](research/experiments/q8-avx2-vnni-microbenchmark-20261203/README.md) · [transcripción MSI](research/experiments/q8-avx2-vnni-microbenchmark-20261203/MSI-VALIDATION-TRANSCRIPT.md).
  - [Qwen3-8B AVX-VNNI 256-bit](research/experiments/qwen3-8b-avx-vnni-20261203/README.md) · [manifiesto](research/experiments/qwen3-8b-avx-vnni-20261203/ARTIFACT-MANIFEST.md) · [validación MSI](research/experiments/qwen3-8b-avx-vnni-20261203/MSI-VALIDATION-TRANSCRIPT.md).
  - [Qwen3 batched prefill + AVX-VNNI](research/experiments/qwen3-batched-prefill-avx-vnni-integration-20261203/README.md) · [manifiesto](research/experiments/qwen3-batched-prefill-avx-vnni-integration-20261203/ARTIFACT-MANIFEST.md) · [validación MSI](research/experiments/qwen3-batched-prefill-avx-vnni-integration-20261203/MSI-VALIDATION-TRANSCRIPT.md).
- **Modelos y cuantización**
  - [Estudio de cuantización Qwen4-35B-A3B](research/experiments/qwen4-35b-a3b-quantization-study-20261222/README.md).

### B. Investigación de modelos, técnicas y arquitectura

- [Atomic Chat / Magnitude / ODS — arquitectura de inferencia](research/atomic-chat-magnitude-ods-inference-architecture-2026-11.md).
- [Clover-35B-A3B — evaluación experimental preliminar](research/clover-35b-a3b-preview-experimental-2026-10.md).
- [Edge0 — comparativa open source](research/edge0-comparativa-open-source-2026-10.md) · [Edge0 MoE Anywhere](research/moe/edge0-moe-anywhere-analysis-2026-11-03-eng.md).
- [LocalAI 5.0 — integración](research/localai-v5-integration-2026-11.md) · [LocalAI + Parakeet.cpp / ASR](research/localai-parakeet-integration.md).
- [Microcontroller-LLMs](research/microcontroller-llms-2026-11.md).
- [TOKS — tokenización de alto rendimiento](research/toks-tokenizer-high-performance-2026-11-26.md).
- [rust-anything — migración diferencial a Rust](research/rust-anything-migration-2026-11.md).
- [Project Maya](research/project-maya-2026-10.md) · [iWSP / Weight-Space Programming](docs/investigacion-prospectiva/iWSP-Interpretable-Weight-Space-Programming-2026-11.md).
- [TensorFold MoE — ES](research/moe/TensorFold-MoE.md) · [EN](research/moe/TensorFold-MoE-eng.md).
- [Unkernel + Box Inference Bridge](research/unkernel-box/README.md).
- [Racine — retrieval models e implicaciones](research/informe-racine-retrieval-models-conversacion-implicaciones-2026-12-22.md).
- [ODS — investigación semanal](docs/research/ods-weekly/README.md) · [entrada 2026-11-06](docs/research/ods-weekly/2026-11-06.md).
- [Descubrimientos copyleft](research/copyleft-discoveries.md).

### C. llm.asm y optimización de kernels

- [Campaña Qwen3-0.6B y contexto](docs/benchmarks/llm-asm-qwen3-0.6b-context-2026-11-25.md) · [plataforma móvil llm.asm](research/mobile-llms-arm/llm-asm-mobile-intelligence-platform-2026-11.md).
- [RFC DENSE-01 — multi-token dense](docs/research/RFC-DENSE-01-llmasm-multitoken-dense-2026-12-09.md).
- [RFC MOE-01 — routing y expert cache](docs/research/RFC-MOE-01-llmasm-routing-expert-cache-2026-12-09.md).
- [Evaluación inference-optimization para llm.asm](docs/research/inference-optimization-llmasm-assessment-2026-12-09.md).
- [Auditoría de loader NASM/runtime](projects/llm.asm-qwen4B/docs/AUDITORIA_LOADER_NASM_RUNTIME_2026-11-26.md) · [auditoría BPE guard/parity](projects/llm.asm-qwen4B/docs/AUDITORIA_BPE_GUARD_PARITY_2026-11-28.md) · [kernels y riesgos](projects/llm.asm-qwen4B/docs/AUDITORIA_KERNELS_FORMATO_Y_RIESGOS.md).
- [Qwen3-4B — protocolo KVM](projects/llm.asm-qwen4B/docs/BENCHMARK_KVM_QWEN3_4B_SECOND_PROTOCOL_2026-12-12.md) · [A/B AVX2/VNNI 10×512 y evidencias](projects/llm.asm-qwen4B/benchmarks/qwen3-4b-vnni-ab-10x512-r2.sh).

### D. Strata, TensorFold, KV y memoria

- [Strata — expediente y roadmap](docs/subprojects/Strata/README.md) · [plan maestro de optimización](docs/subprojects/Strata/STRATA-OPTIMIZATION-MASTER-PLAN-2026-12-16.md).
- [Strata — reconciliación mainline](docs/subprojects/Strata/STRATA-MAINLINE-RECONCILIATION-2026-12-20.md) · [protocolo de evidencia y benchmark](docs/subprojects/Strata/STRATA-EVIDENCE-AND-BENCHMARK-PROTOCOL-2026-12-16.md) · [validación ColdStore](docs/subprojects/Strata/STRATA-COLDSTORE-CURRENT-MAIN-VALIDATION-2026-12-16.md).
- [KVarN CUDA pinned runtime](docs/subprojects/Strata/KV-KVARN-CUDA-PINNED-RUNTIME-TEST-2026-12-15.md) · [traza KVarN en llm.asm mainstream](docs/subprojects/Strata/KV-KVARN-LLM-ASM-MAINSTREAM-TRACE-2026-12-18.md).
- [WYN — auditoría y plan](docs/subprojects/Strata/WATCH-YOUR-NORMS-AUDIT-AND-IMPLEMENTATION-PLAN-2026-12-12.md) · [recuperación de artefactos](docs/subprojects/Strata/WYN-GSQ-RCO-MTP-ARTIFACT-RECOVERY-2026-12-13.md) · [plan de recuperación](docs/subprojects/Strata/WYN-GSQ-RCO-MTP-RECOVERY-PLAN-2026-12-13.md) · [runtime K4](docs/subprojects/Strata/WYN-GSQ-RCO-MTP-RUNTIME-K4-2026-12-13.md) · [K4 64 tokens](docs/subprojects/Strata/WYN-GSQ-RCO-MTP-RUNTIME-K4-64TOK-2026-12-13.md) · [control K8](docs/subprojects/Strata/WYN-GSQ-RCO-MTP-RUNTIME-K8-CONTROL-64TOK-2026-12-13.md) · [validación post-rebase](docs/subprojects/Strata/WYN-POST-REBASE-MTP-K4-K8-VALIDATION-2026-12-13.md) · [runtime smoke](docs/subprojects/Strata/WYN-RUNTIME-SMOKE-EVIDENCE-2026-12-13.md).
- [Strata — Qwen4-35B-A3B GSQ-RCO IQ3_XXS](docs/subprojects/Strata/QWEN4-35B-A3B-GSQ-RCO-IQ3-XXS-MSI-2026-12-08.md) · [Inkling 2 Mini](docs/subprojects/Strata/INKLING-2-MINI-GSQ-RCO-CUDA-PR1-PR2-2026-11-28.md) · [adaptive DMA CI](docs/subprojects/Strata/STRATA-ADAPTIVE-DMA-CI-2026-12-16.md).
- [TensorFold — expediente](docs/subprojects/TensorFold/README.md) · [regresión CUDA memory](docs/subprojects/TensorFold/CUDA-MEMORY-REGRESSION-2026-11-01.md) · [lazy scratch fix PR1879](docs/subprojects/TensorFold/CUDA-LAZY-SCRATCH-FIX-PR1879-2026-11-02.md).
- [TensorFold Web — baseline](docs/subprojects/TensorFold/TENSORFOLD-WEB-BASELINE-2026-11-03.md) · [roadmap](docs/subprojects/TensorFold/TENSORFOLD-WEB-ROADMAP.md) · [PAKE validation](docs/subprojects/TensorFold/tensorfold-web/PAKE-VALIDATION.md).
- [SGF — revisión algorítmica](docs/subprojects/SGF/ALGORITHM-REVIEW.md) · [informe de oportunidades ES](docs/subprojects/SGF/INFORME-SGF-RS-OPORTUNIDADES-MOTORES-2026-12-22.md) · [plan de fases 1–2](docs/subprojects/SGF/PLAN-FASES-1-2-EJECUCION-INMEDIATA-2026-12-22.md) · [estado de validación semántica](docs/subprojects/SGF/PHASE1-SEMANTIC-VALIDATION-STATUS-2026-12-22.md).
- [FWEM-RS — expediente y puentes](research/experiments/fwem-rs-reference-20261221/README.md).

### E. Benchmarks, ejecuciones y evidencia

- [Inventario maestro de modelos y motores](docs/benchmarks/INVENTARIO_MODELOS_Y_MOTORES.md) · [índice de informes de inferencia](docs/reports/indice-informes-inferencia-LEONES-2026-11-11.md).
- [Informe denso octubre 2026 ES](docs/benchmarks/report-inferencia-dense_Octubre26.md) · [EN](docs/reports/report-inference-dense-october-2026.md) · [inventario comparativo Ubuntu/MSI 30-10](docs/benchmarks/inventario-comparativo-ejecuciones-modelos-ubuntu-2026-10-30.md).
- [Qwen3.5-4B — tres runtimes](docs/benchmarks/qwen35-4b-three-runtimes-2026-10-20.md) · [cuatro engines](docs/benchmarks/qwen35-4b-four-engines-2026-10-20.md) · [cuatro runtimes](docs/benchmarks/qwen35-4b-four-runtimes-2026-10-21.md) · [CSVs](docs/benchmarks/qwen35-4b-three-runtimes-2026-10-20.csv).
- [Qwen3-30B-A3B IQ3_XXS — head-to-head Strata/llama.cpp](docs/benchmarks/artifacts/qwen3-30b-a3b-iq3-xxs/head-to-head-20261021/README.md) · [manifiesto de archivo](docs/benchmarks/artifacts/qwen3-30b-a3b-iq3-xxs/head-to-head-20261021/raw-archive-manifest.md).
- [Qwen4 — Pithos Vulkan frente a llama.cpp CUDA](docs/reports/2026-12-05-pithos-vs-llama-cpp-qwen4.md) · [evidencia y hashes](docs/reports/evidence/qwen4-2026-12-05/README.md).
- [Pithos 0.9.2 — Qwen4 Vulkan](docs/subprojects/Pithos/validation/2026-12-05-pithos-0.9.2-qwen4-vulkan.md) · [llama.cpp v1.1.1 — Qwen4 CUDA](docs/subprojects/llama.cpp/validation/2026-12-05-llama-cpp-v1.1.1-qwen4-cuda.md).
- [Qwen4 Strata GSQ-RCO IQ3_XXS](docs/subprojects/Strata/QWEN4-35B-A3B-GSQ-RCO-IQ3-XXS-MSI-2026-12-08.md) · [Strata Inkling SQ10](docs/benchmarks/strata-inkling-sq10-2026-11-23.md).
- [TensorFold MoE — análisis forense ES](docs/reports/analisis-forense-tensorfold-moe-2026-10-24.md) · [EN](docs/reports/analisis-forense-tensorfold-moe-2026-10-24-en.md).
- [LFM3 dual-host](docs/reports/lfm3-1.7b-dual-host-compare-20261029.md) · [LFM3 CUDA MSI](docs/reports/lfm3-1.7b-rtx3050-cuda-20261028.md) · [Ling 3.0 Tiny MSI](docs/reports/ling-3.0-tiny-ubuntu-msi-rtx3050-2026-10-29.md) · [Ling 3.0 Tiny GB BXi7](docs/reports/ling-3.0-tiny-ubuntu-gb-bxi7-5500-2026-10-29.md).
- [Picchio — RAM dual-channel](docs/reports/picchio-ram-dual-channel-msi-2026-11-08.md) · [evidencia](docs/reports/evidence/picchio-dual-channel-2026-11-08/README.md).
- [TwIL-8B](docs/benchmarks/TwIL-8B-Q4_K_M-RTX3050-2026-11-05.md) · [MiniCPM5-2B](docs/MINICPM5-2B-RTX3050-2026-11-11.md) · [Spark-X2.6-4B](docs/benchmarks/spark-x26-4b-abliterated-rtx3050-2026-10-30.md) · [Cosmic Lightning](docs/benchmarks/cosmic-lightning/INFORME-COSMIC-LIGHTNING-2026-10-31.md).
- [Comparativa experimental TensorFold/llama.cpp Qwen3.5](docs/experimental/inventario-comparativo-qwen35-tensorfold-llamacpp-2026-10-20.md) · [TensorFold resultados locales](docs/experimental/tensorfold-qwen35-local-results-2026-10-19.md) · [TensorFold memory admission](docs/experimental/qwen35-4b-tensorfold-memory-admission-pr1879-2026-11-02.md) · [CUDA NVRTC probe](docs/experimental/rustingstrata-cuda-nvrtc-probe-2026-10-20.md).
- [BC250 — direct-link KV hotswap 2 nodos](docs/experimental/BC250-2N-DIRECT-LINK-KV-HOTSWAP-EXPERIMENT.md) · [3 nodos](docs/experimental/BC250-3N-HOTSWAP-KV-EXPERIMENT.md).

### F. Móvil, ARM, Android y edge

- [Mobile-LLMs-ARM — plataforma](docs/subprojects/Mobile-LLMs-ARM/README.md) · [roadmap](docs/subprojects/Mobile-LLMs-ARM/ROADMAP.md) · [fuentes](research/mobile-llms-arm/sources.json).
- **Xiaomi Mi 9T Pro:** [protocolo benchmark](docs/subprojects/Mobile-LLMs-ARM/devices/XIAOMI-MI-9T-PRO-BENCHMARK-PROTOCOL.md) · [runtime matrix](docs/subprojects/Mobile-LLMs-ARM/devices/XIAOMI-MI-9T-PRO-RUNTIME-MATRIX.md) · [test plan](docs/subprojects/Mobile-LLMs-ARM/devices/XIAOMI-MI-9T-PRO-TEST-PLAN.md) · [LFM2 700M](docs/subprojects/Mobile-LLMs-ARM/devices/XIAOMI-MI-9T-PRO-LLAMA-CPP-LFM2-700M-20261123.md) · [LFM2 2.6B](docs/subprojects/Mobile-LLMs-ARM/devices/XIAOMI-MI-9T-PRO-LLAMA-CPP-LFM2-2.6B-20261123.md) · [Qwen2.5-Coder 3B](docs/benchmarks/mi-9t-pro-qwen25-coder3b-2026-11-24.md).
- **Samsung Galaxy A30s:** [investigación del dispositivo](docs/subprojects/Mobile-LLMs-ARM/devices/SAMSUNG-GALAXY-A30S-RESEARCH-2026-12-16.md) · [inventario Vulkan](docs/subprojects/Mobile-LLMs-ARM/devices/SAMSUNG-A30S-VULKAN-HARDWARE-INVENTORY-2026-12-16.md) · [Vulkan compute físico](docs/subprojects/Mobile-LLMs-ARM/devices/SAMSUNG-A30S-VULKAN-COMPUTE-PHYSICAL-2026-12-16.md) · [Debian PRoot baseline](docs/subprojects/Mobile-LLMs-ARM/devices/SAMSUNG-A30S-DEBIAN-PROOT-LLM-BASELINE-2026-12-18.md).
- **Samsung Galaxy S6 Edge+:** [plan Android/Linux/LLM](docs/subprojects/Mobile-LLMs-ARM/devices/SAMSUNG-GALAXY-S6-EDGE-PLUS-PLAN.md).
- **Xiaomi raphael / Linux 7.3:** [estado de dispositivo](research/mobile-llms-arm/raphael-device-status-2026-12-17.md) · [acceptance matrix](research/mobile-llms-arm/raphael-linux-7.3-acceptance-matrix-2026-12-16.md) · [source lineage](research/mobile-llms-arm/raphael-linux-7.3-source-lineage-2026-12-16.md) · [build provenance](research/mobile-llms-arm/raphael-linux-7.3-build-provenance-audit-2026-12-16.md) · [config reconciliation](research/mobile-llms-arm/raphael-linux-7.3-config-reconciliation-2026-12-16.md) · [DT bindings](research/mobile-llms-arm/raphael-linux-7.3-dt-bindings-audit-2026-12-16.md) · [stable base](research/mobile-llms-arm/raphael-linux-7.3-stable-base-2026-12-16.md) · [UEFI audit](research/mobile-llms-arm/raphael-linux-uefi-audit-2026-12-15.md) · [MSI handoff](research/mobile-llms-arm/raphael-linux-7.3-msi-handoff-2026-12-16.md) · [7.3.9 DTB schema fixes](research/mobile-llms-arm/raphael-linux-7.3.9-dtb-schema-fixes-2026-12-16.md) · [7.3.9 FastRPC conflict](research/mobile-llms-arm/raphael-linux-7.3.9-fastrpc-conflict-2026-12-16.md).
- [Android native inference runtimes](docs/subprojects/Mobile-LLMs-ARM/integrations/ANDROID-NATIVE-INFERENCE-RUNTIMES-2026-11-26.md) · [Mobile-Home-Servers](docs/subprojects/Mobile-Home-Servers/README.md) · [validación Mobile-Home-Servers](docs/subprojects/Mobile-Home-Servers/VALIDATION-PROTOCOL.md).

### G. Agentes, evaluación y metodología

- [LEONES Agentic Benchmark](benchmarks/agentic/README.md) · [roadmap](benchmarks/agentic/ROADMAP.md) · [scoring](benchmarks/agentic/SCORING.md) · [FreeToken MoE benchmark](benchmarks/agentic/FREETOKEN-MOE-BENCHMARK.md).
- [LEONES Lab Agent](projects/leones-lab-agent/README.md) · [manifest de benchmark](projects/leones-lab-agent/docs/benchmark-manifest-v1.md).
- [Agent Use Case Observatory](docs/subprojects/AGENT-USE-CASE-OBSERVATORY/README.md) · [contrato de harnesses](docs/AGENT_HARNESSES.md) · [Buddy](docs/subprojects/buddy/README.md).
- [E2E LEONES](research/e2e/README.md) · [NEPENTHES — índice maestro](research/moe/tandem.cpp/NEPENTHES-INDEX.md) · [campañas](research/moe/tandem.cpp/NEPENTHES-CAMPAIGNS.md) · [roadmap](research/moe/tandem.cpp/NEPENTHES-ROADMAP.md) · [software P0](research/moe/tandem.cpp/NEPENTHES-SOFTWARE-P0-STATUS-20261120.md).
- [SGF-RS — revisión de fundamentos](docs/research/sgf-foundations-review-2026-12-15.es.md) · [oportunidades para motores](docs/subprojects/SGF/INFORME-SGF-RS-OPORTUNIDADES-MOTORES-2026-12-22.md).
- [Auditoría de nvdriver GA107](docs/subprojects/nvdriver/GA107-KERNEL-AUDIT-2026-11-30.md).

### H. Índices canónicos y catálogos navegables

- [Índice recursivo de proyectos de investigación](docs/research/RESEARCH-PROJECTS-INDEX.md).
- [Índice de informes de inferencia](docs/reports/indice-informes-inferencia-LEONES-2026-11-11.md).
- [Inventario maestro de modelos y motores](docs/benchmarks/INVENTARIO_MODELOS_Y_MOTORES.md).
- [Observatorio visual de investigación](web/investigacion.html) · [catálogo de investigación JSON](web/data/research-projects.json).
- [Discovery Atlas](web/discovery-atlas.html) · [feed de prospección](web/data/prospeccion.json).

**Regla de mantenimiento:** cada nueva investigación o experimento con identidad propia debe tener un expediente canónico con objetivo, fuentes, estado de evidencia, resultados, límites y siguientes pasos; después debe añadirse aquí y al índice recursivo. No crear entradas separadas para cada log, traducción, artefacto o subdocumento de una misma campaña. Los documentos históricos permanecen listados y se marcan como históricos/sustituidos cuando corresponda; no se borran silenciosamente.

## Catálogo completo de investigación

El inventario recursivo de proyectos, subproyectos y líneas de investigación de LEONES —con descripción, ubicación canónica, potencial, estado documental y reglas para evitar duplicidades— está disponible en el **[Observatorio visual de investigación](web/investigacion.html)** y en su [índice canónico Markdown](docs/research/RESEARCH-PROJECTS-INDEX.md). El observatorio se reconstruye diariamente mediante GitHub Actions y propone actualizaciones mediante PR. Para navegar por el trabajo experimental y sus resultados, consultar también el [inventario maestro de modelos y motores](docs/benchmarks/INVENTARIO_MODELOS_Y_MOTORES.md) y el [índice de informes de inferencia](docs/reports/indice-informes-inferencia-LEONES-2026-11-11.md).

### Cobertura temática de la investigación

- **Arquitectura, sistemas y despliegue:** [Unkernel + Box](research/unkernel-box/README.md), [ODS](docs/subprojects/ODS/README.md), [ODS + Magnitude](docs/subprojects/ODS-Magnitude-INTEGRATION.md), [Atomic Chat / Magnitude / ODS](research/atomic-chat-magnitude-ods-inference-architecture-2026-11.md), [LocalAI 5.0](research/localai-v5-integration-2026-11.md) y [REDIL](docs/subprojects/REDIL-IA-distribuida/README.md).
- **Motores, inferencia y optimización:** [inventario maestro](docs/benchmarks/INVENTARIO_MODELOS_Y_MOTORES.md), [NEPENTHES](research/moe/tandem.cpp/NEPENTHES-INDEX.md), [TensorFold](docs/subprojects/TensorFold/README.md), [llm.asm](https://github.com/robertosantosx2/LEONES/tree/main/projects/llm-asm), [Edge0](research/edge0-comparativa-open-source-2026-10.md), [Project Maya](research/project-maya-2026-10.md), [Clover](research/clover-35b-a3b-preview-experimental-2026-10.md) y [DSpine](https://github.com/robertosantosx2/LEONES/pull/143).
- **Modelos, runtimes y benchmarks:** [índice de informes de inferencia](docs/reports/indice-informes-inferencia-LEONES-2026-11-11.md), [comparativas Qwen3.5-4B](docs/benchmarks/qwen35-4b-three-runtimes-2026-10-20.md), [Qwen3-30B-A3B](docs/benchmarks/artifacts/qwen3-30b-a3b-iq3-xxs/head-to-head-20261021/README.md), [TwIL-8B](docs/TWIL-8B-Q4_K_M-RTX3050-2026-11-05.md), [MiniCPM5](docs/MINICPM5-2B-RTX3050-2026-11-11.md), [Pithos/LFM3](docs/PITHOS-LFM3-1.7B-RTX3050-2026-11-07.md), Strata/Inkling (ver inventario maestro) y campañas móviles ARM.
- **Agentes, harnesses y evaluación:** [Agent Use Case Observatory](docs/subprojects/AGENT-USE-CASE-OBSERVATORY/README.md), [LEONES Agentic Benchmark](benchmarks/agentic/README.md), [LEONES Lab Agent](projects/leones-lab-agent/README.md), [Buddy](docs/subprojects/buddy/README.md) y [contrato de harnesses](docs/AGENT_HARNESSES.md).
- **Adaptación, datos y técnicas:** [fine-tuning](finetuning/README.md), [cuantización](quant/README.md), [Open-dCoder](docs/subprojects/Open-dCoder/README.md), [ASR LocalAI/Parakeet](research/localai-parakeet-integration.md) e [iWSP](docs/investigacion-prospectiva/iWSP-Interpretable-Weight-Space-Programming-2026-11.md).
- **Móvil y edge:** [Mobile-LLMs-ARM](docs/subprojects/Mobile-LLMs-ARM/README.md), [LG-H930](research/mobile-llms-arm/sources.json) y [Xiaomi Mi 9T Pro](hardware/XIAOMI-MI-9T-PRO-6GB.md).

Este README es una puerta de entrada, no duplica los informes. El índice recursivo enumera las líneas con identidad propia; los índices de campañas enlazan evidencia, artefactos y resultados. Cada documento conserva su clasificación real (REVIEWED, TESTED, CI-VALIDATED, MEASURED, ESTIMATED o PENDING). La presencia en el catálogo no implica aprobación, integración, benchmark físico ni aceptación.
