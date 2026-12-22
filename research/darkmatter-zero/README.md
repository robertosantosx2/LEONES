# DarkMatter Zero — auditoría arquitectónica y viabilidad local

**Fecha:** 2026-12-22  
**Clasificación:** investigación externa / REVIEWED documental  
**Estado LEONES:** archivada; no instalada, compilada, ejecutada ni medida en MSI  
**Repositorios primarios:**
- Campaña: https://github.com/supernovae/kybern-workshop/tree/main/campaigns/darkmatter-zero
- Arquitectura: https://github.com/supernovae/kybern-workshop/blob/main/campaigns/darkmatter-zero/ARCHITECTURE.md
- Motor: https://github.com/supernovae/model-lab
- Motor README: https://github.com/supernovae/model-lab/blob/main/README.md

## 1. Resumen ejecutivo

DarkMatter Zero plantea una arquitectura de **compilación de lenguaje natural hacia cómputo determinista**. En lugar de permitir que un único modelo controle herramientas, recupere datos, calcule y redacte dentro de un mismo contexto conversacional, divide el trabajo entre un transductor, un verificador discriminativo, una frontera de compilación/verificación Rust y un runtime determinista.

La arquitectura merece seguimiento por su separación explícita entre interpretación, validación, ejecución y presentación. Es complementaria —no sustituta— de los motores de inferencia, las estrategias KV y los sistemas de memoria investigados en LEONES.

**Conclusión de viabilidad:** el runtime y el compilador Rust son candidatos razonables para una primera prueba en el MSI sin GPU. La inferencia de los modelos pequeños parece técnicamente plausible en CPU o CUDA, pero la compatibilidad efectiva, el consumo de memoria y el rendimiento en la RTX 3050 de 4 GB deben medirse. No se ha demostrado que el MSI pueda reproducir el entrenamiento original.

## 2. Arquitectura documentada

Componentes principales declarados por upstream:

1. **Transducer:** modelo generativo que convierte un esquema/capacidades y una petición en una representación intermedia tipada Flat-SSA. La misma familia de modelo participa en la generación de salida, pero en la fase de egress recibe únicamente una traza verificada.
2. **Waymark Gate:** modelo discriminativo independiente que evalúa conjuntamente procedencia, suficiencia, ámbito y correspondencia semántica entre petición y operaciones. Su función descrita es veto estructural, no reescribir libremente las operaciones.
3. **`klab-ir` (Rust):** parser y verificador estático de la IR. Comprueba sintaxis, tipos, símbolos y procedencia literal; rechaza entradas inválidas en lugar de repararlas mediante heurísticas o regex.
4. **Runtime determinista:** ejecuta cadenas de operaciones tipadas contra un backend. En los experimentos Rungs 0–4 el backend es SQLite en memoria (`SqliteMicroWorld`).
5. **`VerifiedTrace` y frontera de egress:** la ejecución produce una traza verificable; antes de redactar, se descartan el prompt original y la KV cache. Egress recibe la traza, no la conversación ni una superficie de llamadas a herramientas.
6. **Abstenciones explícitas:** `HALT_CLARIFY`, `HALT_RESIDUAL` y `OUT_OF_SCOPE` representan falta de variables, restricciones no representadas y acciones/dominios fuera de alcance.

El diseño separa la IR abstracta del backend: SQLite es el banco de pruebas actual, no una dependencia conceptual obligatoria. DuckDB, kernels numéricos, Git, búsqueda de código y APIs aparecen en el documento como extensiones exploratorias, **no como backends ya validados**.

## 3. Evidencia publicada y límites

La arquitectura consultada declara Rung 4 completado con tres semillas (41, 42 y 43) y una apertura one-shot del split final. Para el modo Waymark veto K=4 informa:

| Evaluación | Composite | Ejecución contrafactual | Otros resultados destacados |
|---|---:|---:|---|
| v2 heldout | 0.930 ± 0.010 | 0.767 ± 0.034 | abstain F1 0.991 ± 0.009 |
| v2 final, one-shot | 0.919 ± 0.015 | 0.753 ± 0.024 | abstain F1 0.991 ± 0.009; egress 0.993 ± 0.012 |

La campaña declara 0/576 prompt leaks y 0/576 lexicon violations en las evaluaciones finales indicadas. Son resultados **reportados por el proyecto upstream**, no mediciones independientes de LEONES.

