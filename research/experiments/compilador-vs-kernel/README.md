# Compilador vs. kernels personalizados: compilación consciente de la física del hardware

**Proyecto:** LEONES  
**Identificador:** compilador-vs-kernel  
**Estado:** investigación y plan de transferencia; pendiente de validación de rendimiento en el MSI  
**Fecha:** 2026-12-12  
**Ámbitos:** Magnitude/Seismic, Herbert, STRATA, llm.asm, CPU x86-64, GPU y plataformas heterogéneas.

---

## 1. Resumen ejecutivo

Esta investigación estudia si los compiladores especializados y conscientes de las características físicas del hardware pueden reducir la dependencia de colecciones de kernels GPU escritos manualmente para cada combinación de arquitectura, cuantización, modelo y operación.

La tesis no es que los kernels especializados vayan a desaparecer. Es que muchas implementaciones específicas podrían convertirse en realizaciones generadas, evaluadas y seleccionadas por un compilador, manteniendo backends especializados cuando aporten ventajas verificables.

Se distinguen dos referencias:

- **Herbert / Philippe Anel:** compilación JIT especializada por modelo y máquina, con ejemplos en CPU y GPU y análisis de límites físicos.
- **Magnitude / Seismic / Tom Greenwald:** arquitectura de compilación con representación intermedia, dominios de candidatos, evaluación y estimación de costes, orientada a reducir el mantenimiento de kernels y autotuners específicos.

La oportunidad inmediata para nuestro MSI es estudiar la selección entre AVX2 y AVX-VNNI en el Intel Core i7-12650H y evaluar el backend CUDA en la RTX 3050 Laptop (sm_86, 4 GB). La oportunidad estratégica es transferir a STRATA una arquitectura de capacidades, candidatos y modelos de coste. Para llm.asm, la transferencia debe ser mucho más pequeña y preservar NASM, cero libc y el runtime bare-metal.

**Recomendación:** crear en LEONES una línea de investigación denominada *Physics-Aware Kernel Compilation*, usando Seismic como referencia arquitectónica, Herbert como referencia experimental y nuestros resultados de llm.asm/STRATA como banco de comparación.

## 2. Pregunta de investigación

¿Puede un compilador que conoce las capacidades y restricciones físicas de la máquina seleccionar o generar realizaciones de operaciones de inferencia que ofrezcan buena portabilidad, menor coste de mantenimiento y rendimiento competitivo, sin depender de un autotuning extenso en el arranque?

La hipótesis se descompone en cuatro afirmaciones independientes:

1. Una representación portable puede reducir el número de kernels mantenidos manualmente.
2. Un modelo físico/de costes puede descartar candidatos inviables y priorizar los prometedores.
3. La compilación y selección pueden reducir el tiempo de arranque frente a autotuners tradicionales.
4. Las realizaciones seleccionadas pueden competir con kernels manuales especializados.

Las afirmaciones 1–3 no prueban automáticamente la 4. Todas requieren validación separada.

## 3. Dos enfoques relacionados, pero no equivalentes

### 3.1 Herbert — Philippe Anel

Herbert explora la especialización JIT en función del modelo y del hardware. La idea es conocer de antemano dimensiones, capas, cabezas, formatos y capacidades de la máquina, y generar código con constantes y estrategias adaptadas.

Aspectos técnicos que interesa estudiar:

- Especialización de dimensiones y bucles.
- Elección de acumuladores, bloques y estrategias de memoria.
- Medición de límites físicos, incluido el ancho de banda efectivo.
- Planes diferentes para prefill y decode.
- Backends y mecanismos de generación específicos de cada plataforma.
- Cuantización y precisión diferenciadas por familia de matrices.
- Validación numérica además de rendimiento.

La serie de artículos de Anel sirve como material experimental para entender la relación entre el código generado, el hardware y los límites de rendimiento. Sus resultados no deben extrapolarse directamente a nuestro MSI: parte de las comparaciones utilizan CPU AVX-512, BF16 y GPU de gama alta.

### 3.2 Magnitude / Seismic — Tom Greenwald

Magnitude propone reducir la proliferación de kernels y soluciones específicas por backend mediante un compilador que separa la operación lógica de sus realizaciones físicas.

