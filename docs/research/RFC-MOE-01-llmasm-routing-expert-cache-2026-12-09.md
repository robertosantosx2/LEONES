# RFC-MOE-01 — Routing, ejecución y residencia de expertos para llm.asm

**Fecha:** 2026-12-09  
**Estado:** Propuesta de arquitectura; no aprobada para implementación  
**Ámbito:** futuro soporte CPU MoE en `robertosantosx2/llm.asm`  
**Restricción:** NASM x86-64 puro en el núcleo; CPU-only completo; GPU opcional y nunca requisito.

## 1. Resumen y decisión propuesta

Separar MoE en tres subsistemas con contratos independientes:

1. **Router y planificador:** conserva el top-k, scores y semántica del modelo; construye rutas token→experto y experto→tokens.
2. **Ejecutor de expertos:** procesa cada experto único una sola vez por lote, reutilizando el bloque de pesos entre los tokens asignados.
3. **Gestor de residencia:** controla qué pesos están en RAM y qué copias opcionales residen en un tier más rápido, con pin/refcount y política de admisión/evicción.

La primera implementación, si se aprueba, debe ser exclusivamente CPU/RAM. La GPU no forma parte del contrato mínimo. El diseño no importa el runtime ni el scheduler de Strata: toma únicamente el patrón de tiers y caché como idea, con invariantes propios de llm.asm.

## 2. Objetivos

- Soportar el flujo MoE de forma explícita sin contaminar las proyecciones densas.
- Evitar cargar/calcular el mismo experto repetidamente cuando varios tokens lo seleccionan.
- Reutilizar pesos de experto para un grupo de tokens (conexión con RFC-DENSE-01).
- Permitir expertos canónicos en SSD/NVMe y residencia de trabajo en RAM, si el modelo/loader lo soporta.
- Mantener fallback CPU/RAM determinista.
- Hacer observable el coste: routing, agrupación, carga, hit/miss, cómputo y mezcla.
- Poder probar el planificador y el gestor de caché sin ejecutar un modelo grande.

## 3. No objetivos

- No implementar CUDA, SASS, TensorFold, Strata ni dependencias de terceros.
- No exigir VRAM ni tener una ruta GPU como camino principal.
- No cambiar top-k, router logits, softmax, normalización, scores ni política de mezcla del modelo.
- No introducir predicción especulativa de expertos en la primera versión.
- No comprimir expertos con un formato nuevo.
- No integrar todavía KV cache, paginación KV ni scheduler multi-request.
- No convertir claims externos o benchmarks simulados en evidencia de llm.asm.

## 4. Flujo lógico

Para T tokens y top-k=K:

1. calcular router logits para cada token;
2. aplicar exactamente la política top-k y pesos de mezcla del modelo;
3. producir slots `(token_id, expert_id, route_weight, topk_slot)`;
4. agrupar slots por `expert_id`;
5. para cada experto único, obtener su peso residente;
6. ejecutar el MLP experto para las filas de tokens asignadas;
7. multiplicar por el peso de ruta y acumular en el buffer de salida de cada token;
8. liberar referencias/pins al terminar el uso del experto.

La agrupación no puede descartar slots duplicados: si un mismo experto aparece en más de una posición válida de un token (si la arquitectura lo permite), la semántica debe preservarse o rechazarse explícitamente en validación de configuración.

## 5. Representación de rutas

### 5.1 Contrato de entrada

Cada slot contiene:
- `token_index`
- `expert_id`
- `route_weight` (precisión original del router)
- `topk_slot` (orden original)
- opcionalmente flags de validación/debug

No reconstruir route_weight a partir de un histograma ni reordenar la reducción final sin especificarlo.

### 5.2 Estructuras de agrupación

Primera opción para CPU: CSR (Compressed Sparse Row) por experto:

- expert_counts[E]
- expert_offsets[E+1]
- token_slots[num_routes]