Límites relevantes:
- La evaluación se realiza sobre un banco hermético y contrafactual SQLite; no demuestra por sí sola seguridad de integraciones externas ni ejecución de acciones reales.
- La generalización a esquemas y expresiones no vistos conserva margen de error; el propio informe identifica debilidades en esquemas nuevos, single-hop y expresiones OOS.
- Las garantías del diseño deben contrastarse con el código, pruebas adversariales y adaptadores concretos. La eliminación de prompt/KV no prueba por sí sola ausencia de todos los canales laterales.
- Los backends GitHub/CLI, Terraform, DuckDB, WASM y otros se presentan como direcciones futuras, no como capacidades medidas de DarkMatter Zero.
- Los resultados de la campaña se obtuvieron en 4× Intel Arc Pro B70 con XPU, PyTorch 2.15.0+xpu, BF16 y FlexAttention. No deben atribuirse al MSI ni a CUDA.

## 4. Memoria y mecanismos internos

La transducer descrita combina atención densa/GQA, SubspaceBus, CPLMPointerHead y dos niveles de memoria dispersa:
- **Engram:** memoria de n-gramas de bytes con tablas hash.
- **UltraMem v2 PKM:** memoria de fast weights compartida.

La campaña informa una ablación importante: Engram explica prácticamente toda la ganancia de memoria dispersa observada en sus pruebas; PKM permanece casi silenciosa bajo la configuración evaluada. Esto es un hallazgo acotado a esos modelos, tareas y configuraciones, no una ley general ni una prueba de que PKM sea inútil.

También documenta correcciones en el canal de copia contextual y en la ruta de decodificación con KV cache. Es relevante para estudiar mecanismos de copia y alineación de tokens, pero no equivale a una nueva política de gestión de KV cache.

## 5. Encaje en LEONES

| Proyecto | Relación potencial | Evaluación |
|---|---|---|
| **Strata** | Comparar Engram con memoria auxiliar y KVarN; estudiar la separación IR/verificador/runtime y el canal de copia junto a las rutas KV existentes. | Complementario. No sustituir KVarN ni políticas KV sin benchmarks y pruebas de calidad. |
| **TensorFold** | Explorar una capa de compilación/validación de acciones y mecanismos Engram/copia contextual en inferencia local. | Interés alto; requiere adaptación al runtime y al port Android. |
| **llm.asm** | Estudiar Flat-SSA, tipos algebraicos, verificación estática, procedencia y macros deterministas. | Interés alto como referencia arquitectónica; no asumir que la IR de DarkMatter es directamente reutilizable. |
| **FWEM** | Contrastar procedencia, memoria y ejecución tipada con el diseño de payloads y operaciones. | Complementario; definir correspondencias tras revisar contratos. |
| **SGF-RS** | Comparar recuperación semántica acotada con memoria por n-gramas y trazas deterministas. | Complementario, con objetivos diferentes: recuperación semántica frente a compilación de operaciones. |

No se recomienda integrar código ni copiar componentes antes de revisar licencias, dependencias, interfaces, procedencia y compatibilidad. El motor Model Lab declara licencia MIT; las licencias y derechos de cada dataset y artefacto deben verificarse individualmente.

## 6. Viabilidad en MSI Thin 15 B12UC

Perfil de referencia conocido de LEONES: Intel i7-12650H (10C/16T), 14.8 GiB RAM, NVIDIA RTX 3050 Laptop 4 GiB (SM86), driver CUDA 13.x / toolkit nvcc 13.4, Ubuntu 26.04.1 y aproximadamente 47 GB libres en la última caracterización disponible. La disponibilidad de disco y memoria debe volver a comprobarse antes de ejecutar.

| Componente / actividad | Evaluación inicial | Condición |
|---|---|---|
| Auditoría de código y configuración | Viable | GitHub primero |
| Compilar/testear `klab-ir` | Muy probable | Rust toolchain y dependencias |
| Runtime SQLite y pruebas CPU | Muy probable | Python 3.14 según Model Lab; confirmar entorno |
| Inferencia CPU de modelos publicados | Plausible | Obtener checkpoints/tokenizer y medir RAM/latencia |
| Inferencia CUDA SM86 | Plausible, no confirmada | Verificar runtime PyTorch CUDA y operadores |
| Entrenamiento reducido | Experimental | Micro-batch, secuencias cortas, checkpointing y límites de memoria |
| Reproducir entrenamiento original (301M tokens, 3 seeds, XPU/B70) | No recomendable como primer objetivo | Coste, VRAM/RAM, backend distinto y falta de equivalencia experimental |

