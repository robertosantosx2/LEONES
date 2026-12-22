# Substrate y la inferencia MoE extrema en ARM64/Raspberry Pi

**Fecha:** 2026-12-22  
**Estado LEONES:** RESEARCH_ONLY / REVIEWED — auditoría documental y comparativa; sin reproducción física.  
**Referencia principal:** [HarleyCoops/Substrate](https://github.com/HarleyCoops/Substrate) y publicación de [@christiancooper](https://x.com/christiancooper/status/2134991965427315113).  
**Alcance:** motores from-scratch/assembly, cuantización extrema, MoE, Raspberry Pi 5, clústeres ARM, NEON, almacenamiento NVMe y offloading de expertos.

> **Conclusión ejecutiva:** Substrate, pi-infer y la familia llm.asm son las referencias más cercanas al problema. Substrate explora el extremo de un único Pi 5 de 16 GB con un MoE de 284B y expertos bajo demanda desde NVMe; pi-infer explora el reparto de expertos entre cuatro Pi 5; llm.asm aporta la línea de motores de inferencia en assembly y ports ARM64. NanoCamelid aporta un runtime Rust nativo y distribución; PiLLM, mlx-asm, lfm3-pi4-asm y vc4llm aportan kernels ARM y estrategias de implementación. Los resultados son claims publicados por los autores y no han sido reproducidos por LEONES.

## 1. Preguntas y criterios de comparación

La investigación se centra en cinco problemas que deben evaluarse por separado:

1. **Motor y dependencias:** implementación from-scratch, assembly, C/C++/Rust, freestanding, libc/runtime y dependencias externas.
2. **Cuantización:** bits por peso efectivos, metadatos/escales, formatos mixtos, calidad y kernels que consumen realmente cada formato.
3. **Residencia y almacenamiento:** RAM, mmap/page cache, NVMe, caché de expertos, prefetch, expulsión y tráfico físico de almacenamiento.
4. **Distribución:** expert parallel, tensor parallel, pipeline parallel, red, sincronización y consistencia del routing.
5. **Evidencia:** hardware, modelo exacto, SHA, contexto, prompt, prefill/decode, latencia, RSS, calidad, repeticiones y disponibilidad de logs.

No son comparables directamente cifras obtenidas con modelos, hardware, contexto, batch, protocolo o métricas diferentes. En particular, los tok/s de un modelo de prueba diminuto no son comparables con decode de un MoE de decenas o cientos de miles de millones de parámetros.

## 2. Substrate: modelo grande, memoria pequeña

### 2.1 Propuesta técnica comunicada

La publicación y el repositorio describen la cuantización de INTELLECT-4, modelo MoE de aproximadamente 284B parámetros, a cerca de 1,91 bits por peso: unos 67,9 GB frente a aproximadamente 568,8 GB en BF16. Se comunican alrededor de 13,8B parámetros activos por token y 43 capas. El objetivo es ejecutar el modelo en un Raspberry Pi 5 de 16 GB mediante kernels ARM64 assembly freestanding o casi zero-libc, con expertos cargados selectivamente desde NVMe y tool calling.

Los números describen el tamaño del artefacto cuantizado y el total de parámetros, no la memoria residente requerida en cada instante. El sistema depende de que solo una fracción de expertos esté activa y de que los pesos compartidos, caché y buffers quepan en RAM.

### 2.2 Arquitectura de memoria

El patrón central es convertir el routing MoE en una política de residencia:

- pesos compartidos residentes;
- caché limitada de expertos;
- almacenamiento completo en NVMe;
- lectura/refill de expertos seleccionados;
- observación del routing para analizar frecuencia y reutilización;
- posibilidad de prefetch y colocación adaptativa.

La distinción entre mmap/page cache, caché gestionada por el motor y prefetch predictivo es fundamental. mmap delega residencia al sistema operativo; una caché de expertos introduce política explícita; el prefetch intenta anticipar la demanda. No son mecanismos equivalentes y pueden coexistir si se definen ownership y límites de memoria.

### 2.3 Evidencia y límites

Las cifras de tamaño, velocidad y calidad publicadas por el autor deben etiquetarse como **UPSTREAM_REPORTED**. La demostración de ejecución local de un modelo de este tamaño es relevante, pero no equivale a rendimiento interactivo ni a calidad validada. Para aceptar una reproducción harían falta artefacto y SHA, modelo/tokenizer exactos, protocolo, logs, mediciones de lectura física, RSS, cache hit/miss, TTFT, prefill/decode y un conjunto de calidad con referencia BF16.

El post de X no fue accesible para inspección automatizada durante la investigación. Se conserva como fuente proporcionada por el usuario; no se atribuyen al post detalles adicionales que no estén disponibles en el repositorio o en la descripción aportada.

## 3. Proyectos comparados

| Proyecto | Implementación | Mecanismo principal | Hardware/modelo comunicado | Lectura LEONES |
|---|---|---|---|---|
| [Substrate](https://github.com/HarleyCoops/Substrate) | ARM64 assembly freestanding/casi zero-libc | Cuantización extrema, caché y refill de expertos desde NVMe | Pi 5 16 GB; INTELLECT-4 284B | Referencia principal de single-node MoE extremo |
| [pi-infer](https://github.com/mfranzon/pi-infer) | C++20 from-scratch, zero-deps | Formato .pim, kernels NEON Q4 y expert parallel | 4 × Pi 5 4 GB; Qwen4-35B-A3B según autor | Referencia principal de clúster MoE ARM |
| [llm.asm](https://github.com/alesha-pro/llm.asm) | NASM x86-64 y ports ARM64 | Motor de inferencia assembly, kernels y runtime mínimo | x86-64 y AArch64 | Base de ingeniería y portabilidad ISA |
| [jpr5/llm.asm](https://github.com/jpr5/llm.asm) | Port AArch64 | Port de motor y compatibilidad ARM | AArch64 | Referencia directa para ARM64 |
| [NanoCamelid](https://github.com/timtoole02/NanoCamelid) | Rust nativo | GGUF, NEON SDOT, tensor/pipeline parallel | Pi y clústeres ARM; Llama 70B distribuido según autor | Referencia de runtime y pruebas de paridad |
| [lfm3-pi4-asm](https://github.com/DarvinX/lfm3-pi4-asm) | Assembly ARM64 | Loader, tokenizer, graph, worker pool y greedy decode | Pi 4; LFM3-1.7B Q4_K_M | Ejemplo de inferencia ARM assembly completa |
| [PiLLM](https://github.com/aalkawaz/PiLLM) | C++ from-scratch + NEON | INT8 y dot product NEON | Pi 5 | Kernels aislados y medición de bandwidth |
| [mlx-asm](https://github.com/lintware/mlx-asm) | C11 + assembly + Metal | Q8_0/Q4_0, mmap, AVX2/AVX-512 y ARM DotProd/I8MM | x86-64, ARM64 y Apple Silicon | Fuente de kernels y dispatch por ISA |
| [vc4llm](https://github.com/Foadsf/vc4llm) | C++17 + NEON | Motor pequeño CPU-first | Pi 3B | Referencia histórica de ARM edge |
| [PicoLM](https://github.com/RightNow-AI/picolm) | C11 from-scratch | GGUF mmap y procesamiento por capas | Edge/CPU de memoria reducida | Patrón de lectura por capas; no es MoE gigante |
| [rust_llm](https://github.com/AyoubMDL/rust_llm) | Rust | GGUF, Q4–Q8, mmap y NEON | Pi Zero 2W según autor | Alternativa compacta para ARM |
| [Distributed Llama](https://github.com/b4rtaz/distributed-llama) | C++ distribuido | Tensor parallel sobre TCP | Clústeres de Pi y otros nodos | Baseline de distribución, no motor freestanding |
| [Hybrid Distributed Llama](https://github.com/Romyull-Islam/hybrid-distributed-llama) | Derivado de Distributed Llama | Nodos heterogéneos y mmap local | Clúster heterogéneo | Referencia secundaria; auditar madurez |
| [picoLLM](https://github.com/Picovoice/picollm) | SDK/runtime | Cuantización con asignación variable de bits | Multiplataforma | Referencia de cuantización, no equivalente assembly |

### 3.1 pi-infer: reparto de expertos

La descripción del autor comunica un motor C++20 propio, formato .pim, kernels Q4/NEON y un clúster de cuatro Pi 5. El diseño atribuye expertos a nodos y exige que las decisiones de routing y las reducciones numéricas sean coherentes. Esta es una lección clave: una pequeña divergencia de coma flotante puede cambiar el top-k de expertos y desincronizar la ejecución distribuida.

El claim de aproximadamente 9,7 tok/s para Qwen4-35B-A3B es upstream-reported. Antes de compararlo con otros motores se debe fijar el modelo/quant exacto, número de tokens, contexto, prefill/decode, tráfico TCP, almacenamiento, RSS por nodo y repeticiones. La cifra no es una medición LEONES.

### 3.2 NanoCamelid: tensor frente a pipeline parallel

Pipeline parallel reparte capas y resuelve principalmente capacidad; tensor parallel divide el cálculo de una misma capa y requiere comunicación más frecuente. El repositorio publica resultados de clúster, incluidos modelos que no caben en un único nodo. Debe auditarse qué arquitecturas MoE soporta cada camino y si la paridad de tokens está cubierta por pruebas.

### 3.3 PiLLM, mlx-asm y motores pequeños

PiLLM es valioso por sus kernels NEON y el método de comparar contra referencias, pero sus benchmarks con modelos de prueba pequeños no permiten extrapolar el rendimiento de LLMs grandes. mlx-asm es una referencia de kernels y dispatch por ISA, aunque no resuelve por sí solo la política de expertos MoE. PicoLM es útil para estudiar mmap y lectura por capas, no como equivalente de Substrate.

## 4. Comparación de mecanismos

| Mecanismo | Referencia | Qué aporta | Riesgo/pregunta pendiente |
|---|---|---|---|
| Assembly ARM64 freestanding | Substrate, llm.asm, lfm3-pi4-asm | Control fino del ABI, kernels y dependencias | Cobertura de instrucciones, mantenimiento y portabilidad |
| NEON SDOT / DotProd | pi-infer, NanoCamelid, PiLLM | Productos enteros eficientes | Compatibilidad real del SoC y calidad de acumulación |
| I8MM / SMMLA | mlx-asm | Mayor densidad de operaciones enteras en ARMv8.6+ | No está disponible en todos los Pi/SoC |
| Cuantización Q2/Q3/Q4 y 1,91 bpw | Substrate, pi-infer | Reduce almacenamiento y tráfico | Degradación de calidad y coste de dequant |
| Caché de expertos | Substrate | Evita releer expertos frecuentes | Política de expulsión y thrashing |
| Expert parallel | pi-infer | Reparte pesos y memoria entre nodos | Sincronización de routing y red |
| Tensor parallel | NanoCamelid, Distributed Llama | Paraleliza operaciones densas | Latencia de comunicación y all-reduce |
| Pipeline parallel | NanoCamelid | Permite modelos mayores que RAM de un nodo | Burbujas de pipeline y latencia token a token |
| mmap/page cache | PicoLM, mlx-asm | Simplifica lectura de pesos | Page faults, presión de memoria y control limitado |
| Prefetch adaptativo | Substrate | Oculta latencia NVMe si predice bien | Predicciones erróneas y contaminación de caché |
| Formato de pesos propio | pi-infer (.pim), Substrate | Layout ajustado al kernel y al I/O | Herramientas, conversión, versionado y ecosistema |

## 5. Cuantización: tamaño no equivale a velocidad ni calidad

La cuantización extrema reduce bytes por parámetro, pero la tasa nominal de bits no incluye necesariamente todos los metadatos, escalas, padding y estructuras auxiliares. Un formato de menor bpw puede ser más lento si el kernel necesita desempaquetado costoso o no está vectorizado. La comparación correcta debe medir tamaño total, bytes efectivos por parámetro, RSS, working set, bytes leídos físicamente desde NVMe, tiempo de dequant y GEMV/GEMM, error frente a pesos de referencia, calidad en tareas representativas y sensibilidad por capa/tensor.

No declarar una cuantización ganadora solo por su tamaño de fichero o tok/s.

## 6. Clúster Raspberry Pi: trade-offs

| Estrategia | Capacidad | Latencia/throughput | Comunicación | Uso recomendado |
|---|---|---|---|---|
| Un Pi + NVMe + caché de expertos | Alta si el offload es eficiente | Puede sufrir por lecturas aleatorias | Ninguna entre nodos | Modelos MoE grandes con routing disperso |
| Pipeline parallel | Suma capacidad de memoria | Latencia de pipeline; throughput depende del solapamiento | Activaciones entre etapas | Modelos densos o capas particionables |
| Tensor parallel | Divide matrices por nodo | Puede mejorar cálculo si la red es rápida | Comunicación por capa | Nodos homogéneos y red de baja latencia |
| Expert parallel | Divide expertos | Reduce peso por nodo; depende de localidad del routing | Activaciones/dispatch a expertos | MoE con routing estable y buena localidad |
| Híbrido | Flexible | Complejidad mayor | Mixta | Clúster heterogéneo con scheduler explícito |

Gigabit Ethernet puede convertirse en límite. Antes de escalar nodos hay que medir ancho de banda sostenido, RTT, jitter, serialización, tamaño de activaciones y sincronización. Una mayor cantidad de Pi no implica automáticamente mayor velocidad.

## 7. Oportunidades para LEONES

### llm.asm

- Mantener NASM x86-64 y desarrollar backend ARM64 separado, con contratos de kernel comunes y dispatch por capacidades.
- Estudiar SDOT, I8MM y kernels Q4/Q2; conservar referencia escalar y tests diferenciales.
- Separar loader/formato, dequant, kernel, scheduler y política de residencia.
- Mantener builds freestanding y Linux userspace como targets distintos; no mezclar supuestos de ABI.
- MSI x86-64 valida AVX2/AVX-VNNI; no puede validar rendimiento físico ARM/NEON. Los tests ARM deben usar CI/QEMU para corrección y hardware ARM para rendimiento.

### Strata

- Tratar caché de expertos, predicción y refill como subsistema de memoria independiente.
- Reutilizar lecciones de pi-infer para coherencia de routing, orden determinista y comunicaciones.
- Mantener contratos existentes de KV, QSA, KVarN/K4V2, Q4Lite, MTP y snapshots; la memoria de expertos no sustituye la KV cache.
- Instrumentar bytes NVMe, page faults, cache hit/miss, refill latency, expertos repetidos, stalls y rendimiento por capa.

### TensorFold

- Explorar primero mmap, page cache, lectura por capas y caché de expertos opcional.
- Mantener la ruta CUDA y la gestión de KV existentes separadas de un futuro backend ARM.
- En Android ARM64, auditar ABI, NDK, NEON disponible, almacenamiento, temperatura y presión de memoria antes de prometer soporte.

### NEPENTHES

Definir un protocolo de benchmark común: mismo modelo y SHA, cuantización, prompt, contexto, generación, número de nodos, red, dispositivo de almacenamiento, afinidad, temperatura, RSS, bytes físicos, TTFT, prefill, decode, calidad y repetición. Registrar UPSTREAM_REPORTED, REPRODUCED, MEASURED y CI_VALIDATED como estados separados.

## 8. Inventario de experimentos y auditorías relacionados en LEONES

- [Coordinated KV residency / adaptive prefix eviction (CoRE/APP)](../coordinated-kv-residency-adaptive-prefix-eviction-20261216/README.md).
- [KV residency simulator](../kv-residency-simulator-20261216/README.md).
- [Strata KVarN/K4V2](../strata-kvarn-k4v2-20261214/reference/README.md).
- [MemKernel — gestión de memoria semántica y relación con KV](../memkernel-memory-management-20261222/README.md).
- [llm.asm batched prefill / UEFI / MSI](../llm-asm-batched-prefill-uefi-msi-20261213/README.md).
- [Q8 AVX2 vs AVX-VNNI microbenchmark](../q8-avx2-vnni-microbenchmark-20261203/README.md).
- [Qwen3-8B AVX-VNNI](../qwen3-8b-avx-vnni-20261203/README.md).
- [Qwen3 batched prefill + AVX-VNNI integration](../qwen3-batched-prefill-avx-vnni-integration-20261203/README.md).

Estos expedientes son trabajos distintos: la relación temática no significa que compartan resultados ni que sus validaciones sean intercambiables.

## 9. Plan de auditoría priorizado

1. **pi-infer:** árbol de código, formato .pim, Q4/NEON, reparto de expertos, sincronización, benchmarks y licencia.
2. **Substrate:** formato cuantizado, kernel assembly, loader NVMe, caché, routing, trazas y calidad.
3. **mlx-asm:** kernels Q8/Q4, DotProd/I8MM, layout y tests diferenciales.
4. **NanoCamelid:** sharding, tensor/pipeline parallel, soporte MoE, protocolo de paridad.
5. **llm.asm ports:** diferencias AArch64, ABI, runtime y cobertura de kernels.
6. **PiLLM/PicoLM/lfm3-pi4-asm:** extraer patrones acotados de kernel, mmap y runtime.

Cada auditoría debe producir commits fijados, matriz de licencia, pruebas ejecutables, claims clasificados, riesgos y propuesta de integración; no copiar código antes de revisar licencia y procedencia.

## 10. Dictamen

**No sustituir llm.asm, Strata ni TensorFold por ninguno de estos proyectos.** La oportunidad consiste en combinar cuatro líneas desacopladas: kernels ISA específicos, cuantización validada por calidad, memoria consciente del routing y distribución explícita. Substrate es el caso límite de single-node NVMe; pi-infer, el caso límite de clúster ARM; NanoCamelid, el caso de runtime distribuido; mlx-asm y PiLLM, fuentes de kernels; llm.asm, la base de motor assembly.

**Limitación de cobertura:** la inspección de Codeberg fue parcial por restricciones de acceso. Las búsquedas regionales en China, Japón, Corea, Hong Kong y Taiwán no identificaron un equivalente público directo con el mismo conjunto de características; esto no demuestra inexistencia. Reddit/X se consideran fuentes de descubrimiento y claims, no evidencia experimental de LEONES.

---
*Documento de investigación documental. No se ha compilado ni ejecutado ninguno de los proyectos externos en hardware LEONES para esta auditoría.*
