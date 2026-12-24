# LEONES — Índice documental canónico

Esta carpeta contiene la documentación técnica, arquitectónica, operativa, de decisiones y de diseño web de LEONES. Este README es el **mapa documental canónico**: cada subsistema importante debe poder localizarse desde aquí y, a su vez, su README debe enlazar con sus fases, contratos, validación y piezas de implementación relevantes.

## Regla de documentación por fases

Toda fase que se declare **completada y aceptada** debe dejar un paquete documental profundo y enlazado. El protocolo está en [`DOCUMENTATION_PROTOCOL.md`](DOCUMENTATION_PROTOCOL.md).

```text
fase → implementación → validación → aceptación
                         ↓
                 documentación
                         ↓
                 enlaces / índice
                         ↓
                    cierre
```

## Índice principal

### Arquitectura y fundamentos

- [`PICCHIO-MOE-IMPLEMENTATION-REFERENCE-2026-11-08.md`](PICCHIO-MOE-IMPLEMENTATION-REFERENCE-2026-11-08.md) — referencia principal de Picchio MoE: estado medido, diagnóstico pinned host, revisión TensorFold/tandem.cpp, diseño de async H→D, fases, invariantes y gates de validación.

- [`ARCHITECTURE.md`](ARCHITECTURE.md) — arquitectura global, pipeline y vocabulario.
- [`PILLARS.md`](PILLARS.md) — pilares del sistema.
- [`PLATFORMS.md`](PLATFORMS.md) — plataformas y perfiles.
- [`FROZEN_DECISIONS.md`](FROZEN_DECISIONS.md) — decisiones congeladas.
- [`ROADMAP.md`](ROADMAP.md) — evolución prevista.
- [`subprojects/NEPENTHES/README.md`](subprojects/NEPENTHES/README.md) — NEPENTHES: observabilidad universal de inferencia, AIPerf como runner primario, NVML/energía, latencia por token, OpenTelemetry/OTLP y adaptadores.
- [`subprojects/NEPENTHES/ROADMAP.md`](subprojects/NEPENTHES/ROADMAP.md) — prioridades, secuencia de PR, gates de validación y plan de desarrollo.
- [`subprojects/NEPENTHES/AIPERF-INTEGRATION.md`](subprojects/NEPENTHES/AIPERF-INTEGRATION.md) — especificación del runner AIPerf, artefactos, normalización y etapas de compatibilidad.
- [`subprojects/REDIL-IA-distribuida/README.md`](subprojects/REDIL-IA-distribuida/README.md) — REDIL: propuesta de IA distribuida especializada por nodos, modelos candidatos, clases de hardware y plan de validación.
- [`subprojects/TensorFold/README.md`](subprojects/TensorFold/README.md) — TensorFold: runtime de inferencia local; auditoría de memoria CUDA Qwen3.5-4B, capacidad de prompt y evidencia en RTX 3050.
- [`subprojects/REDIL-IA-distribuida/ARQUITECTURA-VISUAL.md`](subprojects/REDIL-IA-distribuida/ARQUITECTURA-VISUAL.md) — diagrama vectorial de la arquitectura completa de REDIL y sus roles de máquina.
- [`subprojects/REDIL-IA-distribuida/DISTRIBUTED-LLAMA-EXPERIMENTAL.md`](subprojects/REDIL-IA-distribuida/DISTRIBUTED-LLAMA-EXPERIMENTAL.md) — evaluación experimental de Distributed Llama y plan de implantación por fases; pendiente de pruebas físicas.
- [`subprojects/REDIL-IA-distribuida/DISTRIBUTED-LLAMA-REDIL.svg`](subprojects/REDIL-IA-distribuida/DISTRIBUTED-LLAMA-REDIL.svg) — diagrama del adaptador Distributed Llama como backend opcional detrás del gateway REDIL.
- [`DOCUMENTATION_PROTOCOL.md`](DOCUMENTATION_PROTOCOL.md) — protocolo obligatorio de cierre y navegación documental.

### Fuentes de conocimiento