Construcción en dos pasadas:
1. contar rutas por experto;
2. prefix sum de counts;
3. scatter de slots en los rangos asignados.

Para E muy grande y T×K pequeño, comparar con una lista compacta de expertos únicos + listas pequeñas por experto. No reservar matrices densas E × T.

### 5.3 Tipos, overflow y estabilidad

Los tipos y límites deben formar parte del ABI: expert_counts y expert_offsets usan enteros sin signo de ancho fijo documentado (preferentemente 64-bit para offsets; 32-bit sólo para índices si el límite máximo está validado); token_slots usa índices de slot cuyo ancho se declara. Comprobar overflow antes de calcular T×K, prefijos acumulados, tamaños de asignación y E+1. Rechazar dimensiones que excedan los límites representables antes de reservar memoria.

La construcción estable se define así: conservar primero el orden original de slots; calcular counts; prefix-sum con comprobación de overflow; y scatter recorriendo los slots originales en orden ascendente. Esto produce orden estable por experto y preserva topk_slot; la mezcla final se ordena/reduce según el orden definido en §5.3.

### 5.4 Determinismo

Primera opción para CPU: CSR (Compressed Sparse Row) por experto:

- `expert_counts[E]`
- `expert_offsets[E+1]`
- `token_slots[num_routes]`

Construcción en dos pasadas:
1. contar rutas por experto;
2. prefix sum de counts;
3. scatter de slots en los rangos asignados.

Para E muy grande y T×K pequeño, comparar con una lista compacta de expertos únicos + listas pequeñas por experto. No reservar matrices densas `E × T`.

### 5.3 Determinismo

El resultado debe poder reproducirse con orden estable por experto y por slot. La acumulación final por token debe conservar un orden definido (por ejemplo, topk_slot ascendente) si la paridad de logits depende de ello. No usar atomics como solución de concurrencia.

## 6. Ejecutor de expertos

Un experto MoE normalmente contiene proyecciones gate/up/down y una activación no lineal. La primera fase ejecuta un experto y su grupo de tokens con los kernels densos existentes o la futura ruta multi-token del RFC-DENSE-01.

Secuencia por experto:
1. preparar las filas de activación asignadas;
2. ejecutar gate/up;
3. aplicar la activación exacta del modelo;
4. ejecutar down;
5. aplicar route_weight por slot;
6. scatter/acumular en salida del token.

La fusión gate+up sólo se permite si el layout del modelo lo soporta y la paridad se demuestra. No codificar dimensiones ni topologías específicas de Qwen en el planificador genérico.

## 7. Gestor de residencia y caché de expertos

### 7.1 Separación de ubicaciones

- **Canónico:** archivo de pesos del modelo, preferentemente mmap/lectura directa cuando sea seguro.
- **RAM residente:** copia o ventana de pesos disponible para ejecución CPU.
- **Tier GPU opcional futuro:** copia derivada de un experto; nunca única copia válida.

No confundir caché de expertos con KV cache: tienen ciclos de vida, granularidades, presupuestos y políticas diferentes.

### 7.2 Descriptor de experto

Cada experto debe tener metadatos mínimos:

- ID y tamaño en bytes;
- offset/longitud en el artefacto de pesos;
- formato/versión y alineación;
- estado de carga;
- ubicación actual;
- contador de referencias/pins;
- generación/version para invalidar handles obsoletos;
- contadores de hit, miss, bytes leídos y latencia de carga.

Los metadatos no deben duplicar tensores ni depender de punteros GPU.

### 7.3 Estado de carga y fijación (dimensiones separadas)

No modelar PINNED como estado excluyente de RESIDENT. Cada descriptor mantiene dos dimensiones:

- load_state: ABSENT, LOADING, RESIDENT, EVICT_PENDING o FAILED.
- active_refs/pin_count: contador independiente, inicialmente cero; un valor mayor que cero impide la expulsión.