Conceptos que deben auditarse en el repositorio:

- Lenguaje y contratos de operaciones.
- Representación intermedia (IR).
- Refinamiento y construcción de candidatos.
- Candidate Domain / dominios de realizaciones.
- Evaluadores de candidatos y políticas de selección.
- Estimadores de coste.
- Backends CPU, CUDA, Metal y Vulkan, según la versión y disponibilidad.
- Preparación de kernels, runtime y cachés.
- Afinado nativo y presupuestos de búsqueda.

**Precisión importante:** no describir Seismic como un sistema que elimina toda medición o todo autotuning. La documentación de tuning distingue selección/estimación de candidatos de mecanismos de afinado nativo. Una búsqueda finita, con un modelo de costes imperfecto, no garantiza el óptimo global.

Las cifras anunciadas por el equipo —reducción de líneas de kernels y autotuners, mejoras de hasta 2× y estimaciones en menos de 5 ms— deben registrarse como afirmaciones del proyecto hasta que se reproduzcan con protocolo, hardware y datos públicos. La reducción de código tampoco demuestra por sí misma una mejora de rendimiento.

## 4. Ideas técnicas principales

### 4.1 Especialización por modelo y máquina

Una operación genérica puede convertirse en código especializado cuando se conocen sus dimensiones y el destino. Esto puede eliminar comprobaciones, divisiones, ramas y cálculos de índices en tiempo de ejecución.

La especialización debe contemplar al menos arquitectura e ISA, dimensiones y layout, formato de pesos y activaciones, régimen prefill/decode, restricciones de registros y memoria, backend y capacidades del controlador.

### 4.2 Medición de límites físicos

Las especificaciones del fabricante son límites o capacidades teóricas, no predicciones exactas del rendimiento de un kernel. Interesa medir ancho de banda efectivo, latencias relevantes, coste de lanzamiento, transferencias y comportamiento con distintos números de hilos.

El número de hilos no garantiza una mejora monotónica: la competencia por memoria, caché y ancho de banda puede empeorar el rendimiento.

### 4.3 Prefill y decode

No debe buscarse un único kernel óptimo para ambos:

- **Prefill:** mayor paralelismo y trabajo matricial; la fusión y el uso de unidades matriciales pueden ser decisivos.
- **Decode:** normalmente procesa pocos tokens y puede estar limitado por lectura de pesos, KV cache, latencias y costes fijos.

La selección de estrategia debe considerar contexto, batch, dimensiones y memoria disponible.

### 4.4 Portabilidad sin borrar diferencias físicas

Vulkan puede ofrecer una interfaz común a GPU de varios fabricantes, pero no garantiza el mismo rendimiento ni expone necesariamente todas las capacidades específicas. CUDA, HIP, Metal y Vulkan tienen mecanismos y restricciones distintos.

Arquitectura recomendada: backend portable como cobertura base y realizaciones especializadas opcionales cuando una ventaja se mida y justifique su mantenimiento.

### 4.5 Cuantización y precisión conscientes de la operación

No debe asumirse que una etiqueta Q4/Q8 describe una precisión uniforme para todas las matrices. Distintas familias pueden tener sensibilidad numérica y perfiles de coste diferentes.

El compilador/planner debería poder seleccionar formato de almacenamiento, precisión de activaciones, precisión de acumulación, ruta de cálculo, formato y política del KV cache.

La decisión debe estar condicionada por pruebas de fidelidad: logits, KL, acuerdo top-1 y pruebas funcionales pertinentes.

### 4.6 Modelo de costes y estimación

El coste estimado debería incorporar bytes leídos/escritos y ancho de banda; operaciones y throughput disponible; latencias y dependencias; presión de registros y ocupación; memoria compartida y sincronización; costes de lanzamiento; transferencias CPU↔GPU y almacenamiento; presión de memoria y fallos de caché.

Las estimaciones rápidas son útiles para filtrar candidatos y planificar; deben contrastarse con medidas reales y acompañarse de error de predicción.

## 5. Encaje en el MSI de referencia