- [`sources/README.md`](sources/README.md) — registro y fichas de fuentes externas integradas.
- [`sources/KNOWLEDGE-FICHA-CONTRACT.md`](sources/KNOWLEDGE-FICHA-CONTRACT.md) — contrato editorial de las fichas.
- [`sources/KNOWLEDGE-REGISTRY.md`](sources/KNOWLEDGE-REGISTRY.md) — inventario semántico y estado de homogeneización.
- [`sources/FREETOKEN.md`](sources/FREETOKEN.md) — FreeToken.
- [`sources/FREETOKEN-EL-OTRO-FREETOKEN.md`](sources/FREETOKEN-EL-OTRO-FREETOKEN.md) — «El otro FreeToken» / Odysseus.
- [`sources/LLMFIT.md`](sources/LLMFIT.md) — LLMFit como preselector hardware-aware.
- [`sources/LLMFIT-REAL-HARDWARE-2026-08-20.md`](sources/LLMFIT-REAL-HARDWARE-2026-08-20.md) — verificación técnica de LLMFit con hardware real.
- [`sources/AIRLLM.md`](sources/AIRLLM.md) — AirLLM como runtime candidato memory-constrained.
- [`sources/ODS.md`](sources/ODS.md) — ODS como capa de despliegue.
- [`sources/MAGNITUDE.md`](sources/MAGNITUDE.md) — Magnitude como agente e inference engine local.
- [`sources/TINKER-AI-SKILL.md`](sources/TINKER-AI-SKILL.md) — Tinker AI Skill: preparación de datasets, LoRA remoto, evaluación y exportación GGUF para crear modelos especialistas.
- [`sources/TEXT-DIFFUSION-LLMS-2026-10-30.md`](sources/TEXT-DIFFUSION-LLMS-2026-10-30.md) — catálogo de modelos de difusión de texto, memoria/cuantización, compatibilidad de runtimes, rendimiento externo y metodología de benchmark LEONES.
- [`sources/LOCAL-RUNTIMES-2026.md`](sources/LOCAL-RUNTIMES-2026.md) — radar de runtimes locales.
- [`sources/LOCAL-INFERENCE-2026.md`](sources/LOCAL-INFERENCE-2026.md) — infraestructura de inferencia.
- [`sources/LOCAL-INFERENCE-2026-CANDIDATES.md`](sources/LOCAL-INFERENCE-2026-CANDIDATES.md) — candidatos de infraestructura.
- [`sources/LOCAL-INFERENCE-2026-VERIFICATION.md`](sources/LOCAL-INFERENCE-2026-VERIFICATION.md) — verificación primaria de infraestructura.
- [`sources/ARTIFICIAL_ANALYSIS_OPTIMA_AGENTIC_BENCHMARKS.md`](sources/ARTIFICIAL_ANALYSIS_OPTIMA_AGENTIC_BENCHMARKS.md) — benchmarks y evaluación agentiva.
- [`sources/BUDDY_HARNESS.md`](sources/BUDDY_HARNESS.md) — referencia de harness/evaluación.
- [`sources/MOZILLA_OPEN_SOURCE_AI_ECOSYSTEM.md`](sources/MOZILLA_OPEN_SOURCE_AI_ECOSYSTEM.md) — ecosistema Open Source AI identificado por Mozilla.

Las cuatro capas de conocimiento permanecen separadas: **fuente → evidencia → estimación → medición LEONES**. Una ficha puede enlazar las cuatro, pero nunca presentarlas como equivalentes.

### Atlas y recomendación

- [`../atlas/README.md`](../atlas/README.md) — Atlas como capa canónica de conocimiento.
- [`RESULT_SCHEMA.md`](RESULT_SCHEMA.md) — contrato de resultados.
- [`phases/2026-08-atlas-expanded/`](phases/2026-08-atlas-expanded/) — H06: Atlas ampliado.
- [`phases/2026-08-atlas-recommendation-pipeline/`](phases/2026-08-atlas-recommendation-pipeline/) — H10: Atlas → recomendador.
- [`completed/H10-ATLAS-RECOMMENDER-PIPELINE.md`](completed/H10-ATLAS-RECOMMENDER-PIPELINE.md) — guía de mantenimiento del pipeline cerrado.

### Hardware, fit, precios y economía

