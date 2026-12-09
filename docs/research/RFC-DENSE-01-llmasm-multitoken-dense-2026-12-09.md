# RFC-DENSE-01 — Ejecución multi-token para capas densas en llm.asm

**Fecha:** 2026-12-09  
**Estado:** Propuesta de diseño; no aprobada para implementación  
**Ámbito:** motor de inferencia CPU de `robertosantosx2/llm.asm`  
**Referencia de código:** `integration/qwen3-batched-prefill-avx-vnni-2026-12-03` y `feature/avx-vnni-q8-qwen3-8b-2026-12-03`  
**Restricción:** NASM x86-64 puro en el núcleo de inferencia; cero libc/runtime/dependencias nuevas.

## 1. Resumen y decisión propuesta

Definir una ruta densa multi-token que procese varias filas de activaciones contra una matriz Q8_0, reutilizando cada bloque de pesos mientras se calcula más de una salida. Debe ser una extensión de la ruta batched prefill existente, no un reemplazo.

La ruta propuesta conserva:

- Q8_0 y el formato `.asmbin` v1/v2 existentes.
- El camino escalar/de referencia y el decode de una fila.
- AVX2 como ruta ampliamente compatible.
- AVX-VNNI de 256 bits como ruta opcional cuando CPUID lo confirme.
- La ejecución CPU-only como implementación completa y obligatoria.
- La semántica y los resultados de la ruta actual; cualquier cambio numérico requiere un gate explícito.

No se propone CUDA, AVX-512 obligatorio, cambiar el formato de pesos ni añadir un framework de álgebra lineal.

## 2. Estado de partida y motivación

La rama de integración documenta prefill batched: bloques de tokens procesados juntos para recorrer cada fila de pesos una vez por lote. El README de esa rama informa resultados externos del proyecto para Qwen3-0.6B y Qwen3-8B, y el historial de trabajo LEONES contiene campañas separadas para prefill batched y AVX-VNNI. Esas cifras no son una predicción para el MSI ni para otra CPU.

El problema que aborda este RFC no es «añadir batching» desde cero. Es especificar una ruta densa estable que:

1. haga explícito el contrato de matriz y stride para T filas;
2. reutilice el bloque Q8_0 mientras procesa varias filas;
3. mantenga el decode T=1 barato;
4. seleccione ISA de forma segura;
5. permita medir por separado kernel, prefill completo y decode.

## 3. Modelo de datos y contrato

Para una proyección (Y = X W^T):

- (X): T filas de activaciones FP32, layout row-major, stride explícito.
- (W): N filas de pesos Q8_0, formato y escalas existentes, sin conversión persistente.
- (Y): T filas de salida FP32, layout row-major, stride explícito.
- Dimensiones: M=T tokens, K=entrada, N=salida.
- El contrato debe admitir dimensiones no múltiplos de los tiles y filas finales parciales.
- Las escalas Q8_0 se interpretan exactamente como en el kernel de referencia actual.

El kernel recibe punteros, dimensiones, strides y rango de filas. No debe inferir el layout a partir de un modelo específico ni depender de offsets globales implícitos.

### 3.1 Contrato binario Q8_0 obligatorio

Antes de escribir un kernel, documentar desde el parser/loader real (no desde una suposición del RFC) el descriptor exacto del bloque: número de elementos por bloque, bytes totales, offset y tipo de escala, representación de los valores cuantizados, alineación y reglas para K parcial. El kernel recibe un descriptor validado o consume exactamente el layout ya normalizado por el loader; no debe reinterpretar cabeceras .asmbin ni asumir que v1 y v2 tienen la misma escala. Añadir tests de bytes/offsets contra fixtures reales para v1 y v2. Si el formato actual no admite un K parcial, el caller debe aplicar el padding/dispatch ya definido; no leer fuera de límites.

### 3.2 Política aritmética

