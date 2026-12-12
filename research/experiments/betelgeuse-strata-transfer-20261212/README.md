# Betelgeuse → STRATA: auditoría de transferencia de innovaciones

**Fecha:** 2026-12-12  
**Clasificación:** investigación de arquitectura; no es una autorización de merge ni una afirmación de mejora medida.  
**Repositorio objetivo auditado:** [robertosantosx2/Strata](https://github.com/robertosantosx2/Strata), `main` en `c234774038d1c9249cb33637d27b895d47b39786`.  
**Fuente:** [Betelgeuse-AI/Betelgeuse](https://github.com/Betelgeuse-AI/Betelgeuse), `main` en `957ba270805487823396c59ea4e09339bb4680b5`.  
**Plataforma de referencia:** MSI Thin 15 B12UC, i7-12650H, 16 GiB RAM, RTX 3050 Laptop 4 GiB SM86, AVX2 + AVX-VNNI.

## 1. Decisión ejecutiva

Betelgeuse merece una línea de investigación para STRATA, pero la transferencia correcta **no es portar su motor ni duplicar sus subsistemas**. La auditoría remota confirma que STRATA ya contiene piezas importantes:

- predicción de routing determinista L+1/L+2;
- planificación de waves de expertos;
- caché y tabla de residencia de expertos;
- scheduler NVMe con prioridad de demanda/prefetch, lectura por chunks, preemption, descarte de predicciones obsoletas y late binding;
- prefetch de KV entre capas durante prefill;
- aproximación KVA para acelerar determinados prompts largos.

La oportunidad es medir los huecos entre estas piezas y añadir únicamente algoritmos que demuestren valor: predictor aprendido de rutas no residentes, priorización con deadlines/bytes, coordinación de colas, y políticas de KV/memoria compatibles con los propietarios existentes.

**Primera prioridad:** una evaluación *shadow* del Routing Oracle, reutilizando la telemetría y los contratos actuales de STRATA.  
**Segunda prioridad:** conectar predicciones verificables con el scheduler/residency existente, no crear un segundo scheduler ni una segunda caché.  
**Tercera prioridad:** evaluar KV y speculative decoding después de resolver solapamientos con las líneas actuales.

## 2. Alcance y no-objetivos

### Incluido

1. Auditoría comparativa de código, arquitectura, ramas, commits, pruebas y resultados de Betelgeuse y STRATA.
2. Routing Oracle aprendido y su adaptación por modelo/checkpoint.
3. Expert prefetch: utilidad, lead time, bytes, deadlines, late binding y cancelación.
4. KV tiering / compresión / DMA, con propiedad única de los bloques y validación de recuperación.
5. Ciclo de vida de buffers entre prefill y decode.
6. Speculative decoding / DFlash2, coordinado con el trabajo MTP ya existente.
7. Gates, pruebas, métricas y evidencia reproducible.

### Fuera de alcance

- Sustituir STRATA por Betelgeuse o portar el fork completo.
- Copiar pesos/modelos o predictor específico de Inkling como si fuera universal.
- Cambiar router, top-k, pesos, logits, sampling o semántica del modelo objetivo.
- Introducir otro propietario de expert cache, KV cache o scheduler.
- Activar optimizaciones experimentales por defecto.
- Cambiar WYN o mezclar sus resultados con STRATA.
- Ejecutar builds/benchmarks MSI antes de superar gates remotas y confirmar que la prueba física es necesaria.

## 3. Evidencia primaria y hallazgos

### 3.1 Betelgeuse

- Repo: https://github.com/Betelgeuse-AI/Betelgeuse
- Auditoría fijada a main `957ba270805487823396c59ea4e09339bb4680b5`.
- `docs/research-handover.md` declara que v0.8.0 conserva el decode ordinario y el CPU Routing Oracle; DSpark nativo, verificación batched, low-bit DraftKV, predictive conveyor, verificación heterogénea, MLA y CISA permanecen fuera de los binarios de release.
- `docs/oracle.md` describe un predictor CPU AVX-VNNI de Inkling-2-Mini, opt-in, que anticipa expertos no residentes y no modifica las decisiones del router. El par publicado ocupa 8,94 MiB. Sus pesos y taps son específicos de Inkling y no se deben reutilizar en Qwen4 sin entrenamiento y validación.
- El handover registra un conjunto de entrenamiento de 250.823 tokens de decode y un test sellado de 8.176 tokens; el propio proyecto advierte que mejorar precisión offline no garantiza mejorar throughput, limitado por bytes PCIe expuestos y lead time.
- El handover documenta que la especulación de ancho cero suele ganar en algunas cargas; DFlash2/DSpark no debe asumirse como aceleración universal.
- MLA latent attention y CISA siguen bloqueados por calidad/corrección de retrieval, no son candidatos de integración inicial.

Fuentes:
- https://github.com/Betelgeuse-AI/Betelgeuse/blob/main/docs/research-handover.md
- https://github.com/Betelgeuse-AI/Betelgeuse/blob/main/docs/oracle.md
- https://github.com/Betelgeuse-AI/Betelgeuse/tree/main/tools/inkling2/benchmarks/learned-routing-oracle
- https://github.com/Betelgeuse-AI/Betelgeuse/tree/main/tools/inkling2/benchmarks/dspark-predictive-conveyor

### 3.2 STRATA: componentes ya existentes

Auditoría de `robertosantosx2/Strata@c234774038d1c9249cb33637d27b895d47b39786`:

| Componente | Ruta | Función existente | Implicación |
|---|---|---|---|
| Router lookahead | `engine/include/strata/core/router_lookahead_v2.hpp` | Predice top-k de L+1/L+2 con router weights y residual compartido; FP32 determinista | Base de comparación; no equivale al predictor aprendido de rutas remotas de Betelgeuse |
| Wave planner | `engine/include/strata/core/moe_wave_plan.hpp` | Ordena expertos por recencia prompt-end, conserva residentes y planifica waves | No duplicar el planificador; evaluar señal predictiva adicional |
| Expert cache | `engine/include/strata/core/expert_cache.hpp` | Slots GPU y tabla de residencia | Mantener propietario único de residencia |
| SSD scheduler | `engine/include/strata/core/ssd_stream_scheduler.hpp` | Cola demand/prefetch, chunks 512 KiB, late binding, stale-drop, promoción a demand, readiness por proyección | La base del conveyor ya existe; investigar scoring/deadlines y acoplamiento con Oracle |
| KV prefetch | `docs/KV_PREFETCH.md` | Overlap de uploads KV entre capas durante prefill usando staging pool existente | No confundir con KV offload/tiering de decode |
| KVA | `docs/KVA.md` | Aproximación de estado recurrente para prompts largos, con límites de modelo y calidad | No es una KV cache jerárquica; BasinKV es un experimento QSA específico de Qwen4, no una política KV genérica |

Otros puntos localizados: `engine/include/strata/core/kv_host_dma.hpp`, `engine/include/strata/core/residency_trim.hpp`, `engine/include/strata/core/resident_ram_copy.hpp`, `engine/include/strata/core/mtp.hpp`, `engine/include/strata/program/draft_kv_plan.hpp`, `engine/include/strata/kernels/route_prior.hpp`.

Documentos:
- https://github.com/robertosantosx2/Strata/blob/main/engine/include/strata/core/router_lookahead_v2.hpp
- https://github.com/robertosantosx2/Strata/blob/main/engine/include/strata/core/moe_wave_plan.hpp
- https://github.com/robertosantosx2/Strata/blob/main/engine/include/strata/core/ssd_stream_scheduler.hpp
- https://github.com/robertosantosx2/Strata/blob/main/docs/KV_PREFETCH.md
- https://github.com/robertosantosx2/Strata/blob/main/docs/KVA.md

### 3.3 Implicaciones para la transferencia

1. **Routing Oracle:** la novedad no es “predecir L+1/L+2” en general; STRATA ya lo hace con router weights. La pregunta de investigación es si un predictor pequeño entrenado con trazas puede anticipar expertos no residentes con mayor lead time y menor coste que el lookahead actual, especialmente a través de saltos/taps de capas.
2. **Expert Conveyor:** STRATA ya tiene el mecanismo de transporte y control básico. El trabajo es evaluar un contrato de predicción → ticket de prefetch, con coste en bytes, deadline, confianza, generación y cancelación. La ruta exacta del router siempre confirma o descarta.
3. **BasinKV:** la evidencia localizada es QSA-específica y experimental, no una solución genérica de KV tiering. `q3.25-gsq-basin-prefill.md` estudia recuperación de prefill Qwen4 con capacidad 512K; `q3.4-nvme-backing.md` estudia overflow NVMe de historia QSA y registra decode muy penalizado (4K: 24,79→4,51 tok/s; 16K: 20,03→1,94 tok/s), aunque conserva tokens exactos. No portar ni priorizar como aceleración. Mantenerlo en P2/capacidad hasta auditar el propietario QSA/selector y demostrar un caso de uso sin regresión inaceptable. Primero inventariar KV owner, DMA, staging, growth y persistence en STRATA. Separar KV prefill prefetch, KV decode offload, KV quantization y persistencia; son problemas diferentes.
4. **Memory lifecycle:** localizar allocations por fase y eventos CUDA antes de diseñar reclamación. No liberar memoria hasta demostrar que ningún stream/kernel conserva referencias.
5. **DFlash2/DSpark:** investigar como línea separada del predictor de residencia. El draft/verify debe coordinarse con MTP y DraftKV existentes; preservar reject/rollback causal.
6. **MLA/CISA:** aparcar hasta disponer de una suite de recuperación/calidad reproducible.

## 4. Prioridad de investigación

| Prioridad | Línea | Hipótesis verificable | Decisión inicial |
|---|---|---|---|
| P0 | Oracle learned vs router lookahead | Puede anticipar más bytes de expertos que serán realmente necesarios, con suficiente lead time y coste bajo | Shadow-only |
| P0 | Oracle → SSD scheduler | Los tickets predictivos pueden reducir demanda tardía sin degradar demanda ni inundar NVMe/PCIe | Replay/simulator primero |
| P1 | Residency/conveyor policy | Scoring por deadline/bytes supera recencia/frecuencia en cargas held-out | Comparativa offline |
| P1 | KV lifecycle/tiering (STRATA nativo) | Política coordinada reduce picos o esperas de KV sin alterar recuperación | Auditoría de ownership antes de código; no importar BasinKV como solución genérica |
| P1 | Prefill/decode buffer lifecycle | Workspace temporal recuperable reduce pico de memoria o fragmentación | Instrumentación primero |
| P2 | BasinKV/QSA NVMe | Puede ampliar capacidad de estado QSA, pero el overflow NVMe medido penaliza decode fuertemente | Investigación secundaria; exigir perfil de carga y umbral de regresión |
| P2 | DFlash2 / batched verification | Aumenta tokens confirmados por segundo frente a decode y MTP baseline | Rama aislada |
| P3 | MLA / CISA | Retrieval comprimido/esparso mantiene exactitud útil | No iniciar implementación |

## 5. Plan de ejecución por gates

### Gate 0 — Baseline de repositorios y procedencia (remota)

- [x] Verificar Betelgeuse repo, licencia MIT, main SHA y handover.
- [x] Verificar STRATA repo y main SHA.
- [x] Inspeccionar código de router lookahead, wave planner, expert cache y SSD scheduler.
- [x] Inspeccionar documentación de KV prefetch y KVA.
- [x] Resolver la identidad del checkout: el objetivo de desarrollo/integración es `robertosantosx2/Strata`; la rama Qwen4 es `docs/qwen4-omp-mtp-msi-experiment-2026-12-08` en `a763751573446fdccbdb33922fc8bed6ca00f166`, asociada al upstream PR #8891. El informe de benchmark LEONES cita además `alesha-pro/Strata@6328e2f1e9a0a959a34080ea510818c6107efbd3`, otro fork del mismo upstream `Niko1221/Strata`; se conserva como procedencia del benchmark, no como base de integración.
- [x] Inventariar ramas y PR relevantes. En `robertosantosx2/Strata`, `main` está en `c234774038d1c9249cb33637d27b895d47b39786`; existe PR local #4 (instrumentación baseline KV), y ramas de trabajo para GGUF ColdStore, KV tiering, MFlashKV, Qwen4 MTP y managed trunk.
- [x] Mapear PR upstream que se solapan: #9415 (GGUF source adapter, research/doc), #7552 (bounded GGUF cold experts), #7448 (adapter offsets), #7449 (managed trunk), #9035 (live KV tiering), #8512 (persistencia/restauración de prefijos KV) y #8891 (Qwen4 MTP). Todos siguen abiertos en la consulta del 2026-12-12; no se deben tratar como integrados ni aceptados.

**Aceptación:** tabla de procedencia con repositorio, branch, SHA, relación fork/upstream, estado de PR y ruta de integración.

### Gate 1 — Oracle shadow feasibility (remota, sin GPU requerida para replay)

- Definir formato de trace estable: modelo/checkpoint, capa/tap, token/row, expertos exactos, bytes, residencia, timestamps y generación.
- Reutilizar trazas ya existentes si su esquema y procedencia son suficientes; no crear un colector duplicado.
- Construir baselines: router lookahead actual, frecuencia/recencia, predictor aprendido.
- Separar train/validation/test por prompts y sesiones; mantener test sellado.
- Medir Top-k recall, byte-weighted precision, bytes expuestos, lead time, falsos positivos y coste CPU.
- Ejecutar modo shadow: ninguna predicción puede modificar routing ni lanzar I/O.

**Aceptación:** evaluación held-out repetible y evidencia de que el predictor aporta señal adicional al lookahead actual. Si no mejora bytes útiles dentro del deadline, detener la línea.

### Gate 2 — Replay y simulación del conveyor

- Reproducir trazas exactas sobre la capacidad de caché del MSI y sobre configuraciones mayores.
- Simular demanda, prefetch, preemption, stale-drop, late-binding y slot pressure.
- Comparar scheduler actual con scheduler informado por Oracle.
- Medir late-demand bytes, useful-prefetch bytes, wasted bytes, hit rate, stalls y starvation.

**Aceptación:** reducción consistente de bytes de demanda tardía o de stalls simulados sin degradar demanda, sin duplicar I/O y sin elevar excesivamente bytes desperdiciados.

### Gate 3 — Integración opt-in en STRATA

- Sólo después de Gate 2.
- Introducir adaptador Oracle→ticket usando el scheduler y residency owner existentes.
- Mantener router exacto como autoridad y fallback completo cuando predictor/modelo/trace no esté disponible.
- Añadir tests de stale generation, duplicate ticket, demand promotion, cancellation, eviction, concurrent streams y cache pressure.
- Mantener desactivado por defecto.

**Aceptación:** tests de corrección, parity del output y CI sobre SHA exacto. No equivale todavía a benchmark físico.

### Gate 4 — KV y memoria por fase

- Auditar todos los propietarios de KV, staging pools, DMA, growth, persistence y stream events.
- Clasificar cada ruta: prefill overlap, decode offload, quantization, persistence.
- Evaluar políticas de promoción/expulsión sobre traces.
- No añadir BasinKV ni NVFP4 hasta definir tolerancias y prueba de recuperación/needle.

**Aceptación:** una única autoridad de ownership, recuperación verificable y comparación con baseline exacto.

### Gate 5 — Speculation

- Auditar MTP, DFlash2, DraftKV, verify batching y rollback.
- Medir acceptance por posición, tokens confirmados/ms, tiempo de verificación, coste de draft y memoria.
- Comparar width=0, MTP actual y DFlash2 por workload.
- Mantenerlo en rama independiente.

**Aceptación:** mejora end-to-end en cargas held-out y equivalencia de salida confirmada; no aceptar métricas de tokens propuestos como tokens confirmados.

### Gate 6 — MSI físico

Sólo tras superar gates remotas y verificar que el código está en el checkout correcto.

- Benchmark primario: Qwen4-35B-A3B GSQ-RCO IQ3_XXS, misma cuantización y configuración.
- Baseline STRATA actual frente a cada variante por separado y combinación final.
- Medir prefill/decode, GPU idle, PCIe/H2D bytes, NVMe bytes, cache hit, stalls, RAM/VRAM, temperatura y calidad.
- ABBA, repeticiones y hashes de modelo/pack/binario/configuración.
- Evitar interferir con otros experimentos MSI activos.

**Aceptación:** evidencia física reproducible, mejora causal aislada, sin regresión de calidad ni estabilidad.

## 6. Métricas y criterios de descarte

- **Oracle:** byte-weighted precision a deadlines fijos, miss recall, Top-k recall, lead time, predictor CPU time, bytes predichos/útiles/desperdiciados.
- **Conveyor:** late-demand bytes, useful prefetch, wasted prefetch, preemptions, stale drops, queue delay, slot churn y GPU wait.
- **KV:** bytes VRAM/RAM/NVMe, DMA wait, KV growth, recuperación exacta o calidad frente al baseline, contexto y latencia.
- **Speculation:** acceptance por posición, tokens confirmados/s, target verification time, draft overhead, rollback correctness y memoria.
- **Memoria por fase:** pico y fragmentación, alloc/free por stream, eventos pendientes y fallos de lifetime.

Descartar una innovación si: no supera el baseline held-out; no dispone de lead time suficiente; el coste del predictor supera el tiempo ocultado; aumenta tráfico desperdiciado o presión de slots; necesita duplicar un propietario; o compromete exactitud, calidad o causalidad.

## 7. Riesgos y restricciones

- **Transferibilidad del Oracle:** los pesos/taps de Inkling son específicos del modelo. Entrenar y evaluar para Qwen4; no reutilizar el binario publicado como predictor universal.
- **MSI 4 GiB VRAM:** la predicción y planificación pueden ejecutarse en CPU, pero el presupuesto de prefetch debe ser pequeño y adaptativo. No extrapolar resultados de RTX 3060 12 GiB.
- **CPU AVX-VNNI:** es una oportunidad para inferencia del predictor, no garantía de que el predictor sea más rápido que el router/lookahead actual.
- **NVMe/PCIe:** prefetch sólo ayuda si llega antes de la demanda y no bloquea lecturas críticas.
- **KV:** compresión y offload tienen costes de cuantización, transferencia y recuperación; no afirmar contexto mayor como beneficio hasta medirlo.
- **Speculation:** el ancho cero puede ganar; mantener fallback exacto.
- **Identidad de repositorio:** el expediente LEONES existente registra una campaña en `alesha-pro/Strata`, mientras este audit remoto fija `robertosantosx2/Strata`. Resolverlo antes de portar código.

## 8. Estado inicial y siguiente acción

**Estado:** GATE 0 COMPLETADA; GATE 1 RFC PREPARADO (diseño remoto, aún sin instrumentación ni dataset).  
**Objetivo de integración:** `robertosantosx2/Strata`; upstream de referencia `Niko1221/Strata`. El fork alternativo `alesha-pro/Strata` queda identificado como procedencia de la campaña MSI documentada, sin asumir equivalencia de código.  
**Evidencia:** commits, ramas, PRs y rutas de código indicados en este expediente.  
**No ejecutado:** cambios de código de runtime, builds, CI, benchmarks o prueba física MSI.

Siguiente gate: Gate A de STRATA — inspeccionar el writer real de `--dump-routing`, confirmar geometría Qwen4 en el checkout objetivo y localizar un tap hidden-state sin alterar cómputo. El RFC ya está archivado en la rama `research/betelgeuse-routing-oracle-20261212` de STRATA, commit `3073702fced6d6adb6d0fe05fc49ad15e7d2aeea`. La fase sigue siendo shadow-only: sin tickets ni I/O predictivo.

## 9. Referencias

- Betelgeuse: https://github.com/Betelgeuse-AI/Betelgeuse
- Betelgeuse handover: https://github.com/Betelgeuse-AI/Betelgeuse/blob/main/docs/research-handover.md
- Betelgeuse Oracle: https://github.com/Betelgeuse-AI/Betelgeuse/blob/main/docs/oracle.md
- Betelgeuse learned oracle study: https://github.com/Betelgeuse-AI/Betelgeuse/tree/main/tools/inkling2/benchmarks/learned-routing-oracle
- STRATA: https://github.com/robertosantosx2/Strata
- STRATA router lookahead: https://github.com/robertosantosx2/Strata/blob/main/engine/include/strata/core/router_lookahead_v2.hpp
- STRATA wave planner: https://github.com/robertosantosx2/Strata/blob/main/engine/include/strata/core/moe_wave_plan.hpp
- STRATA SSD scheduler: https://github.com/robertosantosx2/Strata/blob/main/engine/include/strata/core/ssd_stream_scheduler.hpp
- STRATA KV prefetch: https://github.com/robertosantosx2/Strata/blob/main/docs/KV_PREFETCH.md
- STRATA KVA: https://github.com/robertosantosx2/Strata/blob/main/docs/KVA.md
- LEONES Strata subproject: https://github.com/robertosantosx2/LEONES/tree/main/docs/subprojects/Strata

## 10. Gate 0 — resultado de reconciliación (2026-12-12)

### Repositorios y commits

- **Target de desarrollo:** [robertosantosx2/Strata](https://github.com/robertosantosx2/Strata), fork de `Niko1221/Strata`; main auditado en `c234774038d1c9249cb33637d27b895d47b39786`.
- **Rama de investigación Qwen4:** `docs/qwen4-omp-mtp-msi-experiment-2026-12-08` en `a763751573446fdccbdb33922fc8bed6ca00f166`; corresponde a [upstream PR #8891](https://github.com/Niko1221/Strata/pull/8891).
- **Benchmark MSI alternativo:** [alesha-pro/Strata@6328e2f](https://github.com/alesha-pro/Strata/commit/6328e2f1e9a0a959a34080ea510818c6107efbd3), también fork del upstream Niko1221. No se toma como base de integración ni se mezclan sus resultados con el código de la rama objetivo sin comparación explícita.
- **Betelgeuse:** main auditado en `957ba270805487823396c59ea4e09339bb4680b5`.

### Solapamientos upstream comprobados

| PR | Estado observado | Impacto para esta investigación |
|---|---|---|
| [#9415](https://github.com/Niko1221/Strata/pull/9415) | Open; research/doc | Contrato de source adapter GGUF; reutilizarlo para no duplicar lectores |
| [#7552](https://github.com/Niko1221/Strata/pull/7552) | Open; engine | Expert ColdStore GGUF acotado; compartir límites de memoria y reader |
| [#7448](https://github.com/Niko1221/Strata/pull/7448) | Open; engine | Mantiene offsets nativos separados de adapters |
| [#7449](https://github.com/Niko1221/Strata/pull/7449) | Open; engine | Placement de trunk gestionado; no mezclar con Oracle |
| [#9035](https://github.com/Niko1221/Strata/pull/9035) | Open; research/doc | Live KV tiering; coordinar políticas de residencia |
| [#8512](https://github.com/Niko1221/Strata/pull/8512) | Open; engine | Snapshots/persistencia y restore NVMe; distinto de live KV tiering |
| [#8891](https://github.com/Niko1221/Strata/pull/8891) | Open; docs/experiment | MTP Qwen4; coordinar speculative decoding por separado |

La consulta de `robertosantosx2/Strata` devuelve además PR local #4 abierto: instrumentación de baseline de lecturas KV. STRATA sí dispone de captura de rutas mediante `terminal/tools/collect_profile_traces.py --mode routing`, que invoca `--dump-routing`, y de parser en `terminal/tools/make_profile.py`. El formato actual registra capa, k, IDs de expertos y pesos; la utilidad de colección captura rutas del texto generado (decode), no los vectores hidden-state, la residencia al predecir, bytes, timestamps ni deadlines que requiere un Oracle aprendido. Es reutilizable como ground truth, pero no basta para entrenarlo.

### Conclusión de Gate 0

La mayor parte de la infraestructura de transporte/residencia ya existe en STRATA. El hueco principal es una evaluación de señal predictiva aprendida que complemente —y demuestre superar en utilidad/lead time— al lookahead basado en router weights. La integración debe consumir el scheduler/residency existente y respetar los contratos de los PR de ColdStore.

## 11. Gate 1 — RFC y descubrimiento de trazas (2026-12-12)

- STRATA ya dispone de `terminal/tools/collect_profile_traces.py`; en modo routing invoca `--dump-routing` y documenta que captura rutas de tokens generados, no el routing del prompt.
- `terminal/tools/make_profile.py` lee registros binarios con `layer`, `k`, `k` IDs int32 y `k` pesos float32. Sus constantes actuales fijan `N_LAYER=48`; `N_EXPERT` por defecto es 512. La herramienta admite override de expertos, pero no parametriza el número de capas. Hay que evitar usarla sin adaptación para modelos con otra geometría.
- El formato actual sirve como ground truth de rutas, pero no contiene vectores de hidden state, estado de residencia, bytes por experto ni timestamps/deadlines. No es un dataset suficiente para entrenar el Oracle.
- Se creó en el repositorio objetivo STRATA la rama `research/betelgeuse-routing-oracle-20261212`, basada en main `c234774038d1c9249cb33637d27b895d47b39786`, con RFC en `research/betelgeuse-routing-oracle-20261212/README.md`, commit `3073702fced6d6adb6d0fe05fc49ad15e7d2aeea`.
- El RFC define un trace v1 separado y opt-in, conserva intacto el formato `--dump-routing`, establece splits por prompt/sesión y compara static profile, lookahead L+1/L+2 y predictor aprendido por byte-weighted precision, lead time y coste.

**Estado Gate 1:** diseño preparado; no se ha escrito código de captura, no se ha entrenado predictor y no hay mediciones nuevas.

## 12. BasinKV — precisión de alcance y evidencia (2026-12-12)

Se revisaron directamente los informes experimentales de Betelgeuse, no sólo el handover:

- `research/qwen4/q3.25-gsq-basin-prefill.md`: experimento Qwen4 GSQ BasinKV de recuperación de prefill con capacidad 512K. A 8K/16K el resultado depende de entrar en phase streaming y del tamaño de ubatch; no representa una mejora general de decode ni una API genérica de KV tiering.
- `research/qwen4/q3.4-nvme-backing.md`: overflow NVMe del historial QSA. Los tokens/probabilidades de la prueba fueron exactos, pero decode bajó de 24,79 a 4,51 tok/s a 4K y de 20,03 a 1,94 tok/s a 16K. La evidencia demuestra capacidad con un coste alto, no una aceleración.

Decisión revisada: BasinKV deja de ser candidata P1 de transferencia directa. Se mantiene como P2 de investigación de capacidad QSA, condicionada a identificar el equivalente real en STRATA, caracterizar el coste de lectura y definir un workload donde el aumento de capacidad justifique la latencia. No combinar sus cifras con KV prefetch de STRATA ni con PR #9035/#8512.

Fuentes:
- https://github.com/Betelgeuse-AI/Betelgeuse/blob/main/research/qwen4/q3.25-gsq-basin-prefill.md
- https://github.com/Betelgeuse-AI/Betelgeuse/blob/main/research/qwen4/q3.4-nvme-backing.md
