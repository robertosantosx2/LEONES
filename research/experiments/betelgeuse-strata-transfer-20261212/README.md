# Betelgeuse → STRATA: auditoría de transferencia de innovaciones

**Fecha:** 2026-12-12  
**Clasificación:** investigación de arquitectura; no es una autorización de merge ni una afirmación de mejora medida.  
**Repositorio y base Qwen4 objetivo:** [robertosantosx2/Strata](https://github.com/robertosantosx2/Strata), rama `docs/qwen4-omp-mtp-msi-experiment-2026-12-08` en `a763751573446fdccbdb33922fc8bed6ca00f166`. El `main` en `c234774038d1c9249cb33637d27b895d47b39786` es una línea anterior Flash-Next y no se usa como baseline del motor Qwen4.  
**Fuente:** [Betelgeuse-AI/Betelgeuse](https://github.com/Betelgeuse-AI/Betelgeuse), `main` en `957ba270805487823396c59ea4e09339bb4680b5`.  
**Plataforma de referencia:** MSI Thin 15 B12UC, i7-12650H, 16 GiB RAM, RTX 3050 Laptop 4 GiB SM86, AVX2 + AVX-VNNI.

## 1. Decisión ejecutiva

Betelgeuse merece una línea de investigación para STRATA, pero la transferencia correcta **no es portar su motor ni duplicar sus subsistemas**. La rama Qwen4 objetivo contiene ya router exacto top-16, ExpertHeat para frecuencia/evicción, PcieModel para el reparto CPU/GPU de misses y ExpertSlices con staging pinned y copias asíncronas por capa. La carencia identificada es distinta: no se ha encontrado predicción aprendida de expertos futuros ni prefetch anticipado de sus páginas antes de conocer el route exacto.

La línea prioritaria es evaluar un Routing Oracle específico de Qwen4 frente al lookahead determinista genérico y ExpertHeat. STRATA ya tiene en `ExpertSource` un `RouterLookahead`, `warm_scored`, page warming, deadlines, presupuestos y métricas; no debemos recrear esa infraestructura. El hueco es adaptar/reutilizar esos contratos en `hy4flash_gguf`, que hoy usa `ExpertSlices` como propietario distinto. Primera integración: sólo host-page warming, sin reservar VRAM.

El `main` antiguo (`c234774...`) sí contiene router lookahead L+1/L+2, wave planner, expert cache y SSD scheduler, pero pertenece a la ruta Flash-Next; no se deben trasladar sus resultados al motor Qwen4 sin una prueba de integración explícita.

**Primera prioridad:** Oracle aprendido Qwen4 en modo shadow, comparado con ExpertHeat/profile y la ruta exacta.  
**Segunda prioridad:** prefetch de host pages con presupuesto acotado y late binding; no crear un segundo scheduler ni una segunda caché.  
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

### 3.2 STRATA main@c234: componentes de Flash-Next (no Qwen4)

Esta fue la primera auditoría remota, sobre `robertosantosx2/Strata@c234774038d1c9249cb33637d27b895d47b39786`. Es una línea Flash-Next y sirve como referencia de arquitectura, pero **no es el motor Qwen4 objetivo**. Para el mapa Qwen4 real, consultar las secciones 13 y 14:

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

1. **Routing Oracle Qwen4:** la ruta Qwen4 no usa el `router_lookahead_v2`/`FNX_PREFETCH_PROBE` de Flash-Next. Su baseline real es router sigmoid top-16 exacto, ExpertHeat online y PcieModel para decidir CPU/GPU de los misses. El predictor aprendido debe demostrar utilidad adicional frente a frecuencia/perfil y route exacto.
2. **Expert prefetch Qwen4:** `ExpertSlices` ya tiene staging pinned y transferencia asíncrona, pero el camino auditado recibe los IDs exactos del bloque actual antes de llamar a `plan_slots()`/`stage_async()`. La primera transferencia debe calentar páginas de expertos futuros en la page cache del host; sólo después estudiar staging pinned separado y late binding.
3. **BasinKV:** la evidencia localizada es QSA-específica y experimental, no una solución genérica de KV tiering. `q3.25-gsq-basin-prefill.md` estudia recuperación de prefill Qwen4 con capacidad 512K; `q3.4-nvme-backing.md` estudia overflow NVMe de historia QSA y registra decode muy penalizado (4K: 24,79→4,51 tok/s; 16K: 20,03→1,94 tok/s), aunque conserva tokens exactos. No portar ni priorizar como aceleración. Mantenerlo en P2/capacidad hasta auditar el propietario QSA/selector y demostrar un caso de uso sin regresión inaceptable. Primero inventariar KV owner, DMA, staging, growth y persistence en STRATA. Separar KV prefill prefetch, KV decode offload, KV quantization y persistencia; son problemas diferentes.
4. **Memory lifecycle:** localizar allocations por fase y eventos CUDA antes de diseñar reclamación. No liberar memoria hasta demostrar que ningún stream/kernel conserva referencias.
5. **DFlash2/DSpark:** DFlash2 ya está integrado y medido en la rama Qwen4. No portar otra implementación. Comparar únicamente sus resultados con la línea MTP #8891, manteniendo speculative decoding separado del predictor de residencia.
6. **MLA/CISA:** aparcar hasta disponer de una suite de recuperación/calidad reproducible.

## 4. Prioridad de investigación

| Prioridad | Línea | Hipótesis verificable | Decisión inicial |
|---|---|---|---|
| P0 | Qwen4 learned Routing Oracle | Predice top-16 futuro con más bytes útiles no residentes que ExpertHeat y un lookahead determinista Qwen4-correcto | Shadow-only, dataset específico Qwen4 |
| P0 | Adaptar `warm_scored` al `ExpertSlices` | Reutilizar confianza, ahead/deadline, budget, dedupe y métricas existentes sin duplicar scheduler | Primero adapter/contrato; host-page warming únicamente |
| P1 | Pinned staging prefetch | Si host-page warming reduce lectura fría, adelantar también la lectura a staging acotado | Pool separado; late binding; no usar slots de demanda |
| P1 | Predictive cache admission | Future-use score mejora ExpertHeat sin expulsar lectores ni expertos activos | Offline simulation; separado de heat exacta |
| P2 | KV lifecycle/tiering Qwen4 | Reducir presión KV sin degradar recuperación | Auditar primero; BasinKV no es genérico |
| P2 | Prefill/decode buffer lifecycle | Workspace temporal recuperable reduce pico/fragmentación | Sólo si profiling muestra cuello de botella |
| P2 | BasinKV/QSA NVMe | Puede ampliar capacidad de estado QSA, pero el overflow NVMe medido penaliza decode fuertemente | Investigación secundaria; exigir perfil de carga y umbral de regresión |
| P2 | DFlash2 / batched verification | Ya existe DFlash2 en la rama Qwen4; evaluar frente a MTP, no portar desde Betelgeuse | Benchmark separado; no duplicar |
| P3 | MLA / CISA | Retrieval comprimido/esparso mantiene exactitud útil | No iniciar implementación |

## 5. Plan de ejecución por gates

### Gate 0 — Baseline de repositorios y procedencia (remota)

- [x] Verificar Betelgeuse repo, licencia MIT, main SHA y handover.
- [x] Verificar el fork y la rama Qwen4 objetivo en SHA `a763751573446fdccbdb33922fc8bed6ca00f166`.
- [x] Inspeccionar router, ExpertHeat, PcieModel, ExpertSlices, route dump y staging del motor Qwen4.
- [x] Distinguir la línea `main@c234774...` Flash-Next de la rama Qwen4; no mezclar sus `FNX_ROUTE_TRACE`/`FNX_PREFETCH_PROBE` con Qwen4.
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

**Estado:** GATE 0 COMPLETADA para el motor Qwen4; GATE 1 RFC Qwen4 PREPARADO (diseño remoto, aún sin instrumentación ni dataset).  
**Objetivo de integración:** `robertosantosx2/Strata`; upstream de referencia `Niko1221/Strata`. El fork alternativo `alesha-pro/Strata` queda identificado como procedencia de la campaña MSI documentada, sin asumir equivalencia de código.  
**Evidencia:** commits, ramas, PRs y rutas de código indicados en este expediente.  
**No ejecutado:** cambios de código de runtime, builds, CI, benchmarks o prueba física MSI.

Siguiente gate: Gate A Qwen4 — diseñar la captura de `f_cur_in`/MatIn en taps seleccionados junto con las rutas exactas del bloque objetivo, evitando el callback síncrono como recolector normal. El RFC específico está en `robertosantosx2/Strata` rama `research/betelgeuse-qwen4-oracle-20261212`, commit `278c374403377cc6b38c2506f824c5d640bb7611`, basada en la rama Qwen4 `a763751...`. La fase sigue siendo shadow-only: sin tickets ni I/O predictivo.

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

- **Target de desarrollo Qwen4:** [robertosantosx2/Strata](https://github.com/robertosantosx2/Strata), rama `docs/qwen4-omp-mtp-msi-experiment-2026-12-08` en `a763751573446fdccbdb33922fc8bed6ca00f166`, asociada a [upstream PR #8891](https://github.com/Niko1221/Strata/pull/8891). Esta rama contiene el motor Qwen4 `hy4flash_gguf` completo.
- **Main antiguo:** `robertosantosx2/Strata@c234774038d1c9249cb33637d27b895d47b39786`, ruta Flash-Next; sus componentes FNX no son baseline del Qwen4.
- **Benchmark MSI alternativo:** [alesha-pro/Strata@6328e2f](https://github.com/alesha-pro/Strata/commit/6328e2f1e9a0a959a34080ea510818c6107efbd3), otro fork del upstream. Se compararon blobs del código Qwen4 y son idénticos en `expert_heat.hpp`, `pcie_model.hpp`, `own/router.cu`, `forward.cu` y `engine.cpp`; por tanto, el benchmark y la rama objetivo comparten esos componentes exactos.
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

La consulta del fork también muestra PR local #4 para instrumentación KV. Para Qwen4, el mecanismo de captura realmente auditado es `HY4_FLASH_ROUTING_DUMP`: filas de texto `step block expert[16]`. El callback realiza D2H síncrono y `forward.cu` sincroniza el stream; además invalida algunas rutas optimizadas. Sirve como ground truth diagnóstico, no como benchmark de rendimiento ni como recolector siempre activo. `FNX_ROUTE_TRACE`/`FNX_PREFETCH_PROBE` y el helper genérico `--dump-routing` pertenecen a rutas/formatos distintos; su compatibilidad con Qwen4 no está establecida.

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

## 13. Auditoría específica del motor Qwen4 y ajuste de prioridad (2026-12-12)

### Código y estado real

- El motor Qwen4 vive en `engine/src/hy4flash_gguf/`; su rama objetivo es `docs/qwen4-omp-mtp-msi-experiment-2026-12-08` (`a763751...`). La documentación fija 40 bloques de trunk + el bloque MTP del archivo y un perfil de expertos 40 × 256; el router CUDA es sigmoid + selection bias, top-16.
- `engine/include/strata/hy4flash_gguf/expert_heat.hpp`: `ExpertHeat` sólo observa IDs ya seleccionados; decae la frecuencia a la mitad cada 100 tokens y usa una muestra acotada de hasta 32 slots para elegir víctimas. No predice rutas futuras.
- `engine/include/strata/hy4flash_gguf/pcie_model.hpp`: ajusta un modelo de coste CPU/GPU para distribuir misses actuales; no predice qué experto se seleccionará.
- `engine/src/hy4flash_gguf/forward.cu`: `ExpertSlices::plan_slots()` recibe IDs exactos del bloque actual; `stage_async()` obtiene gate/up/down desde mmap/pread, usa staging pinned y una CUDA copy stream. Es una ruta de miss demand-driven, no se encontró prefetch de expertos futuros.
- `engine/src/hy4flash_gguf/engine.cpp`: `HY4_FLASH_ROUTING_DUMP` registra `step`, `block` y 16 IDs, pero copia sólo una fila; si `n_tok>1` pierde las demás. Durante prompt chunks `rd.step` puede permanecer en 0. `forward.cu` sincroniza el stream antes del callback; es diagnóstico, no benchmark ni traza completa de prompt.
- `docs/QWEN4_35B.md` documenta DFlash2 y sus experimentos en esta rama. No se debe portar DFlash2 de Betelgeuse como si faltara. MTP Qwen4 sigue siendo una línea separada asociada a PR #8891.
- Los archivos Qwen4 clave de la rama `a763751...` tienen los mismos blob SHAs que `alesha-pro/Strata@6328e2f...` en `expert_heat.hpp`, `pcie_model.hpp`, `own/router.cu`, `forward.cu` y `engine.cpp`; se ha establecido equivalencia de esos componentes, no de todo el repositorio.

### Prioridad revisada

1. **P0 — learned Oracle Qwen4:** predictor INT8 entrenado para los taps Qwen4, con salida de probabilidad/ranking de los 256 expertos del bloque objetivo; comparar contra ExpertHeat y un lookahead determinista Qwen4-correcto.
2. **P0 — puente a `warm_scored`:** reutilizar del subsistema genérico `ExpertSource` la política de confianza, anticipación/deadline, presión de cola, presupuesto por ventana y contadores. El camino Qwen4 no llama actualmente a ese subsistema, así que primero decidir entre adapter de `ExpertSlices` o extraer una cola compartida pequeña; no duplicar scheduler.
3. **P1 — host-page warming:** activar el `warm`/`warm_scored` equivalente sobre las páginas GGUF del experto futuro; no reservar slots VRAM ni alterar `ExpertSlices`.
4. **P1 — pinned staging prefetch:** sólo si el page-cache prefetch demuestra reducir lecturas frías; crear pool separado y hacer late binding tras el route exacto. No ocupar las 16 × 3 staging ways de demanda.
5. **P1 — predictive admission:** sólo después; separar puntuación futura de `ExpertHeat` exacta y validar que no expulsa lectores/slots activos.
5. **P2 — BasinKV/QSA:** experimento específico de capacidad, no aceleración general; mantener fuera de la primera integración.
6. **No portar — DFlash2:** ya existe en la rama Qwen4. Comparar, no duplicar.

### Gate A — siguiente ejecución

- [x] Localizar el punto de ruta exacta: `LatentMoeTrace` en `forward.cu`, IDs top-16; `HY4_FLASH_ROUTING_DUMP` es síncrono.
- [x] Localizar candidato de feature tap: `reduced.as<float>()`, activación normalizada FP32 siempre disponible y pasada a `latent_moe`; `MatIn.f32` es opcional y puede ser null fuera del GEMM path.
- [x] Identificar el propietario de residencia/staging: `ExpertSlices`; no crear otro.
- [ ] Diseñar captura bounded de `f_cur_in` y route IDs futuros con ring buffer + writer asíncrono, sin modificar la ruta numérica.
- [ ] Auditar API GGUF mmap/pread para elegir `madvise`/`posix_fadvise`/`readahead` sin duplicar ownership de archivo.
- [ ] Recoger dataset diagnóstico Qwen4, medir overhead de instrumentación y crear splits por prompt/sesión.

**RFC específico:** https://github.com/robertosantosx2/Strata/tree/research/betelgeuse-qwen4-oracle-20261212

## 14. Reutilización del prefetch genérico de STRATA (2026-12-12)

Se inspeccionó `engine/include/strata/core/expert_source.hpp` y `engine/src/core/expert_source.cpp` en la rama Qwen4. STRATA ya tiene un subsistema de prefetch más completo que el que sugería la auditoría inicial:

- `RouterLookahead`: worker CPU que aplica el router BF16 de la siguiente capa a la activación de la capa actual; soporta profundidad 1–4, AVX2/AVX1 y estadísticas de top-k/top-k+4/top-k+10 frente a IDs exactos no residentes.
- `ExpertSource::warm_scored(layer, experts, conf, n, ahead)`: interfaz de predicción con confianza y distancia/deadline.
- `FileExpertSource::warm_scored`: admisión por confianza ajustada a presión de cola, presupuesto de bytes especulativos por ventana, deduplicación y deadline basado en el reloj de capas.
- `FileExpertSource::warm`: warming de páginas con `madvise(MADV_WILLNEED)` en Linux / PrefetchVirtualMemory en Windows.
- Contadores existentes: `pf_bytes`, `pf_used_bytes`, `pf_late`, `pf_rej_conf`, `pf_rej_budget`, `pf_budget_bytes`, `crit_us`, además de `pf_used`/`pf_unused`.

Este subsistema genérico no está conectado al motor `hy4flash_gguf`: no se encontraron referencias a `RouterLookahead`, `warm_scored` ni `ExpertSource` en `hy4flash_gguf/forward.cu` o `engine.cpp`. `hy4flash_gguf` usa `ExpertSlices` con su propio owner, staging y copy stream. Por ello, el trabajo no es escribir otro scheduler: es conectar el predictor a la política existente mediante un adapter o extraer un contrato/cola compartida pequeña.

El `RouterLookahead` genérico tampoco se puede usar sin adaptación: calcula raw BF16 dot-product top-k. El router Qwen4 aplica sigmoid + `exp_probs_b.bias` y selecciona top-16. Se debe implementar un baseline determinista que respete exactamente esa transformación y compararlo con el Oracle aprendido.

Decisión: reutilizar semántica y métricas de `warm_scored`, no duplicar scheduler; comparar `ExpertHeat`, lookahead Qwen4-correcto y Oracle aprendido; no asumir que `FileExpertSource` puede leer directamente los tensores latentes `ffn_routed_up/down` sin adaptar su layout.

Fuentes de código:
- https://github.com/robertosantosx2/Strata/blob/docs/qwen4-omp-mtp-msi-experiment-2026-12-08/engine/include/strata/core/expert_source.hpp
- https://github.com/robertosantosx2/Strata/blob/docs/qwen4-omp-mtp-msi-experiment-2026-12-08/engine/src/core/expert_source.cpp
- https://github.com/robertosantosx2/Strata/blob/docs/qwen4-omp-mtp-msi-experiment-2026-12-08/engine/tests/core/file_expert_source_test.cpp
- https://github.com/robertosantosx2/Strata/blob/docs/qwen4-omp-mtp-msi-experiment-2026-12-08/engine/src/hy4flash_gguf/forward.cu

## 15. Detalle de captura y límites del route dump Qwen4 (2026-12-12)

- `MatIn` (`engine/include/strata/hy4flash_gguf/mat.hpp`) contiene `q8`, `f16` opcional y `f32` opcional. `MatIn.f32` no es una fuente fiable para todos los backends porque puede ser null fuera del GEMM path.
- El tap de entrada recomendado para el primer experimento es `reduced.as<float>()` en `forward.cu`, justo después de `hc_pre`/RMS norm y antes de `latent_moe`; es la activación FP32 normalizada que alimenta el MoE. Registrar el `n_embd`, `n_tok`, bloque y posición.
- `HY4_FLASH_ROUTING_DUMP` sólo copia `top_k=16` IDs, aunque el callback puede recibir `n_tok>1`; por ello, en llamadas multi-row sólo guarda la primera fila. El paso se actualiza en el bucle de generación y los chunks de prompt pueden quedar etiquetados con step 0. Para el primer dataset, limitarse a decode steady-state con `n_tok==1`, o ampliar la callback con filas y posiciones explícitas.
- El nuevo callback debe seleccionar bloques/taps y pasar `block`, `n_tok`, `n_embd`, `reduced.as<float>()`, IDs exactos y generación/posición. Para evitar 40 sincronizaciones por token, sólo activar callback en los bloques seleccionados. Si se hace D2H asíncrono, copiar primero a un ring device dedicado para que el scratch `reduced` no se reutilice mientras el DMA lo lee.


## 16. Ejecución: primer Oracle Trace Collector en STRATA (2026-12-12)

Se ha pasado del RFC a una primera implementación diagnóstica en una rama aislada de STRATA:

- Rama: `research/betelgeuse-qwen4-trace-collector-20261212`.
- PR draft: https://github.com/robertosantosx2/Strata/pull/5
- Base: RFC `research/betelgeuse-qwen4-oracle-20261212`; no se modifica `main` ni la rama Qwen4 de benchmark.
- Cambios: `ForwardOptions::on_oracle_trace`; captura de `reduced.as<float>()` + IDs exactos `LatentMoeTrace`; posición absoluta, geometría Qwen4; formato binario `HY4ORCL1` v1; límite 64 MiB; herramienta stdlib `terminal/tools/inspect_hy4_oracle_trace.py`.
- Activación: `HY4_FLASH_ORACLE_TRACE=/ruta/trace.bin`.
- Sólo se serializan llamadas de decode `n_tok==1`; no se capturan prompt chunks. El route dump de texto existente queda independiente.
- El hook sincroniza y hace D2H + escritura por bloque; se desactivan caminos async/window/graph mientras está habilitado. Es sólo para dataset y depuración, nunca para medir tok/s.

**Estado honesto:** implementación remota creada y PR draft abierto; el estado GitHub indica mergeable/clean, pero no hay CI reportada. No se ha compilado CUDA, no se ha ejecutado en el MSI y no existe todavía un dataset. No declarar Gate B0 validada hasta superar esas pruebas.

### Siguiente ejecución local

1. Revisar el PR #5 y compilar el target Qwen4 CUDA en el MSI (primero build incremental, sin benchmark).
2. Ejecutar una captura corta con el mismo GSQ-RCO IQ3_XXS y pack usados en la campaña de referencia; guardar SHA-256 de modelo y pack en un manifiesto lateral.
3. Validar el `.bin` con `python3 terminal/tools/inspect_hy4_oracle_trace.py <trace.bin>`; exigir `valid=true`, `invalid_expert_ids=0`, `nonfinite_feature_values=0` y cobertura de bloques esperada.
4. Repetir una generación determinista con la variable desactivada y activada para comprobar que la captura no cambia tokens/logits. No comparar velocidades entre esas ejecuciones.
5. Sólo después preparar dataset splits por sesión y comparar ExpertHeat, lookahead determinista Qwen4 y predictor aprendido.

## 17. Execution update — Oracle collector reconciliation (2026-12-16)

The original Hy4-Flash collector in STRATA PR #5 was not the runtime path used by the target `qwen4exp` model. It has been closed as superseded and must not be used as evidence for Qwen4Exp.

Two replacement approaches were retained for distinct reasons:

- **PR #6 — generic Qwen4 native generation collector:** clean `main` base; records the normalized router-input FP32 row and exact top-k IDs from the generic generation/verifier path. It has source-level validation only; CUDA compile, MSI trace, and capture-off/on equivalence remain NOT RUN.
- **PR #7 — native verifier doorbell collector:** strongest implementation for accepted-prefix/tree publication. MSI build and native-pack smoke passed: 80 records, 40/40 blocks, zero invalid expert IDs and zero non-finite features. It deliberately limits capture to a single-stage/full-layer-range verifier. Accepted speculative draft and selected tree-path runtime tests remain NOT RUN.

PR #7 currently targets the historical trace-collector branch that also served as PR #5's base. Do not merge it into the integration line until a clean-base port/rebase proves that the obsolete Hy4-Flash implementation is not pulled in. Keep PR #6 as a clean-base fallback until that ancestry issue is resolved.

The Oracle remains an observation source for offline analysis/training. It is not a router, predictor, or prefetch scheduler in this milestone. WYN remains a separate mathematical/routing-calibration track.