Especificar en el contrato dónde se aplica la escala de cada bloque, la anchura y tipo de acumuladores, el orden de reducción, el redondeo/conversión de salida y el comportamiento ante valores no finitos. La referencia escalar define la semántica. AVX2 y AVX-VNNI deben documentar cualquier diferencia de orden de suma y medirse con tolerancias explícitas; no afirmar bit-exactness sin pruebas. Las escalas FP32 de v1 y FP16 de v2 deben convertirse/aplicarse según el loader y el kernel de referencia existentes.

## 4. Diseño de ejecución

### 4.1 Descomposición por tiles

Evaluar una familia pequeña de tiles `TILE_M × TILE_N × TILE_K`, empezando por `TILE_M ∈ {2,4,8}`. No fijar todavía un único tile. El tamaño final debe resultar de mediciones y análisis de registros/caché.

Para cada tile de salida:

1. inicializar acumuladores para las filas M activas;
2. recorrer un bloque K de pesos Q8_0;
3. cargar una vez el bloque de pesos y sus escalas;
4. aplicar el producto cuantizado a las M filas de activaciones;
5. acumular en FP32;
6. avanzar al siguiente bloque K;
7. escribir sólo las filas válidas.

La reutilización de pesos debe ser real: el mismo bloque cargado alimenta varias filas. No vale llamar M veces al kernel de una fila desde un wrapper y denominarlo GEMM.

### 4.2 Rutas ISA

- **Referencia:** implementación escalar/simple usada para pruebas diferenciales.
- **AVX2:** mantiene la ruta actual basada en operaciones INT8/FP32 y el formato Q8_0.
- **AVX-VNNI 256-bit:** ruta opcional para instrucciones VNNI de 256 bits, con comprobación CPUID/OS-state correcta. Debe usar el mismo contrato de entrada/salida.
- **AVX-512:** fuera del alcance de este RFC. No confundir resultados AVX512-VNNI publicados por otras máquinas con AVX-VNNI 256-bit.

La selección de ISA se hace una vez en inicialización, no en cada bloque interno. Nunca se ejecuta una instrucción no soportada por la CPU.

### 4.3 Decode T=1

El caso T=1 conserva el camino de decode existente. Si el dispatcher prueba una ruta multi-token, debe caer al kernel actual para T=1 salvo evidencia reproducible de que una variante nueva lo mejora sin regresión. Evitar presión de registros y coste de preparación para una sola fila.

### 4.4 Proyecciones candidatas

Aplicar primero a proyecciones densas ya existentes en Qwen: Q/K/V/O y gate/up/down. La fusión de QKV o gate+up sólo se considera cuando el layout contiguo, las dimensiones y la exactitud están demostrados; no introducir fusión como requisito del RFC.

## 5. Paralelismo y planificación

La partición primaria debe ser por rangos disjuntos de filas de salida N o por tiles independientes, evitando escrituras concurrentes sobre la misma salida. El paralelismo de tokens M puede ser útil si hay suficientes filas, pero no debe crear barreras adicionales innecesarias.

Reutilizar el pool de hilos existente y su política de sincronización. No crear un segundo thread pool ni introducir locks por bloque. Para lotes pequeños, la sobrecarga de dispatch/sincronización debe medirse y puede ser mejor ejecutar en un solo hilo.

## 6. Presupuesto de memoria y recursos

- Sin copias persistentes de matrices.
- Sin expansión de pesos Q8_0 a FP32.
- Buffers temporales limitados y dimensionados por tile.
- No reservar un buffer de activaciones de tamaño ilimitado en función de prompt length.
- No asumir que L2/L3 o ancho de banda son idénticos entre MSI y sistemas de benchmark externos.
- Medir spills, presión de registros y misses de caché cuando las herramientas disponibles lo permitan.

## 7. Exactitud y compatibilidad

Comparar contra el kernel de una fila repetido T veces y contra la referencia escalar Q8_0. El orden de acumulación puede cambiar los últimos bits; registrar tolerancias y no prometer bit-exactness sin medirla.