**Equipo:** MSI Thin 15 B12UC.  
**CPU:** Intel Core i7-12650H, AVX2, FMA y AVX-VNNI de 256 bits.  
**RAM:** aproximadamente 14,8 GiB utilizables.  
**GPU:** NVIDIA RTX 3050 Laptop, 4 GB, GA107M, compute capability 8.6 (sm_86).  
**Driver conocido:** 580.196.07; entorno CUDA previamente utilizado con nvcc 13.4.  
**CPU objetivo:** 10 núcleos / 16 hilos lógicos.

### 5.1 CPU

El soporte de AVX2 y AVX-VNNI hace del MSI un banco de pruebas especialmente interesante. Deben compararse AVX2 + FMA, AVX-VNNI, tamaños de tile y acumulación, diferentes estrategias de lectura, número de hilos, prefill y decode por separado.

No asumir que AVX-VNNI gana en todas las formas o tamaños: medir y registrar los umbrales de selección.

### 5.2 GPU

La RTX 3050 sm_86 es Ampere y dispone de 4 GB de VRAM. La compatibilidad CUDA declarada por una versión del proyecto debe comprobarse contra los requisitos exactos de esa revisión, toolkit, driver y dependencias. La compatibilidad de CUDA no prueba automáticamente la de Vulkan.

La limitación principal será la memoria: la posibilidad de ejecutar un modelo mediante RAM/SSD no implica latencia útil. Registrar VRAM, RAM, tráfico de almacenamiento, fallos de caché y tiempos de transferencia.

### 5.3 Restricciones operativas

- Priorizar GitHub para auditoría, documentación y preparación.
- Usar el MSI únicamente para validaciones imprescindibles.
- Evitar benchmarks pesados concurrentes con Chrome y otras aplicaciones.
- Para trabajos largos, preferir procesos desacoplados con PID, log, estado y resultado.
- No ejecutar pruebas amplias antes de identificar los kernels y modelos concretos.

## 6. Transferencia a STRATA

STRATA ya tiene planificación de expertos y uso de GPU, RAM y almacenamiento. No conviene reemplazar el motor por Magnitude ni copiar su arquitectura completa. La transferencia debe centrarse en la capa de selección de realizaciones.

### 6.1 Innovaciones prioritarias

1. **Hardware Capability Model:** representación común de ISA, GPU, memoria, subgrupos, unidades matriciales, controlador y límites.
2. **Kernel Candidate Domain:** varias realizaciones válidas para una operación, sin mantener una implementación manual por cada combinación.
3. **Analytical Cost Model:** estimación de cálculo, memoria, sincronización y transferencias.
4. **Precision-Aware Selection:** elección de formato y precisión por operación/familia de matrices con restricciones de fidelidad.
5. **Persistent Kernel Portfolio:** caché de realizaciones verificadas, vinculadas a hardware, driver, backend y versión del compilador.

### 6.2 Primeras operaciones para prototipar

- GEMM cuantizado.
- Atención.
- GEMM de expertos MoE.

El primer prototipo debería cubrir CPU AVX2/VNNI y la RTX 3050. La extensión a AMD/Intel GPU se hará después de que el modelo de capacidades y el protocolo estén estables.

### 6.3 Arquitectura de selección

Una operación lógica se describe una vez. El compilador genera candidatos legales para los backends disponibles. El evaluador descarta los que incumplen contratos numéricos o recursos; estima los restantes y, cuando sea necesario, utiliza medidas acotadas. La política selecciona una realización por régimen de ejecución.

La selección puede variar por modelo, forma, contexto, batch, prefill/decode y dispositivo.

### 6.4 Lo que no se debe hacer

- No sustituir CUDA por Vulkan universalmente.
- No eliminar HIP ni sus optimizaciones específicas sin evidencia.
- No convertir todos los kernels existentes a código generado de una vez.
- No reemplazar la planificación de expertos de STRATA por la de Magnitude.
- No sacrificar una ventaja especializada medida para obtener abstracción estética.

## 7. Transferencia a llm.asm

llm.asm tiene restricciones distintas: NASM, cero libc, dependencias mínimas y ejecución bare-metal/UEFI. Seismic no debe integrarse como dependencia del runtime.

Transferencias recomendadas:

1. Detección CPUID y despacho entre AVX2 y AVX-VNNI.
2. Generación de variantes NASM durante el build, con dimensiones conocidas.
3. Contratos comunes de operación para mantener equivalencia entre variantes.
4. AVX2 como fallback portable en el ámbito x86 soportado.
5. Validación de paridad numérica, tamaño del binario y rendimiento.

Para Q8_0, estudiar una variante VNNI que use la instrucción vpdpbusd cuando el layout de operandos lo permita. No es una sustitución mecánica de vpmaddubsw + vpmaddwd: hay que respetar signedness, packing, escalas y acumulación.

No introducir Rust, Cranelift ni un JIT complejo en el ejecutable bare-metal como primer paso. Un generador de código en build-time es una vía más coherente con el diseño actual.

## 8. Generalización multiplataforma

La arquitectura conceptual puede extenderse, pero la cobertura real depende de los backends implementados, las capacidades expuestas y la validación por dispositivo.

| Plataforma | Vía potencial | Estado a tratar |
|---|---|---|
| x86-64 | AVX2, AVX-VNNI, AVX-512, AMX | Prioridad; MSI disponible |
| NVIDIA | CUDA/PTX | Prioridad; RTX 3050 disponible |
| AMD GPU | HIP/Vulkan | Validar backend y capacidades por GPU |
| Intel GPU | Vulkan/otros backends | Validar por generación |
| Apple Silicon | Metal | Plataforma distinta; no disponible en MSI |
| ARM CPU | NEON y extensiones matriciales | Futuro |
| RISC-V | RVV y extensiones futuras | Experimental |
| Móviles | CPU/GPU/NPU y límites térmicos | Línea separada; no asumir soporte Seismic |

La portabilidad real requiere abstracciones de memoria, sincronización, ejecución y precisión, además de generación de instrucciones.

## 9. Plan de trabajo

### Fase 1 — Auditoría de código (GitHub primero)

- Fijar commit/tag de Magnitude/Seismic.
- Mapear lenguaje, IR, refinamiento, candidatos, estimadores, selección y backends.
- Localizar implementación CPU AVX2/VNNI y verificar signedness/packing.
- Identificar las rutas CUDA, Metal y Vulkan realmente disponibles.
- Auditar tuning, caché, cold start y dependencias.
- Revisar licencias de código y dependencias antes de copiar o adaptar cualquier componente.
- Documentar cada hallazgo con ruta, símbolo, commit y evidencia.

**Entregable:** matriz de transferencia con impacto, complejidad, licencia y riesgo.

### Fase 2 — Prototipo STRATA

- Definir Hardware Capability Model mínimo.
- Implementar Candidate Domain para GEMM cuantizado.
- Crear modelo de costes inicial y límites de recursos.
- Incorporar atención y MoE sólo después de validar GEMM.
- Mantener kernels actuales como baseline y fallback.

### Fase 3 — Prototipo llm.asm

- Auditar el kernel Q8_0 actual.
- Añadir despacho CPUID AVX2/VNNI.
- Implementar variante VNNI con packing correcto.
- Generar variantes NASM build-time para dimensiones conocidas.
- Validar paridad y tamaño de ejecutable.

### Fase 4 — Validación MSI

Sólo después de las fases anteriores:
- CPU AVX2 frente a AVX-VNNI.
- CUDA RTX 3050; Vulkan sólo si el backend y las extensiones son compatibles.
- Prefill y decode con varios contextos.
- Q4/Q8 y fidelidad.
- Cold start y caché caliente.
- Estimación previa frente a rendimiento medido.
- Memoria RAM/VRAM, temperatura y tráfico SSD.

### Fase 5 — Generalización

Repetir protocolo en GPU AMD/Intel, Apple Silicon y ARM cuando exista hardware y backend verificable. No declarar soporte universal por el mero hecho de compartir una IR.

## 10. Protocolo experimental

Comparaciones justas:
- mismo modelo, pesos, cuantización, tokenizer y prompt;
- mismo contexto, batch, número de peticiones y política de generación;
- estado de caché documentado;
- al menos tres repeticiones intercaladas, reportando mediana y dispersión;
- temperatura, consumo, RAM, VRAM y tráfico de almacenamiento;
- separación entre compilación, primera ejecución y ejecución caliente.