- [`phases/2026-08-hardware-matrix/`](phases/2026-08-hardware-matrix/) — matriz hardware.
- [`completed/H08-HARDWARE-MATRIX.md`](completed/H08-HARDWARE-MATRIX.md) — guía de mantenimiento de la matriz.
- [`integrations/LLMFIT/README.md`](integrations/LLMFIT/README.md) — integración documental de LLMFit.
- [`phases/2026-08-hardware-pricing/`](phases/2026-08-hardware-pricing/) — precios de hardware.
- [`atlas-hardware-price-integration.md`](atlas-hardware-price-integration.md) — conexión de precios con hardware/Atlas.
- [`phases/2026-08-economic-ranking-v1/`](phases/2026-08-economic-ranking-v1/) — ranking económico.

### Prospección y apertura

- [`PROSPECTION.md`](PROSPECTION.md) — prospección.
- [`DISCOVERY_POLICY.md`](DISCOVERY_POLICY.md) — política de descubrimiento.
- [`FROZEN_PROSPECTION.md`](FROZEN_PROSPECTION.md) — reglas congeladas de prospección.
- [`SOURCE-DISCOVERY.md`](SOURCE-DISCOVERY.md) — descubrimiento de fuentes.
- [`phases/2026-08-daily-prospection/`](phases/2026-08-daily-prospection/) — H04.
- [`phases/2026-08-jgb-systematic/`](phases/2026-08-jgb-systematic/) — H07 / JGB.
- [`../web/proyectos/atlas/openness/JGB-INDEX.md`](../web/proyectos/atlas/openness/JGB-INDEX.md) — índice JGB publicado en la web.

### Evaluación, benchmarks y evidencia física

- [`QWEN3.5-9B-RTX3050-2026-11-11.md`](QWEN3.5-9B-RTX3050-2026-11-11.md) — evaluación de viabilidad Qwen3.5-9B en RTX 3050 Laptop 4 GiB: arquitectura, presupuesto de memoria, compatibilidad de runtimes, límites de evidencia y plan de validación. [English version](QWEN3.5-9B-RTX3050-2026-11-11-EN.md).

- [`EVALUACION_AGENTIC_TESTS.md`](EVALUACION_AGENTIC_TESTS.md) — evaluación agentiva.
- [`AGENT_HARNESSES.md`](AGENT_HARNESSES.md) — harnesses.
- [`AGENTIC-INVENTORY-2026.md`](AGENTIC-INVENTORY-2026.md) — inventario agentivo.
- [`RESULT_SCHEMA.md`](RESULT_SCHEMA.md) — resultado canónico.
- [`completed/BENCHMARK-MEASURED-EVIDENCE.md`](completed/BENCHMARK-MEASURED-EVIDENCE.md) — evidencia de benchmarks medidos.
- [`completed/PHYSICAL-BENCHMARK-VALIDATION.md`](completed/PHYSICAL-BENCHMARK-VALIDATION.md) — validación física.
- [`completed/H09-CABE-RULA.md`](completed/H09-CABE-RULA.md) — CABE/RULA.
- [`PITHOS-LFM3-1.7B-RTX3050-2026-11-06.md`](PITHOS-LFM3-1.7B-RTX3050-2026-11-06.md) — Pithos 0.5.0, benchmark inicial LFM3-1.7B en RTX 3050.
- [`PITHOS-LFM3-1.7B-RTX3050-2026-11-07.md`](PITHOS-LFM3-1.7B-RTX3050-2026-11-07.md) — Pithos 0.5.1, comparativa CPU/Intel Vulkan/NVIDIA Vulkan y barrido PP/TG; enlaza CSV, registro y script reproducible en `artifacts/pithos-0.5.1-2026-11-07/`.
- [`subprojects/Pithos/validation/2026-12-05-pithos-0.9.2-qwen4-vulkan.md`](subprojects/Pithos/validation/2026-12-05-pithos-0.9.2-qwen4-vulkan.md) — Pithos 0.9.2 con Qwen4-35B-A3B UD-IQ2_XXS en Vulkan, cinco ejecuciones y telemetría MSI RTX 3050.
- [`subprojects/llama.cpp/validation/2026-12-05-llama-cpp-v1.1.1-qwen4-cuda.md`](subprojects/llama.cpp/validation/2026-12-05-llama-cpp-v1.1.1-qwen4-cuda.md) — llama.cpp v1.1.1 con CUDA, cinco ejecuciones válidas y registro de compilación.
- [`reports/2026-12-05-pithos-vs-llama-cpp-qwen4.md`](reports/2026-12-05-pithos-vs-llama-cpp-qwen4.md) — comparación de ambos motores, con cautelas sobre la falta de equivalencia causal entre backends.
- [`reports/evidence/qwen4-2026-12-05/README.md`](reports/evidence/qwen4-2026-12-05/README.md) — índice de los paquetes originales y manifiestos SHA-256 publicados.

