# LEONES — Compendio maestro de trabajos, ejecuciones y evidencias

**Corte:** 2026-12-02  
**Repositorio:** [robertosantosx2/LEONES](https://github.com/robertosantosx2/LEONES)  
**Propósito:** índice consolidado de las líneas de trabajo, experimentos, ejecuciones locales, contribuciones upstream, validaciones automatizadas, resultados y pendientes conocidos de LEONES.

> Este documento es un mapa de navegación y estado, no sustituye los informes primarios ni los artefactos originales. Las métricas se mantienen en sus expedientes de origen. La existencia de código, una compilación o CI verde no equivale a inferencia funcional, benchmark físico ni aceptación.

## 1. Método de trabajo y reglas de evidencia

LEONES aplica **Human-Directed Agentic Engineering (HDAE)**: dirección y aceptación humanas; investigación, implementación, pruebas y documentación ejecutadas dentro de un alcance autorizado; checkpoints persistentes y evidencia verificable.

Referencias normativas:
- [README y metodología HDAE](../../README.md)
- [Directiva HDAE](../engineering/HDAE-DIRECTIVE.md)
- [Referencia HDAE fijada](../engineering/HDAE-REFERENCE.md)
- [Checkpoint de adopción](../engineering/HDAE-CHECKPOINT.md)

Reglas para interpretar este compendio:

| Estado | Significado |
|---|---|
| DISCOVERED / RESEARCHED | Descubrimiento o análisis documental; no implica instalación ni ejecución. |
| IMPLEMENTED | Código o documentación preparados; no implica que se hayan compilado o ejecutado. |
| CI-VALIDATED | Workflows y pruebas automatizadas identificados como satisfactorios. No equivale a prueba física. |
| BUILT | Compilación completada en el entorno indicado. |
| EXECUTED | El programa o modelo se ejecutó realmente en el hardware indicado. |
| FUNCTIONALLY VALIDATED | Se verificó una operación funcional concreta; no necesariamente calidad o paridad. |
| MEASURED | Métricas capturadas con protocolo y condiciones identificables. |
| FAILED / REJECTED | Intento fallido o alternativa descartada, conservando el motivo. |
| PENDING | Gate preparada o investigación abierta sin evidencia de cierre. |

**Separación obligatoria:** ESTIMATED ≠ MEASURED; upstream ≠ LEONES; CI ≠ MSI; carga ≠ inferencia; inferencia ≠ benchmark; resultado puntual ≠ benchmark estadístico.

El flujo habitual es GitHub primero (auditoría, código, documentación, PR y CI) y MSI únicamente para builds, ejecución y mediciones que requieran el hardware real. Los trabajos de bajo impacto se ejecutan de forma acotada, con logs, estado, código de salida y hashes cuando corresponda.

## 2. Plataforma principal de validación

Perfil histórico del equipo principal:
- MSI Thin 15 B12UC.
- Intel Core i7-12650H, 16 hilos lógicos.
- NVIDIA RTX 3050 Laptop, 4 GiB, GA107M / SM86.
- Ubuntu 26.04.1 LTS en las campañas recientes.
- Driver NVIDIA 580.178.04; CUDA runtime reportado 13.0; Toolkit 13.4.92.
- RAM observada habitualmente: aproximadamente 14–16 GiB; swap de 32 GiB.

La configuración debe volver a capturarse antes de cada campaña: kernel, RAM disponible, swap, VRAM, procesos concurrentes, temperaturas, potencia y espacio libre. No tratar este perfil histórico como estado en tiempo real.

Referencia: [perfil MSI](../../hardware/UBUNTU-MSI-THIN-15-B12UC.md).

## 3. Experimentos de inferencia y rendimiento

### 3.1 llm.asm — Qwen3-0.6B, Qwen3-4B y Qwen3-8B

**Qwen3-0.6B Q8_0 — ejecutado y medido en CPU**
- Upstream fijado: `alesha-pro/llm.asm`, commit `48feccbfd57cb669440f31ff64958d95bb8b848e`.
- Exportación a ASMBIN v2 Q8_0, escalas FP16; fichero de 643.469.504 bytes.
- Build `FAST_Q8=1), tests matemáticos correctos e inferencia CPU en el i7-12650H.
- Escalado hasta 4.080 tokens de entrada + 16 generados: 4.096/4.096 posiciones, exit 0, sin swap reportado.
- En la prueba de frontera: prefill 33,09 tok/s, decode 17,27 tok/s y RSS máximo 1.501 MiB. En el prompt lingüístico corto se registró decode de 62,84 tok/s en una ejecución distinta.
- Campaña exploratoria de una ejecución por tamaño; los IDs sintéticos repetidos sirven para estrés de contexto, no para evaluar calidad lingüística.

Expediente: [Qwen3-0.6B, contexto completo](../benchmarks/llm-asm-qwen3-0.6b-context-2026-11-25.md).

**Qwen3-4B — exportación e inferencia funcional**
- Checkpoint oficial fijado en `1cfa9a7208912126459214e8b04321603b3df60c`.
- Exportación BF16 sharded → ASMBIN v2 Q8_0: 4.284.422.336 bytes; SHA-256 `8d93d50192f834d592b3ac97ad333472d054b38aee9d609356eb57dd050bf7bc`.
- Exportación, tokenizer y validación nativa NASM completados.
- Dos ejecuciones CPU reales con contexto 128 y cuatro hilos generaron dos tokens cada una; la segunda finalizó E2E con PASS/exit 0.
- Calidad semántica, paridad de logits frente a HF y rendimiento sostenido siguen pendientes.

**Qwen3-8B — auditoría, validadores y campaña CPU**
- Inventario remoto de cinco shards y 399 tensores; preflight de cabeceras/metadata sin descargar payload de pesos.
- Writer streaming ASMBIN, validador Python/NASM, estimador de recursos, contrato provisional para LM head independiente y patch de runtime Linux CPU-only.
- Workflows de CI cubrieron tests Python, preflight, exportador, validador y builds Linux/bare-metal.
- La validación MSI posterior incluyó exportación/inferencia funcional CPU y campañas específicas; no debe confundirse con la validación metadata-only.
- La campaña A/B AVX2 vs AVX-VNNI del 2026-12-02 terminó PASS, exit 0: 20 ejecuciones medidas, 10 pares, Qwen3-8B Q8_0, contexto 2048, dos turnos de 512 tokens, cuatro hilos, CPU 4–7, GPU no utilizada.
- Agregados comunicados: AVX2 4,8779 tok/s prefill y 4,3264 tok/s decode; AVX-VNNI 4,8242 y 4,2730 tok/s. Diferencias descriptivas pequeñas, sin ganador estadístico: IC95% de la diferencia emparejada de elapsed [-23,7525 s; +30,4685 s], p-value no calculado. Se observó presión de paginación relevante.
- Los originales `run.log`, `run.state`, `results.tsv`, `paired.tsv`, `summary.txt` y `SHA256SUMS` siguen pendientes de transferencia y verificación byte a byte desde el MSI. El expediente registra hashes comunicados, no afirma que los ficheros estén archivados.

Referencias:
- [Subproyecto llm.asm-Qwen4B](../../projects/llm.asm-qwen4B/README.md)
- [Expediente Qwen3-8B A/B, rama de documentación](https://github.com/robertosantosx2/LEONES/tree/docs/qwen3-8b-avx2-vnni-campaign-2026-12-02/projects/llm.asm-qwen4B/artifacts/msi-2026-12-02/qwen3-8b-avx2-vnni)
- [PR #303 — parser interactivo](https://github.com/robertosantosx2/LEONES/pull/303), integrado.
- [PR #304 — parser de listas de tokens y finalización](https://github.com/robertosantosx2/LEONES/pull/304), integrado.
- [PR #305 — dossier A/B AVX2/VNNI](https://github.com/robertosantosx2/LEONES/pull/305), abierto en el corte.
- [PR #299 — trabajo Qwen3-8B](https://github.com/robertosantosx2/LEONES/pull/299), draft en el último estado consultado.

### 3.2 TensorFold — inferencia CUDA y corrección de scratch

- Qwen3.5-2B y Qwen3.5-4B se ejecutaron y midieron en campañas anteriores.
- Se investigó una regresión de memoria CUDA: la reserva anticipada de scratch dependía de la capacidad máxima de filas; se desarrolló una asignación diferida, separando scratch del arena de pesos.
- Parche upstream PR #1879: cinco archivos; build CUDA 114/114 para SM86; tests host 43/43; ejecución real RTX 3050 hasta 512 filas; step/window byte-identical en 64/256/512 y decode alrededor de 56,5 tok/s en la prueba documentada.
- El workspace INT8 creció hasta 128 filas. Siguen pendientes A/B idéntico, draft:false, prompts reanudados, concurrencia y backends no CUDA.
- Se registraron también rechazos OOM y un fallo de compilación posterior por discrepancia de opciones Zig; no deben ocultarse ni confundirse con los resultados previos válidos.
- TensorFold Web tiene un baseline funcional documentado con TensorFold 1.2.0 y conversación E2E; el desarrollo posterior de la interfaz mantiene sus propias gates.

Referencias:
- [Índice TensorFold](../subprojects/TensorFold/README.md)
- [Corrección CUDA lazy scratch / PR #1879](../subprojects/TensorFold/CUDA-LAZY-SCRATCH-FIX-PR1879-2026-11-02.md)
- [Auditoría de regresión CUDA](../subprojects/TensorFold/CUDA-MEMORY-REGRESSION-2026-11-01.md)
- [TensorFold Web baseline](../subprojects/TensorFold/TENSORFOLD-WEB-BASELINE-2026-11-03.md)

### 3.3 Strata — Inkling 2 Mini

Se mantienen separados dos artefactos distintos:

**Inkling-2-Mini SQ-10 (.strata)**
- Strata Terminal 0.2.20 / engine 0.1.66 CUDA, SM86.
- MSI RTX 3050, contexto 8192, paralelismo 1, visión y drafting desactivados.
- Salud/API y cinco respuestas funcionales verificadas; se probó recuperación de historial con reenvío HTTP.
- Generación observada 1,8–2,8 tok/s; snapshot VRAM 3505/4096 MiB.
- No es benchmark normalizado ni demuestra memoria persistente o integración con REDIL/ODS.

**Inkling-2-Mini-GSQ-RCO-IQ2_S.gguf**
- GGUF original: 8.975.863.424 bytes; SHA-256 `3a94bfe6e8f2741a438c0356fdc6a96ced55d453c3215e7b10a7bedcc470bd26`.
- PR #1: corrección de lectura CPU cold-store para distinguir offsets GGUF/safetensors de offsets nativos .strata.
- PR #2: CUDA Managed Trunk y política conservadora de expertos fríos.
- En MSI se validó inferencia CUDA y generación semántica real; 200.058 logits finitos, NaN/Inf 0.
- En arena host pageable, A/B ctx256, prompt8, gen8, workers8, KV FP16: GPU exacta 0,4 ppts / 0,3 tok/s; CPU cold 0,8 ppts / 1,1 tok/s; automático 0,7 ppts / 0,9 tok/s. La heurística automática selecciona CPU en este escenario pageable.
- No demuestra que CPU gane con arena pinned-direct. Benchmark largo y arena pinned pendientes; PR #2 estaba abierto para revisión en el expediente.

Referencias:
- [Expediente GSQ-RCO CUDA](../subprojects/Strata/INKLING-2-MINI-GSQ-RCO-CUDA-PR1-PR2-2026-11-28.md)
- [Expediente SQ-10](../benchmarks/strata-inkling-sq10-2026-11-23.md)
- [Índice Strata](../subprojects/Strata/README.md)

### 3.4 llama.cpp, Pithos, Kinetic y otros motores

Los experimentos previos de inferencia y comparativas multi-runtime incluyen:
- llama.cpp CUDA con Qwen3.5-4B, Qwen3-30B-A3B, Clover-35B-A3B, LFM3-1.7B, Ling 3.0 Tiny, Spark-X2.6-4B y TwIL-8B.
- Comparativa TensorFold / llama.cpp / RustingStrata con Qwen3.5-4B.
- Head-to-head Qwen3-30B-A3B IQ3_XXS entre Strata y llama.cpp.
- Pithos 0.5.1 y 0.6.1 con LFM3-1.7B y LFM2.5-8B-A1B, pruebas CPU/OpenCL/Vulkan; se documentó el requisito de `TMPDIR` fuera de `/tmp` para el caso OpenCL con EDQUOT.
- Kinetic 0.1.0 con LFM3-1.7B: benchmark formal de cinco repeticiones, PP512 4.371,41 tok/s y TG128 137,56 tok/s; RAD-1 edit256 es métrica separada. Se documentó la limitación de toolchain del intento de compilación posterior.
- Magnitude 0.2.10 no reconoció Qwen3.5-4B; 0.2.15 quedó instalado y con servicio operativo/catálogo consultado, sin inferencia medida en ese estado.
- Spark-X2.6-4B, Ling 3.0 Tiny, TwIL-8B y MiniCPM5-2B tienen informes de ejecución específicos.
- Qwen3.5-9B y otros modelos mayores incluyen evaluaciones de viabilidad estimadas; no contarlas como inferencia física si el expediente no la acredita.
- Tandem/llama.cpp CPU-MoE: Qwen3.5-35B-A3B IQ2_XXS con decode registrado de 35,6 tok/s en una prueba no-thinking; consolidación de evidencia bruta pendiente.

Índices y expedientes:
- [Inventario maestro de modelos y motores](../benchmarks/INVENTARIO_MODELOS_Y_MOTORES.md)
- [Índice de informes de inferencia](../reports/indice-informes-inferencia-LEONES-2026-11-11.md)
- [Informe comparativo de ejecuciones Ubuntu 2026-10-30](../benchmarks/inventario-comparativo-ejecuciones-modelos-ubuntu-2026-10-30.md)
- [Comparativa Qwen3.5-4B, tres runtimes](../benchmarks/qwen35-4b-three-runtimes-2026-10-20.md)

## 4. Otras plataformas: Android y ARM

**Xiaomi Mi 9T Pro, 6 GB**
- Primera inferencia CPU LFM2-700M Q4_K_M con llama.cpp: prefill 120,4 tok/s y generación 40,2 tok/s en una ejecución exploratoria.
- LFM2-2.6B Q4_K_M: dos ejecuciones CPU; prefill 21,6/22,1 tok/s y generación 11,4/11,3 tok/s; repetición exit 0.
- No son benchmarks sostenidos NEPENTHES; sensores y límites térmicos siguen en investigación.

**LG V30 H930**
- Investigación de kernel, Adreno 540, OpenCL y Termux; no elevar a ejecución/benchmark si el expediente no aporta prueba física reproducible.

Referencias:
- [Mobile-LLMs-ARM](../subprojects/Mobile-LLMs-ARM/README.md)
- [Plan de pruebas Mi 9T Pro](../subprojects/Mobile-LLMs-ARM/devices/XIAOMI-MI-9T-PRO-TEST-PLAN.md)
- [Primera inferencia LFM2-700M](../subprojects/Mobile-LLMs-ARM/devices/XIAOMI-MI-9T-PRO-LLAMA-CPP-LFM2-700M-20261123.md)
- [LFM2-2.6B](../subprojects/Mobile-LLMs-ARM/devices/XIAOMI-MI-9T-PRO-LLAMA-CPP-LFM2-2.6B-20261123.md)

## 5. Investigación de sistemas, drivers y runtimes

### 5.1 nvdriver — auditoría NVIDIA GA107
- Se incorporó `QuixiAI/nvdriver` como submódulo Git fijado a `4472b75ccd698fb96b6a3077d283e5a18cd63610`.
- Se documentó auditoría estática de PCI ID RTX 3050 Laptop `10de:25a2`, ruta BothGsp, runtime opt-in y límites de evidencia upstream.
- Decisión: NO-GO para sustituir el driver, instalar/cargar el módulo o probar runtime/CUDA en MSI. GO limitado a investigación documental.
- No se compiló, instaló ni cargó el módulo.
- [PR #301 — submódulo](https://github.com/robertosantosx2/LEONES/pull/301), integrado; [PR #302 — auditoría GA107](https://github.com/robertosantosx2/LEONES/pull/302), abierto en el corte.

### 5.2 NEPENTHES — observabilidad y benchmark reproducible
- Arquitectura para instrumentación llama.cpp/GGML, AIPerf como runner primario, NVML/energía, latencia por token, OpenTelemetry/OTLP, adaptadores y análisis reproducible.
- Existen campañas e implementaciones históricas; la aceptación de cada componente depende del INDEX maestro.
- La telemetría de dispositivo no se atribuye a un proceso si la fuente no lo permite; energía integrada se etiqueta como derivada.
- [INDEX maestro](../../research/moe/tandem.cpp/NEPENTHES-INDEX.md), [README](../subprojects/NEPENTHES/README.md), [PR LEONES #153](https://github.com/robertosantosx2/LEONES/pull/153).

### 5.3 Otros trabajos de arquitectura
Se han documentado diseños, auditorías y prototipos para Unkernel + Box Inference Bridge, REDIL, ODS/Magnitude, Atomic Chat, LocalAI, Open-dCoder, fine-tuning, cuantización y agentes. Su presencia en el catálogo no implica que estén desplegados o validados físicamente.

Referencias de navegación:
- [Índice recursivo de proyectos de investigación](RESEARCH-PROJECTS-INDEX.md)
- [Observatorio visual de investigación](../../web/investigacion.html)
- [Inventario de modelos y motores](../benchmarks/INVENTARIO_MODELOS_Y_MOTORES.md)

## 6. Infraestructura de investigación y automatización LEONES

Además de los experimentos de inferencia, se ha desarrollado infraestructura para mantener el conocimiento y las fuentes reproducibles:

- **Discovery Atlas:** prospección federada de software, modelos, repositorios y papers; catálogo HTML offline, feed JSON y generador.
- **Agent Use Case Observatory:** catálogo de casos, repositorios, Agent Skills, prompts, MCP y workflows; los hallazgos quedan pendientes de revisión.
- **Mobile-LLMs-ARM Observatory:** catálogo móvil/ARM, fuentes, generador y automatización de prospección.
- **Research Projects Index:** inventario recursivo de proyectos, identidades canónicas, estados y enlaces.
- **LEONES Lab Agent:** esqueleto Rust propuesto con comandos de inventario no destructivo (`doctor`, `engines`, `models`, `report`, `version`); compilación y pruebas físicas pendientes según el checkpoint inicial.
- **HDAE:** directiva, referencia fijada, checkpoint y auditoría de adopción.

Estos componentes son infraestructura de investigación y documentación. La ejecución diaria de workflows o la generación de un catálogo no significa que los proyectos descubiertos hayan sido aprobados, instalados o probados.

## 7. Contribuciones, PR y estado de integración

Al corte existen cambios en repositorios propios y externos. Para evitar atribuciones incorrectas:
- Un PR abierto no es una contribución integrada.
- Un PR merged acredita integración de código/documentación, no necesariamente validación física.
- Un PR upstream no convierte automáticamente el benchmark del mantenedor en un resultado LEONES.
- Los hashes y ramas se deben consultar en GitHub para cada actualización del expediente.

Hitos recientes verificables:
- LEONES #303 y #304: correcciones sucesivas del runner Qwen3-8B, integradas en la rama de investigación.
- LEONES #305: documentación de campaña A/B Qwen3-8B, abierta en el corte; transferencia de datos brutos pendiente.
- LEONES #301: submódulo nvdriver integrado; #302 auditoría documental abierta.
- LEONES #299: trabajo Qwen3-8B en draft en el estado consultado.
- TensorFold upstream #1879: corrección CUDA lazy scratch, pendiente de revisión/fusión en el expediente.
- Strata: PR #1 y PR #2 del trabajo GSQ-RCO documentados; el estado debe comprobarse en el repositorio upstream antes de declarar integración.

Este listado es un conjunto de hitos recientes, no una enumeración exhaustiva de los cientos de PR y commits históricos. El historial Git y los expedientes por subproyecto son la autoridad para el inventario completo.

## 8. Pendientes prioritarios conocidos al corte

1. Transferir desde MSI los ficheros originales de la campaña Qwen3-8B AVX2/VNNI y verificar los SHA-256 localmente; actualizar el expediente sin sustituir ni reconstruir los originales.
2. Mantener la conclusión A/B como inconclusa respecto a ganador: presión de paginación, IC que incluye cero y p-value no calculado.
3. Continuar Qwen3-8B solo bajo gates CPU-only ya definidas; no atribuir soporte upstream al contrato provisional del LM head hasta confirmación.
4. Completar validación de calidad/paridad y benchmark sostenido de Qwen3-4B.
5. Para Strata GSQ-RCO, completar las pruebas de arena pinned-direct y benchmark largo antes de generalizar la heurística pageable.
6. Para TensorFold, completar el A/B idéntico y las gates de concurrencia/draft antes de declarar cerrada la regresión.
7. Mantener el NO-GO de nvdriver para cualquier instalación/carga física hasta disponer de una gate nueva y autorización explícita.
8. Seguir el INDEX maestro de NEPENTHES para el orden y aceptación de sus tareas.
9. Reconciliar los informes históricos con el inventario maestro y archivar los logs que todavía solo existen en el MSI.

## 9. Índices canónicos que deben mantenerse sincronizados

- [Inventario maestro de modelos y motores](../benchmarks/INVENTARIO_MODELOS_Y_MOTORES.md)
- [Índice de informes de inferencia](../reports/indice-informes-inferencia-LEONES-2026-11-11.md)
- [Índice de proyectos de investigación](RESEARCH-PROJECTS-INDEX.md)
- [README raíz](../../README.md)
- [Perfil MSI](../../hardware/UBUNTU-MSI-THIN-15-B12UC.md)
- [INDEX NEPENTHES](../../research/moe/tandem.cpp/NEPENTHES-INDEX.md)

---

**Nota de mantenimiento:** añadir cada nueva campaña en el índice correspondiente y enlazar su expediente primario, manifiesto, logs y resultados. No copiar tablas de métricas sin conservar protocolo, modelo/hash, motor/commit, hardware, contexto, prompt/generación, hilos, backend, repeticiones y clasificación de evidencia. Actualizar fecha de corte y estados únicamente después de verificar la rama/commit y los artefactos reales.
