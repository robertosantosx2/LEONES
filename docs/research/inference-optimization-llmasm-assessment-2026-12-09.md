# Evaluación de inference-optimization para llm.asm

**Fecha:** 2026-12-09  
**Tipo:** investigación documental; propuesta, no implementación  
**Destino:** `alesha-pro/llm.asm`, con registro en LEONES  
**Fuente principal:** `lxe/inference-optimization`, pin LEONES `2a7b6faac1f216c32977a21b7e036f0f755e7aa0`

## 1. Decisión ejecutiva

El corpus aporta ideas útiles, pero no justifica importar kernels, cuantizaciones ni dependencias. Para llm.asm se recomienda estudiar primero la reutilización multi-token de pesos durante prefill y la agrupación de rutas MoE por experto. La gestión de residencia de expertos es una línea posterior y debe mantener un backend CPU-only completo.

No se propone CUDA como requisito, ni sustituir Q8_0, ni retirar el prefill batched o AVX-VNNI 256-bit ya integrados/validados. Los resultados del corpus son `reported` por sus proyectos de origen; no son mediciones de llm.asm ni de LEONES.

## 2. Restricciones no negociables

1. **CPU-only funcional:** cualquier función opcional de GPU debe poder desactivarse y no bloquear carga, ejecución, fallback ni tests en CPU.
2. **ISA dispatch explícito:** baseline portable, AVX2 y AVX-VNNI como rutas diferenciadas; no ejecutar instrucciones VNNI sin comprobar capacidad.
3. **Preservar Q8_0 y el camino existente:** una técnica nueva debe coexistir con los formatos y kernels actuales. No reemplazar el backend Q8_0 por una cuantización experimental.
4. **Preservar prefill batched:** no aceptar optimizaciones de decode que degraden el prefill de forma no medida.
5. **Exactitud y reproducibilidad:** referencia escalar, tests diferenciales, casos extremos, determinismo cuando corresponda y comparación de logits/salidas.
6. **Separación de capas:** formatos de pesos, planificación MoE, memoria/caché y kernels no deben quedar acoplados entre sí.
7. **Sin dependencias obligatorias externas:** no incorporar runtimes, frameworks, Python, CUDA ni bibliotecas de terceros al camino mínimo de inferencia.

## 3. Hallazgos y aplicabilidad

### A. Reutilización de pesos para varios tokens — prioridad de investigación P1