Matriz mínima de casos:

- T = 1, 2, 4, 8 y batch parcial.
- K/N alineados y no alineados con cada tile.
- filas finales incompletas.
- activaciones cero, valores extremos y escalas pequeñas/grandes.
- pesos negativos/positivos y bloques con patrones extremos.
- concurrencia con varios workers.
- v1 FP32 scales y v2 FP16 scales.
- AVX2 y AVX-VNNI 256-bit en máquinas compatibles.

## 8. Plan de benchmark y gates

**Gate D0 — contrato:** documentar ABI, layout, strides y semántica de escala; no tocar código.

**Gate D1 — microbench:** medir T=1/2/4/8 en cada kernel y tile, con ciclos/token, bytes leídos, tiempo y dispersión. T=1 es el control obligatorio de overhead aunque el dispatcher conserve el kernel actual. Instrumentar o inspeccionar el loop para demostrar que cada bloque de pesos se carga una vez por tile M y alimenta varias filas; una envoltura que invoque M veces el kernel T=1 no satisface el objetivo. Registrar también spills y tamaño de código cuando sea posible.

**Gate D2 — parity:** referencia escalar y kernel actual; logits y tokens greedy en los modelos de prueba.

**Gate D3 — end-to-end:** medir prefill y decode por separado, con prompts de varias longitudes y el mismo modelo/hash/configuración.

**Gate D4 — promoción:** sólo aceptar una ruta si:
- el prefill mejora de forma repetible para T>1;
- decode T=1 no sufre regresión relevante;
- no aumenta de forma desproporcionada el pico de RAM;
- las rutas AVX2 y CPU baseline siguen disponibles;
- no rompe Q8_0 ni .asmbin v1/v2;
- todos los resultados incluyen CPU, ISA, afinidad, compilador, commit y protocolo.

No se define un umbral de speedup hasta fijar una baseline reproducible en el hardware objetivo.

## 9. Riesgos y mitigaciones

| Riesgo | Mitigación |
|---|---|
| Registros insuficientes para múltiples acumuladores | limitar TILE_M; inspeccionar spills y medir |
| Mayor coste para T pequeño | dispatcher con umbral medido y fallback T=1 |
| Desviación numérica por orden de suma | referencia, tolerancias y parity end-to-end |
| Presión de memoria temporal | buffers por tile, no por secuencia completa |
| Dependencia accidental de VNNI | dispatch CPUID y ruta AVX2 siempre disponible |
| Pérdida del prefill batched existente | conservar ruta actual hasta que la nueva supere todos los gates |

## 10. Fuera de alcance

- Cuantizaciones nuevas (T16 trellis, NVFP4, FP8).
- KV cache, paginación o compresión de KV.
- MoE routing y caché de expertos.
- CUDA, GPU offload, AVX-512 obligatorio.
- Serving multi-request y continuous batching.
- Cambios de arquitectura o ABI del modelo sin RFC independiente.

## 11. Referencias

- [llm.asm — rama de prefill batched + AVX-VNNI](https://github.com/robertosantosx2/llm.asm/tree/integration/qwen3-batched-prefill-avx-vnni-2026-12-03)
- [llm.asm — rama Qwen3-8B AVX-VNNI](https://github.com/robertosantosx2/llm.asm/tree/feature/avx-vnni-q8-qwen3-8b-2026-12-03)
- [Inference optimization — multi-token CPU weight reuse](https://github.com/lxe/inference-optimization/blob/2a7b6faac1f216c32977a21b7e036f0f755e7aa0/techniques/cpu-kernels/multi-token-cpu-gemv-weight-decode-reuse.md)
- [LEONES — evaluación de técnicas para llm.asm](./inference-optimization-llmasm-assessment-2026-12-09.md)

**Estado de evidencia:** diseño propuesto. No implementado, compilado ni validado en MSI.