RESIDENT + pin_count>0 significa residente y en uso. EVICT_PENDING sólo puede transicionar a liberación cuando pin_count==0; si se solicita expulsión mientras está fijado, se marca pendiente y permanece accesible hasta liberar la última referencia. Un handle incluye generación/version para detectar referencias obsoletas tras una expulsión y recarga.

Transiciones y errores deben definirse antes de codificar. La publicación de RESIDENT sólo ocurre después de validar longitud, alineación y formato. La carga fallida libera buffers parciales y publica FAILED sin exponer punteros incompletos.

### 7.5 Admisión y expulsión

Primera política recomendada: LRU aproximado con protección de expertos activos y presupuesto fijo de RAM. Evaluar LFU/frecuencia por ventana sólo con trazas que demuestren ventaja.

Reglas:
- reservar presupuesto antes de cargar;
- nunca expulsar un experto pinned;
- si no hay espacio, expulsar entradas evictable o fallar de forma explícita;
- evitar thrashing con una política de admisión separada de la política de expulsión;
- soportar una configuración sin caché, donde el experto se lee/procesa desde la fuente canónica cuando sea viable.

No decidir tamaño de caché ni número de expertos residentes por heurística de hardware no medida.

### 7.4 Contrato de carga y frontera NASM/loader

El gestor de residencia no puede asumir que NASM realiza mmap o E/S implícita. Definir una interfaz estrecha entre el núcleo NASM y el loader ya existente: resolver descriptor/offset/longitud, solicitar una ventana o buffer alineado, recibir resultado/error explícito y liberar el handle. Si la implementación usa syscalls Linux directas, enumerarlas y documentar ABI, códigos de error, alineación y ownership; si delega en el loader, documentar su ABI y ciclo de vida. No introducir libc, runtime C ni una biblioteca de terceros como dependencia del núcleo. El archivo canónico sigue siendo la fuente de verdad.

### 7.6 Falta de presupuesto para un batch

Si no cabe el conjunto de expertos solicitado, el gestor no debe entrar en un ciclo de evicción/recarga ilimitado. Política inicial: calcular el working set y reservar antes de ejecutar; si no cabe, devolver un error de capacidad explícito. Una fase posterior podrá dividir el batch en microbatches o ejecutar expertos secuencialmente, pero sólo con orden de mezcla determinista y límites de memoria demostrados. No degradar silenciosamente a lecturas SSD por token.

## 8. Concurrencia y fallos

- Un único propietario lógico del estado de caché; el acceso concurrente se diseña explícitamente.
- Las reservas y cambios de estado deben ser atómicos o protegidos por primitivas ya existentes y documentadas.
- La carga parcial nunca publica un experto como residente.
- Cada tarea de ejecución mantiene un pin hasta que termina el último kernel que lee sus pesos.
- En fallo de carga, se liberan buffers parciales y el modelo devuelve error; no continuar con pesos incompletos.
- No introducir locks por token ni atomics en el hot loop.
- Primera versión: sin prefetch especulativo ni I/O asíncrona compleja.

## 9. Memoria y tiers

El presupuesto se expresa en bytes reales, separado de KV y scratch:

`RAM_total = RAM_expert_resident + RAM_KV + RAM_activations + RAM_runtime + RAM_OS`

El gestor de expertos sólo administra `RAM_expert_resident`; no puede asumir control de KV ni consumir el margen reservado para activaciones/runtime. Un presupuesto global puede coordinar límites más adelante, pero no debe acoplar los dos gestores en la primera versión.

SSD/NVMe es almacenamiento de origen, no memoria de trabajo intercambiable con RAM. Si cada token requiere lectura aleatoria de expertos desde SSD, la latencia puede dominar; medir bytes/lecturas y tasa de reuse antes de prometer viabilidad.

## 10. Plan por fases