Fuente: [multi-token CPU expert GEMV weight decode reuse](https://github.com/lxe/inference-optimization/blob/2a7b6faac1f216c32977a21b7e036f0f755e7aa0/techniques/cpu-kernels/multi-token-cpu-gemv-weight-decode-reuse.md).

**Idea:** si un experto procesa T tokens en el mismo paso, cargar/decodificar su bloque de pesos una vez y acumular contra las activaciones de los T tokens. No ejecutar T GEMV independientes cuando la organización de datos permite un GEMM/GEMV agrupado.

**Encaje:** alto para prefill batched y, más adelante, ventanas de verificación especulativa. El principio también puede beneficiar proyecciones densas si la implementación actual vuelve a recorrer pesos por token.

**Adaptación llm.asm:** empezar con el formato ya soportado (Q8_0) y sus kernels actuales. Diseñar una ruta multi-row que reutilice el bloque Q8_0 en registros/L1, con límites de filas y acumuladores ajustados al número de registros. Mantener el camino T=1 sin cambios. No adoptar T16 ni su layout de expertos.

**Riesgos:** presión de registros, spills, acumuladores y orden de suma que alteren el resultado; buffers L1 que compitan con activaciones; umbral T demasiado bajo que empeore decode.

**Gate:** salida diferencial contra T llamadas de referencia, tests T=1/2/4/8 y longitudes no múltiplos de tile; microbench de kernel y benchmark end-to-end separados. Aceptar sólo si mejora prefill y no introduce regresión relevante en decode T=1.

### B. Agrupación de tokens por experto — prioridad de investigación P1

Fuente: [unique-expert dedup](https://github.com/lxe/inference-optimization/blob/2a7b6faac1f216c32977a21b7e036f0f755e7aa0/techniques/moe/unique-expert-dedup-token-grouping.md).

**Idea:** invertir la tabla token→top-k expertos en listas experto→tokens. Ejecutar una unidad por experto único y reutilizar sus pesos con todos los tokens asignados.

**Encaje:** alto si llm.asm incorpora/ejecuta MoE con varios tokens por paso. Es complementario a la reutilización multi-token: primero se agrupan las rutas, después el kernel procesa cada experto y sus filas.

**Adaptación llm.asm:** estructura CPU genérica basada en conteo, prefijos y scatter (CSR), sin atomics de GPU ni requisito CUDA. Para lotes pequeños, evaluar un algoritmo simple sin asignación dinámica; para lotes grandes, histograma + prefix sum + scatter. Preservar el peso/router score de cada slot y el orden semántico de acumulación por token.

**Riesgos:** overhead mayor que el ahorro en T pequeño; desequilibrio por expertos calientes; orden no determinista; exceso de memoria temporal; errores de top-k o de ponderación.

**Gate:** tests con routing repetido, routing totalmente distinto, experto no residente, top-k variable y T=1; comprobar igualdad de logits y medir el coste de agrupación incluido.

### C. Caché de expertos y residencia por niveles — prioridad P2, diseño antes de código

Fuentes:
- [CPU/GPU split of RAM-resident experts](https://github.com/lxe/inference-optimization/blob/2a7b6faac1f216c32977a21b7e036f0f755e7aa0/techniques/moe/cpu-gpu-split-of-ram-resident-experts.md)
- [elastic KV shared with expert cache](https://github.com/lxe/inference-optimization/blob/2a7b6faac1f216c32977a21b7e036f0f755e7aa0/techniques/offload-memory/elastic-kv-shared-with-expert-cache.md)

**Idea:** separar el almacenamiento canónico de expertos de las copias residentes y decidir qué expertos permanecen en el tier rápido. El material describe CPU RAM como tier completo y GPU como caché opcional; también documenta que KV y expertos compiten por VRAM.

**Encaje:** arquitectónico para modelos MoE mayores que la memoria rápida disponible. No debe confundirse con una obligación de ejecutar expertos en GPU.

**Adaptación llm.asm:** gestor independiente del backend con inventario de expertos, bytes por experto, ubicación canónica, estado residente, pin/refcount, política de admisión/evicción, presupuesto por tier y contadores de hit/miss/bytes/latencia. CPU RAM debe ser el fallback universal. La caché GPU, si existe, es una aceleración prescindible. No mapear directamente la política de Strata: sus resultados dependen de su runtime, hardware, formatos y scheduler.

**Riesgos:** thrashing, evicción de expertos en uso, picos de RAM/VRAM, fragmentación, doble contabilización con KV, coste de transferencia superior al cálculo CPU, estado inconsistente al fallar una carga.

**Gate:** simulador de trazas primero; invariantes de pin/refcount y presupuestos; tests de fallo/evicción; sólo después backend real. Medir tasa de aciertos y tiempo total por token, no sólo número de expertos residentes.

### D. KV paginada y cuantizada — prioridad P2/P3, no duplicar trabajo existente

Fuentes:
- [paged KV 16-token blocks](https://github.com/lxe/inference-optimization/blob/2a7b6faac1f216c32977a21b7e036f0f755e7aa0/techniques/kv-cache/paged-kv-16-token-blocks-refcounted.md)
- [INT8 per-token-head KV](https://github.com/lxe/inference-optimization/blob/2a7b6faac1f216c32977a21b7e036f0f755e7aa0/techniques/kv-cache/int8-per-token-head-kv-cache.md)

**Idea:** bloques KV con tabla de páginas y referencias permiten asignación incremental/compartida; INT8 por token y cabeza reduce aproximadamente a la mitad el tamaño frente a FP16, con escala local.

**Encaje:** paginación es un patrón de gestión de memoria, no una razón para reemplazar el contrato KV que ya se esté integrando en llm.asm. INT8 KV exige kernels de lectura/atención que consuman el formato eficientemente; almacenar comprimido y descomprimir a FP16 en cada paso puede anular la ganancia.

**Adaptación llm.asm:** auditar primero el estado de paged-KV existente y sus invariantes. Si falta, documentar bloque, tabla, refcount, crecimiento y rollback como contrato. Tratar INT8 KV como formato experimental separado con referencia FP16 y validación de calidad; no importar kernels CUDA/FlashAttention del corpus.

**Riesgos:** error acumulado en atención, escalas mal alineadas, fragmentación, coste de dequant, cambios de ABI y memoria temporal oculta.

**Gate:** test de round-trip y error por capa/cabeza; comparar logits y calidad en secuencias largas; medir bytes reales y latencia completa.

### E. T16 trellis + AVX-VNNI — no adoptar en la línea Q8_0 actual

Fuente: [T16 trellis GEMV](https://github.com/lxe/inference-optimization/blob/2a7b6faac1f216c32977a21b7e036f0f755e7aa0/techniques/cpu-kernels/t16-trellis-avx-vnni-fused-decode-gemv.md).

El corpus describe un formato trellis y un codebook diseñados conjuntamente con un kernel AVX-VNNI. El decode se fusiona algebraicamente con `vpdpbusd`; necesita cuantizador, layout, activaciones y referencia propios. Los resultados reportados de ancho de banda en i7-12700K no predicen el resultado de Q8_0 en i7-12650H.

**Decisión:** conservarlo como línea de investigación de formato MoE futuro, no como optimización directa de Q8_0. Cualquier experimento debe vivir detrás de un formato nuevo, con conversor propio y baseline exacta; nunca cambiar el formato por defecto ni retirar AVX2.

La página AVX2 asociada advierte que `vpmaddubsw` puede saturar si no se prueban límites matemáticos. No copiar una emulación aproximada de VNNI.

### F. Scheduling continuo / speculative decoding — prioridad P3

Fuente: [flat token-budget continuous batching](https://github.com/lxe/inference-optimization/blob/2a7b6faac1f216c32977a21b7e036f0f755e7aa0/techniques/prefill-batching/flat-token-budget-continuous-batching.md).

El presupuesto de tokens por paso mezcla filas decode y chunks de prefill. Es una idea de servidor multi-request, no una optimización aislada del kernel. Requiere estado por secuencia, KV por request, admisión y política de latencia. Mantenerla separada del motor single-request hasta que exista un contrato de serving multi-secuencia. Speculative decoding requiere además sampler/verificador exactos y rollback de KV.

## 4. Orden recomendado de trabajo

| Orden | Línea | Motivo | Entregable previo a implementación |
|---|---|---|---|
| 1 | Multi-token Q8_0 weight reuse | Reutiliza el formato y SIMD actuales; protege el prefill batched | Diseño de tile y benchmark harness T=1/2/4/8 |
| 2 | CPU expert route grouping | Elimina lecturas duplicadas en lotes MoE | Especificación CSR y modelo de coste |
| 3 | Expert residency/cache manager | Habilita modelos MoE grandes sin exigir GPU | Contrato de estados, tiers, refcount y simulador |
| 4 | KV paging audit / INT8 KV study | Controla memoria sin mezclarlo con el kernel de pesos | Auditoría del contrato existente y quality gate |
| 5 | T16 / speculative / continuous batching | Requieren formatos o subsistemas adicionales | RFC separado cuando haya caso de uso y baseline |

## 5. Protocolo común de aceptación

- Registrar commit exacto, compilador, flags, CPU, ISA seleccionada, afinidad, RAM disponible y modelo/hash.
- Separar microbench del kernel y prueba end-to-end; informar mediana y dispersión, no sólo el mejor caso.
- Para cada variante, ejecutar referencia escalar y tests diferenciales con ceros, valores extremos, colas, dimensiones no alineadas y múltiples tokens.
- Informar prefill y decode por separado; reportar tok/s, latencia, memoria máxima, bytes transferidos y errores numéricos.
- Repetir A/B intercalado y no declarar mejora si el intervalo/variabilidad no respalda la diferencia.
- No convertir cifras upstream en resultados LEONES. Estado inicial de todas estas ideas: `REPORTED_EXTERNAL` / `PROPOSED`.

## 6. Conclusión

La mejor transferencia inmediata no es un kernel CUDA ni una nueva cuantización: es **reutilizar los pesos Q8_0 entre filas de prefill** y **agrupar las rutas MoE por experto**. El gestor de caché debe construirse como política de residencia independiente, con RAM/CPU como garantía funcional y GPU opcional. KV INT8 y T16 se mantienen como estudios separados, sujetos a gates de calidad y compatibilidad.

## Fuentes primarias

- https://github.com/lxe/inference-optimization/tree/2a7b6faac1f216c32977a21b7e036f0f755e7aa0/techniques
- https://github.com/alesha-pro/llm.asm
- https://github.com/robertosantosx2/LEONES/tree/main/research/experiments/qwen3-batched-prefill-avx-vnni-integration-20261203
- https://github.com/robertosantosx2/LEONES/tree/main/research/experiments/q8-avx2-vnni-microbenchmark-20261203