Model Lab declara soporte general para CPU, CUDA, ROCm, XPU y Metal, y requiere Python 3.14 en su guía de instalación. Esa matriz de producto no demuestra que cada operador de DarkMatter, sus overlays o sus configuraciones de entrenamiento funcionen en CUDA SM86. El MSI debe tratarse como plataforma de validación adaptada, no como reproducción equivalente del entorno original.

## 7. Plan de validación propuesto

### Gate 0 — Auditoría reproducible (GitHub)

- Fijar commits de `kybern-workshop` y `model-lab`.
- Revisar `AGENTS.md`, licencias, dependencias y requisitos Python/Rust.
- Inspeccionar `crates/klab-ir`, pruebas Rust/Python, configuración de DarkMatter y comandos exactos de Rung.
- Verificar artefactos/checkpoints disponibles, tamaños, hashes y condiciones de acceso.
- Confirmar qué pruebas del runtime no requieren pesos ni GPU.

**Aceptación:** inventario de fuentes y dependencias con SHAs, licencias y comandos reproducibles; ninguna afirmación de ejecución local.

### Gate 1 — Runtime CPU

- Compilar y probar `klab-ir`.
- Ejecutar validación de configuración de la campaña.
- Reproducir un subconjunto pequeño de pruebas SQLite y de rechazo: sintaxis, procedencia, variable ausente, residual y fuera de ámbito.
- Conservar logs, versiones, exit codes y hashes.

**Aceptación:** tests seleccionados pasan en CPU y los casos negativos se rechazan de forma explícita.

### Gate 2 — Inferencia local

- Identificar checkpoint y tokenizer exactos.
- Comenzar en CPU; después evaluar CUDA.
- Medir VRAM/RAM pico, latencia, throughput, errores y comportamiento de abstención.
- Ejecutar casos heldout sin mezclar resultados con las métricas upstream.

**Aceptación:** inferencia funcional documentada en MSI, con resultados propios y límites declarados.

### Gate 3 — Experimento reducido

- Definir presupuesto de tokens, secuencia, batch y semillas compatible con el MSI.
- Comparar baseline denso, Engram y configuración con PKM mediante ablaciones.
- No ejecutar entrenamientos prolongados si MemAvailable cae por debajo de los umbrales de seguridad locales.

**Aceptación:** resultados reproducibles y comparables dentro del experimento reducido; no presentarlos como reproducción de Rung 4.

### Gate 4 — Propuestas de integración

Preparar propuestas separadas para Strata, TensorFold, llm.asm y FWEM. Toda integración exige benchmark de regresión, revisión de seguridad, compatibilidad y aceptación específica del proyecto.

## 8. Riesgos y controles

- **Confundir claims upstream con evidencia LEONES:** etiquetar todos los resultados externos como reported/upstream.
- **Aislamiento incompleto:** revisar el flujo real de datos, logs, errores, cachés y superficies de herramientas; no asumir que limpiar el prompt elimina todo riesgo.
- **Fallo fail-open:** verificar que cualquier parseo, procedencia o gate indeterminado termina en rechazo/abstención.
- **Integración con acciones externas:** exigir dry-run, permisos mínimos, trazabilidad y aprobación humana fuera del modelo.
- **Presión de recursos:** no iniciar entrenamiento hasta medir memoria disponible, espacio y coste de checkpoints.
- **Deriva upstream:** fijar SHA de ambos repositorios en cada campaña.

## 9. Estado y siguiente paso

**Estado actual: REVIEWED documental.** Se ha inspeccionado la arquitectura y el README del motor. No hay evidencia LEONES de instalación, compilación, ejecución, entrenamiento, inferencia ni benchmark físico.

Siguiente paso recomendado: abrir una campaña de auditoría GitHub-first para fijar revisiones, inventariar pruebas CPU y determinar el camino mínimo de ejecución de `klab-ir` y `SqliteMicroWorld`. Usar el MSI únicamente para las validaciones que no puedan resolverse en GitHub/CI.

## Fuentes

- [DarkMatter Zero — Architecture](https://github.com/supernovae/kybern-workshop/blob/main/campaigns/darkmatter-zero/ARCHITECTURE.md)
- [DarkMatter Zero — Campaign README](https://github.com/supernovae/kybern-workshop/tree/main/campaigns/darkmatter-zero)
- [Kybern Model Lab — README](https://github.com/supernovae/model-lab/blob/main/README.md)
- [Kybern Model Lab — Runtime guide](https://github.com/supernovae/model-lab/blob/main/docs/runtime.md)