### Integraciones

- [`integrations/README.md`](integrations/README.md) — índice de integraciones.
- [`integrations/LLMFIT/README.md`](integrations/LLMFIT/README.md) — LLMFit.
- [`integrations/ODS/README.md`](integrations/ODS/README.md) — ODS.
- [`integrations/Magnitude/README.md`](integrations/Magnitude/README.md) — Magnitude.
- [`integrations/DATA-CONTRACT.md`](integrations/DATA-CONTRACT.md) — contrato de datos.
- [`integrations/E2E.md`](integrations/E2E.md) — validación E2E.
- [`integrations/IN-DEVICE-INSTALLATION-MATRIX.md`](integrations/IN-DEVICE-INSTALLATION-MATRIX.md) — matriz de instalación por dispositivo.

### Gobernanza y operación de agentes

- [`REGLAS-DE-ACTUACION-DE-AGENTES.md`](REGLAS-DE-ACTUACION-DE-AGENTES.md) — norma operativa transversal para agentes: autonomía responsable, investigación, ejecución, validación, trazabilidad, continuidad y comunicación.

### CI/CD, automatización y operación

- [`CI-CD-AUTOMATIZACION.md`](CI-CD-AUTOMATIZACION.md) — automatización.
- [`CI-WORKFLOW-RULES.md`](CI-WORKFLOW-RULES.md) — reglas de workflows.
- [`ACTUALIZACION-CONTINUA.md`](ACTUALIZACION-CONTINUA.md) — actualización continua.
- [`ALERTAS-NOTIFICACIONES.md`](ALERTAS-NOTIFICACIONES.md) — alertas y notificaciones.
- [`ARTIFACT_ACQUISITION.md`](ARTIFACT_ACQUISITION.md) — adquisición de artefactos.

### Diseño y desarrollo web

- [`../web/README.md`](../web/README.md) — referencia obligatoria de la web.
- [`WEB_DESIGN_SYSTEM.md`](WEB_DESIGN_SYSTEM.md) — marco obligatorio de diseño y desarrollo.
- [`UX_OPTIMIZATION.md`](UX_OPTIMIZATION.md) — optimización de UX.

### Fases aceptadas y en curso

- [`phases/README.md`](phases/README.md) — índice de fases e hitos.
- [`completed/README.md`](completed/README.md) — guías pedagógicas de mantenimiento de componentes terminados.

## Mapa de relación entre piezas

```text
PROSPECCIÓN
    ↓
ATLAS / IDENTIDAD / EVIDENCIA
    ↓
JGB + LICENCIAS + HARDWARE
    ↓
LLMFIT → FIT INICIAL
    ↓
MODELO + CUANTIZACIÓN + RUNTIME
    ↓
BENCHMARK LEONES → MEDICIÓN
    ↓
CABE / RULA
    ↓
RECOMENDADOR / ROUTER
    ↓
AGENTES / HARNESS
    ↓
WEB / MANADA
```

ODS y Magnitude se mantienen como integraciones externas medibles; FreeToken, Odysseus, AirLLM, LLMFit y los runtimes documentados en `sources/` son fuentes de conocimiento/referencia que pueden alimentar hipótesis y adaptadores, pero nunca convierten por sí mismos sus claims en mediciones LEONES.

## Regla de estado

Una página puede describir trabajo en curso, pero **solo una fase con validación y aceptación explícita puede aparecer como ACEPTADA**. La documentación debe distinguir siempre entre implementación, fuente, evidencia, estimación, medición y plan futuro.