| Fase | Entregable | Condición de salida |
|---|---|---|
| M0 | especificación de topología MoE y formato de pesos | arquitectura, expert count, top-k y layout confirmados |
| M1 | simulador de routing y CSR | paridad de slots y orden determinista |
| M2 | ejecutor CPU sin caché (todos los pesos accesibles) | logits de referencia y salida exacta dentro de tolerancia |
| M3 | gestor RAM con pin/refcount y LRU | invariantes, fallos y presupuesto probados |
| M4 | carga desde artefacto mmap/SSD | límites, alineación, errores y rendimiento medidos |
| M5 | optimización multi-token por experto | integración con RFC-DENSE-01, mejora end-to-end demostrada |
| M6 | tier acelerador opcional | sólo si hay caso medido; CPU-only continúa funcionando |

No saltar de M1 a M4: primero demostrar routing y ejecución correcta con pesos ya accesibles.

## 11. Protocolo de validación

### Funcional
- top-k=1 y top-k>1;
- todos los tokens seleccionan el mismo experto;
- todos seleccionan expertos distintos;
- distribución sesgada y uniforme;
- experto no residente, residente, pinned y evict_pending;
- carga truncada, offset inválido, formato no soportado;
- T=1 y batch parcial;
- mezcla con route weights extremos y suma de varias rutas al mismo token.

### Numérico
Comparar router logits, índices top-k, route weights, salida por experto y logits finales. Registrar diferencias por capa; no validar sólo texto generado.

### Rendimiento
Medir por separado:
- tiempo de routing;
- agrupación;
- espera/carga de expertos;
- ejecución MLP;
- mezcla/scatter;
- bytes SSD→RAM;
- hit rate y miss rate;
- pico de RAM;
- tokens/s end-to-end.

Usar trazas de routing reales y sintéticas. La simulación no cuenta como rendimiento de inferencia.

## 12. Criterios de aceptación

- CPU-only completo, sin GPU ni CUDA.
- Top-k y route weights equivalentes a la referencia.
- No se pierde ningún slot ni se duplica una contribución.
- Refcount/pin nunca permite evicción durante lectura.
- El presupuesto RAM se respeta o falla explícitamente.
- No hay lectura de pesos inválidos o parcialmente cargados.
- La caché puede desactivarse sin alterar la semántica.
- La ruta densa existente sigue funcionando sin MoE.
- Métricas separan coste de cache, routing y cómputo.
- Las mejoras se demuestran en hardware y modelo identificados; claims upstream siguen siendo externos.

## 13. Relación con otros RFC

- **RFC-DENSE-01:** proporciona el contrato multi-token para procesar grupos de filas contra pesos de un experto. El RFC MoE no debe duplicar ese kernel.
- **KV cache:** subsistema independiente. No compartir refcounts, allocator ni presupuesto privado sin un RFC de coordinación.
- **Expert cache de Strata / corpus externo:** sólo inspiración para tiers, admisión y observabilidad; no copiar implementación, formato, scheduler ni supuestos de hardware.

## 14. Referencias

- [llm.asm — rama Qwen3-8B](https://github.com/robertosantosx2/llm.asm/tree/research/qwen3-8b-sprint0-1-2026-12-02)
- [llm.asm — prefill batched + AVX-VNNI](https://github.com/robertosantosx2/llm.asm/tree/integration/qwen3-batched-prefill-avx-vnni-2026-12-03)
- [Inference optimization — unique expert dedup](https://github.com/lxe/inference-optimization/blob/2a7b6faac1f216c32977a21b7e036f0f755e7aa0/techniques/moe/unique-expert-dedup-token-grouping.md)
- [Inference optimization — expert residency](https://github.com/lxe/inference-optimization/blob/2a7b6faac1f216c32977a21b7e036f0f755e7aa0/techniques/moe/cpu-gpu-split-of-ram-resident-experts.md)
- [LEONES — evaluación de técnicas para llm.asm](./inference-optimization-llmasm-assessment-2026-12-09.md)

**Estado de evidencia:** arquitectura propuesta. No implementada, compilada ni validada en MSI.