Métricas:
1. Prefill tok/s.
2. Decode tok/s, distinguiendo contexto corto y largo.
3. Tiempo de compilación y cold start.
4. Memoria y transferencias.
5. Error de predicción del modelo de costes.
6. Fidelidad: logits, KL, top-1 y pruebas funcionales.
7. Complejidad: número de kernels, líneas mantenidas, backends y excepciones.

No mezclar resultados de hardware, cuantización o motores distintos en una única comparación.

## 11. Referencias primarias

### Magnitude / Seismic
- Proyecto: https://github.com/magnitudedev/magnitude
- Código Seismic: https://github.com/magnitudedev/magnitude/tree/main/inference/seismic
- Documentación Seismic: https://github.com/magnitudedev/magnitude/tree/main/inference/docs/seismic
- Tuning: https://github.com/magnitudedev/magnitude/blob/main/inference/docs/tuning.md
- Compatibilidad: https://github.com/magnitudedev/magnitude/blob/main/inference/docs/compatibility.md
- Publicación de Tom Greenwald: https://x.com/tomgreenwald/status/2131500301316419622
- Web: https://magnitude.dev

### Herbert / Philippe Anel
- #001 JIT y mediciones: https://philippe-anel.fr/en/blog/2026/10/11/on-descend-1-jit-chiffres/
- #002 Vulkan: https://philippe-anel.fr/en/blog/2026/10/18/on-descend-2-vulkan/
- #003 CUDA: https://philippe-anel.fr/en/blog/2026/10/25/on-descend-3-cuda/
- #004 Metal: https://philippe-anel.fr/en/blog/2026/11/01/on-descend-4-metal/
- #007.1 cuantización/fidelidad: https://philippe-anel.fr/en/blog/2026/11/29/on-descend-7-1-regle-du-jeu/
- #007.2 GPU: https://philippe-anel.fr/en/blog/2026/11/29/on-descend-7-2-cartes-graphiques/
- #007.3 CPU: https://philippe-anel.fr/en/blog/2026/11/29/on-descend-7-3-processeur/
- #008 Qwen4 CPU: https://philippe-anel.fr/en/blog/2026/12/08/on-descend-8-qwen4-cpu/
- Repositorios Herbert: https://github.com/xigh/herbert-jit-bf16 y https://github.com/xigh/herbert-vk-bf16

### Proyectos LEONES
- STRATA: https://github.com/robertosantosx2/Strata
- llm.asm: https://github.com/robertosantosx2/llm.asm
- LEONES: https://github.com/robertosantosx2/LEONES

## 12. Estado de evidencia y cuestiones abiertas

- Las cifras de rendimiento de Herbert son resultados publicados por su autor bajo sus condiciones experimentales; no son predicciones para el MSI.
- Las mejoras de hasta 2× y las reducciones de líneas atribuidas a Magnitude son afirmaciones del equipo hasta su reproducción independiente.
- La compatibilidad debe verificarse contra un commit concreto, requisitos de driver/toolkit y backend; no basta con la arquitectura de GPU.
- La selección por modelo de costes no garantiza un óptimo global ni elimina la necesidad de mediciones.
- El soporte de RISC-V y móviles se considera una dirección futura, no una capacidad acreditada de Seismic.
- Antes de portar código hay que verificar licencias y dependencias de cada componente.

## 13. Criterio de éxito

La investigación se considerará exitosa cuando exista al menos un prototipo que:
1. seleccione automáticamente entre AVX2 y AVX-VNNI en el MSI;
2. mantenga la corrección/fidelidad acordada;
3. iguale o supere el baseline manual en cargas representativas, o demuestre una reducción sustancial de mantenimiento sin pérdida material de rendimiento;
4. registre coste de compilación y error de estimación;
5. pueda extenderse a otra ISA o backend sin duplicar la lógica de la operación.

**Dirección recomendada:** no construir otro motor de inferencia. Construir una capa reutilizable de compilación, evaluación y selección de kernels que pueda beneficiar a STRATA y, de forma más ligera, a llm.asm.
