# LEONES — Auditoría comparativa del ecosistema PHOTON y arquitecturas relacionadas

**Fecha:** 2026-12-08  
**Estado:** investigación documental comparativa; no equivale a validación de ejecución ni a aceptación de integración.  
**Ámbito:** diez repositorios clonados en `~/LEONES/`.  
**Método:** GitHub-first, siguiendo HDAE de LEONES.  
**Pregunta:** qué hace cada proyecto, qué fortalezas/debilidades/oportunidades/amenazas presenta y qué activos concretos merece la pena aprovechar en Strata, TensorFold/LoopCD-Cortheon, LLM.asm y el laboratorio de investigación LEONES.

---

## 1. Resumen ejecutivo

Los diez proyectos no son diez implementaciones intercambiables de PHOTON. Cubren capas diferentes:

- **Motores y runtimes de inferencia:** Lux, PHOTON Rebuilt y openphoton.
- **Implementaciones de referencia y validación de PHOTON:** photon-experiment y verify-photon.
- **Conversión y destilación de modelos:** openphoton y OpenPHOTON; PHOTON Rebuilt aporta empaquetado GGUF.
- **Compresión KV para pesos congelados:** Lux, photon-plugin y Photon-unofficial.
- **Arquitectura Transformer recurrente no equivalente a PHOTON:** Recurloop.
- **Kernels de atención Metal/MLX:** mlx-photon.

**Conclusión:** no seleccionar un único ganador. Construir un mapa de componentes y contratos, preservar la separación entre arquitectura, compresión KV, conversión, runtime y kernels, y validar cualquier combinación con un protocolo común de calidad, memoria física y rendimiento.

### Decisiones preliminares

1. **Lux** es la fuente más amplia de ideas para gestión de KV, recuperación dinámica, prefetch y optimización de inferencia.
2. **photon-plugin** es una referencia enfocada en compresión piramidal, adaptadores y restauración selectiva con pesos base congelados.
3. **verify-photon + photon-experiment** deben formar el núcleo metodológico de validación PHOTON.
4. **openphoton** destaca como implementación modular Rust, conversor y servidor OpenAI-compatible.
5. **Photon-unofficial** merece auditoría de código prioritaria por sus técnicas de TurboQuant, sidecar y speculative decoding, pero sus métricas extraordinarias no deben aceptarse sin reproducirlas.
6. **Recurloop** es una línea arquitectónica independiente para investigar recurrencia; Parallel KV no implica reducción automática de memoria.
7. **PHOTON Rebuilt** aporta un flujo GGUF → bundle `.photon` y runtime Shino que merece estudiarse por separado.
8. **OpenPHOTON** es útil como laboratorio de conversión y destilación, no como modelo listo para producción.
9. **mlx-photon** aporta kernels y metodología de verificación, pero su código Metal no es directamente portable a CUDA/NASM.

---

## 2. Alcance, método y límites de evidencia

### 2.1 Qué se hizo

- Se confirmó la clonación de los diez repositorios en el entorno local LEONES, a partir de las salidas de terminal aportadas por el usuario.
- Se revisaron los README de los diez proyectos y documentación seleccionada cuando estaba disponible, incluidos documentos de benchmarks, arquitectura, verificación, roadmap, paper y manifiestos de proyecto.
- Se compararon objetivos, contratos funcionales, componentes, límites publicados y posibles destinos de integración.
- Se separaron las afirmaciones de los autores de las conclusiones de esta auditoría.

### 2.2 Qué no se hizo

- No se ejecutó código, compilación, entrenamiento, inferencia ni benchmark de ninguno de los diez proyectos.
- No se reprodujeron las cifras publicadas ni se midió consumo físico de VRAM/RAM, ancho de banda, TTFT o tokens/s.
- No se realizó todavía una auditoría exhaustiva de todos los archivos fuente, dependencias transitivas, licencias de datasets/modelos o seguridad.
- No se ha aprobado ni implementado integración en Strata, TensorFold, LoopCD/Cortheon o LLM.asm.

Por tanto, este documento es **REVIEWED — documental**, no **TESTED**, **MEASURED** ni **ACCEPTED**. Los resultados de benchmarks citados son declaraciones de los proyectos, salvo que se indique expresamente lo contrario.

### 2.3 Reglas de interpretación

- Reducción de slots KV no equivale a reducción de memoria total del proceso.
- Contexto indexado, contexto recuperable, estado comprimido, tokens activos y KV residente son magnitudes diferentes.
- Tokens/s con speculative decoding, aceptación de propuestas, reutilización de prefijos o cachés no son comparables directamente con decode autoregresivo convencional.
- Un smoke test de arranque/generación no demuestra calidad, rendimiento ni escalabilidad.
- Compatibilidad declarada con una arquitectura/modelo no equivale a ejecución validada con pesos reales.
- Una implementación fiel a una arquitectura no reproduce automáticamente los resultados del paper original.

---

## 3. Inventario de repositorios y evidencia local

Los siguientes commits son los HEAD comunicados por el usuario tras clonar. Los diez repositorios mostraron `main...origin/main` sin modificaciones locales en las comprobaciones aportadas.

| Proyecto | Repositorio | Directorio local | HEAD verificado |
|---|---|---|---|
| Lux | [Altena-Works/Lux](https://github.com/Altena-Works/Lux) | `~/LEONES/Lux` | `797e992c29d85b9091c99a7fd56deac0d1c3a99e` |
| PHOTON Rebuilt | [kiyo2010/Fujitsu-Kozuchi-PHOTON-Rebuilt-Ver](https://github.com/kiyo2010/Fujitsu-Kozuchi-PHOTON-Rebuilt-Ver) | `~/LEONES/Fujitsu-Kozuchi-PHOTON-Rebuilt-Ver` | `8fa8263bdae02f34e769a116f3dbd8101c2b895d` |
| Recurloop | [zgcagi/Recurloop](https://github.com/zgcagi/Recurloop) | `~/LEONES/Recurloop` | `7eeb4d84aa5f359cdac17a3511446d0c3871f0d0` |
| photon-experiment | [Chiytako/photon-experiment](https://github.com/Chiytako/photon-experiment) | `~/LEONES/photon-experiment` | `971d080ac8f8fd6ec1ce27a79db28644a7e3e889` |
| verify-photon | [arumada-5u/verify-photon](https://github.com/arumada-5u/verify-photon) | `~/LEONES/verify-photon` | `fdcd225a98d04b58d7f2802f790c1b44d7c84417` |
| openphoton | [miolini/openphoton](https://github.com/miolini/openphoton) | `~/LEONES/openphoton` | `b55bc05053ff037d3eae54e4b7e40b06d7da21a4` |
| photon-plugin | [kmizu/photon-plugin](https://github.com/kmizu/photon-plugin) | `~/LEONES/photon-plugin` | `e08d8d662fcbfe2752f26154cdc09b44b7290135` |
| OpenPHOTON | [nj-1015/OpenPHOTON](https://github.com/nj-1015/OpenPHOTON) | `~/LEONES/OpenPHOTON` | `30dd1651ff537374c841f1f5f6f902061d14d91c` |
| Photon-unofficial | [adybag14-cyber/Photon-unofficial](https://github.com/adybag14-cyber/Photon-unofficial) | `~/LEONES/Photon-unofficial` | `b7926bfeb0c20c4c5b85d5275c38f97252fd7039` |
| mlx-photon | [davedx/mlx-photon](https://github.com/davedx/mlx-photon) | `~/LEONES/mlx-photon` | `4b01f2379e62a96f8c690c4f7a715ce82438e623` |

**Trazabilidad:** los commits anteriores son evidencia del estado local reportado al clonar el 2026-12-08; no se afirma que sigan siendo los HEAD remotos actuales.

---

## 4. Matriz funcional

Leyenda: **Nativo** = función central implementada; **Parcial** = existe con alcance experimental o limitaciones; **No** = no es objetivo central.

| Proyecto | Arquitectura / función central | Entrenamiento | Conversión | Inferencia | KV / contexto | Verificación |
|---|---|---:|---:|---:|---:|---|
| Lux | PHOTON-R, compresión jerárquica y restauración dinámica sobre Transformer congelado | Parcial: calibración/destilación | Nativo: GGUF/HF | Nativo: CPU/CUDA, integración HF/GGUF | Nativo: compresión, recuperación, k8v4, prefetch | Tests y benchmarks declarados; falta reproducción externa |
| PHOTON Rebuilt | PHOTON HierGen y runtime Shino Engine | Parcial: calibración | Nativo: GGUF → `.photon` | Nativo según build: llama.cpp, CPU/CUDA/Vulkan/Metal | Jerarquía PHOTON | Parcial: smoke/diagnósticos; calidad larga limitada |
| Recurloop | Transformer recurrente con core compartido y feedback | Nativo | No es conversor PHOTON | Nativo: PyTorch; ruta Triton/CUDA | Parallel KV con cachés por pasada | Evaluación/checkpoints publicados |
| photon-experiment | PHOTON de referencia, encoder jerárquico y decoder recursivo | Nativo | No es conversor general | Nativo: HierGen/RecGen | KV jerárquica y RecGen | Tests de causalidad/equivalencia y benchmarks |
| verify-photon | Framework de verificación compatible con Transformers | Nativo, escala grande pendiente | No es conversor general | Nativo: generación/servidor concurrente | Cache multinivel; RecGen | Función principal: protocolo y evaluación |
| openphoton | PHOTON en Rust, autograd, modelo y runtime | Nativo | Nativo: estrategias H1–H4 | Nativo: CLI, servidor OpenAI, Metal | RecGen y KV jerárquica | Tests Rust y benchmarks declarados |
| photon-plugin | Plugin de compresión/restauración con pesos congelados | Calibración de adaptadores | Exportación sidecar/modelo combinado | Nativo: engine/sesiones | Pirámide L2/L3, restauración selectiva y recompute | Needle, multi-turn y benchmarks declarados |
| OpenPHOTON | Conversión de Qwen3-0.6B por destilación jerárquica | Nativo: S1/S2/S3 | Nativo: cirugía de capas/destilación | Parcial: generación RecGen | Reducción estructural KV en configuración probada | Tests de equivalencia/pérdida/huella KV |
| Photon-unofficial | PHOTON académico + sidecar Inkling y motor especulativo | Nativo en Track A; sidecar entrenado/calibrado en Track B | Parcial: adaptación mediante sidecar | Nativo, especializado en CUDA/llama.cpp | KV cuantizada, sidecar, jerarquía y checkpoints | Batería declarada; requiere auditoría independiente |
| mlx-photon | Kernels FlashAttention-2 Metal para MLX | No es entrenador de modelos | No | No es runtime LLM completo | Atención densa y packed varlen; sin compresión jerárquica propia | Oráculo FP64, diferencias finitas, Z3 y benchmarks |

### 4.1 Análisis funcional por proyecto

#### 4.1.1 Lux

Motor/optimizador de inferencia que combina PHOTON-R, compresión jerárquica de KV, restauración dinámica de información, gestión de estado, prefetch y optimizaciones de prefill/decode. Entre los elementos anunciados figuran Semigroup Parent Compaction, Dual-Slot, Zero-Breaker, Dynamic Raw Recovery, Clean-State Co-Refresh, Fast DeltaNet Prefill, CUDAGraph Decode y k8v4.

El proyecto declara soporte para arquitecturas híbridas y modelos como Inkling, MoE, MLA, SWA y GDN; esta compatibilidad debe tratarse como declaración hasta que existan ejecuciones verificadas con pesos reales para cada arquitectura.

El README/benchmarks declara para Qwen3.5-4B BF16 en RTX 5070 Ti 16 GB aproximadamente 3.343 tok/s de prefill a 1M de contexto, 57 tok/s de decode, 9,59 GB de VRAM y 313,2× de compresión de slots KV residentes. También publica resultados de calidad que no mejoran uniformemente: LongBench v2 Std retrocede frente al baseline citado. La compresión de slots no es el tamaño total de memoria del modelo.

Fuentes: [repositorio](https://github.com/Altena-Works/Lux), [benchmarks](https://github.com/Altena-Works/Lux/blob/main/docs/benchmarks.md).

#### 4.1.2 PHOTON Rebuilt

Conversor GGUF → bundle `.photon` y runtime Shino Engine para PHOTON HierGen. El bundle incluye los pesos originales byte a byte, pesos jerárquicos auxiliares y configuración de ejecución. La ejecución se apoya en llama.cpp y el soporte de backends depende del build.

El proyecto se declara experimental. Reconoce conversiones incorrectas para determinados modelos y degradación en tareas de documentos largos. La prueba publicada de Inkling es un smoke/startup-generation check, no un benchmark de rendimiento ni una demostración de calidad.

Fuentes: [repositorio](https://github.com/kiyo2010/Fujitsu-Kozuchi-PHOTON-Rebuilt-Ver), [README](https://github.com/kiyo2010/Fujitsu-Kozuchi-PHOTON-Rebuilt-Ver/blob/main/README.md), [changelog](https://github.com/kiyo2010/Fujitsu-Kozuchi-PHOTON-Rebuilt-Ver/blob/main/CHANGELOG.md).

#### 4.1.3 Recurloop

Arquitectura Transformer recurrente con core compartido y feedback de estados ocultos. Incluye modos de generación con una pasada por token o varias pasadas con cachés independientes (Parallel KV). Estas cachés por pasada pueden aumentar la memoria; recurrencia no significa compresión KV.

Publica checkpoints de 113M, 400M, 766M y 1,3B, y evaluación en diez tareas. El proyecto declara para 1,3B una media de 55,65% frente a 53,60% para Qwen3.5-2B-Base en su configuración. No extrapolar estos resultados a tamaños/modelos/contextos distintos.

Fuentes: [repositorio](https://github.com/zgcagi/Recurloop), [README](https://github.com/zgcagi/Recurloop/blob/main/README.md).

#### 4.1.4 photon-experiment

Implementación de referencia orientada a reproducir la arquitectura del artículo. La v2 documenta correcciones conceptuales de v1: el decoder debe reconstruir recursivamente los niveles inferiores, en vez de utilizar estados reales del encoder como si fueran reconstrucciones. Expone HierGen y RecGen y pruebas de causalidad/equivalencia.

La escala experimental comunicada (modelos pequeños, aproximadamente 44–48M y unos cientos de millones de tokens en el experimento principal) no reproduce el entrenamiento del artículo de 600M–1,2B parámetros y 134B tokens. Es referencia arquitectónica, no reproducción de las cifras originales.

Fuente: [repositorio y README](https://github.com/Chiytako/photon-experiment).

#### 4.1.5 verify-photon

Framework de verificación compatible con Hugging Face Transformers. Aporta contratos de implementación, calendarios de generación, baselines, evaluación PPL/zero-shot, medición TPM, memoria y servidor concurrente. Su función diferencial es crear un protocolo que permita comparar implementaciones de forma más rigurosa.

El proyecto declara que todavía no ha ejecutado el entrenamiento de 134B tokens ni reproducido las métricas headline del artículo. Su valor actual está en el harness y el protocolo, no en reclamar una reproducción completa.

Fuentes: [repositorio](https://github.com/arumada-5u/verify-photon), [diseño del framework](https://github.com/arumada-5u/verify-photon/blob/main/docs/photon_framework_design.md).

#### 4.1.6 openphoton

Implementación Rust modular que abarca autograd, modelo, entrenamiento, conversión, runtime, CLI, servidor OpenAI-compatible y backend Metal. Implementa estrategias H1–H4 para convertir Transformers y rutas de entrenamiento/destilación.

Publica pruebas de modelos pequeños en Apple Silicon y una línea experimental para Qwen4-35B-A3B en Metal. Esas cifras y compatibilidad no se han reproducido en nuestro hardware. La licencia declarada por el proyecto es BSD-4-Clause; revisar el texto y las dependencias antes de incorporar código.

Fuentes: [repositorio](https://github.com/miolini/openphoton), [README](https://github.com/miolini/openphoton/blob/main/README.md), [Cargo workspace](https://github.com/miolini/openphoton/blob/main/Cargo.toml).

#### 4.1.7 photon-plugin

Plugin de compresión/restauración para modelos base congelados, con adaptadores externos. Aporta compresión piramidal, restauración selectiva de bloques relevantes, recompute y gestión multi-turn.

La recuperación dispersa puede funcionar bien en retrieval, pero no necesariamente en síntesis de documentos completos. También puede penalizar prompts cortos por overhead de chunking/routing. Deben medirse por separado reducción de KV, calidad de recuperación y coste adicional.

Fuentes: [repositorio](https://github.com/kmizu/photon-plugin), [README](https://github.com/kmizu/photon-plugin/blob/main/README.md), [roadmap](https://github.com/kmizu/photon-plugin/blob/main/ROADMAP.md).

#### 4.1.8 OpenPHOTON

PoC para convertir Qwen3-0.6B a una jerarquía PHOTON mediante cirugía de capas, chunkers/converters y destilación por etapas (matching de estados ocultos, reconstrucción y KL/logits). Es útil para estudiar un camino de conversión de un Transformer preentrenado.

El propio proyecto documenta una brecha de calidad en generación RecGen y experimentos negativos en el ajuste de pesos. El checkpoint experimental no debe tratarse como modelo de producción.

Fuente: [repositorio y README](https://github.com/nj-1015/OpenPHOTON).

#### 4.1.9 Photon-unofficial

Dos líneas técnicas diferenciadas: (A) PHOTON académico con TurboQuant/Triton; (B) sidecar para Inkling-2-Mini que combina KV cuantizada, verificación de logits, speculative decoding y recuperación de estado.

Sus cifras máximas de tokens/s y contexto dependen de tareas, hardware, cachés, propuestas/aceptaciones especulativas y definición de tokens efectivos. No son comparables directamente con decode autoregresivo convencional. Una afirmación de superar el roofline FP16 físico debe interpretarse, como máximo, como ancho de banda efectivo frente a un baseline de lecturas no comprimidas; la compresión/reuso no supera el ancho de banda físico del dispositivo.

La auditoría posterior debe instrumentar bytes físicos leídos/escritos, tráfico de caché, tokens propuestos/aceptados, latencia end-to-end, calidad y comportamiento en prompts no vistos.

Fuentes: [repositorio](https://github.com/adybag14-cyber/Photon-unofficial), [README](https://github.com/adybag14-cyber/Photon-unofficial/blob/main/README.md), [paper del proyecto](https://github.com/adybag14-cyber/Photon-unofficial/blob/main/paper/PHOTON_Unofficial_Paper.md).

#### 4.1.10 mlx-photon

Kernels FlashAttention-2 para Metal/MLX, forward/backward y packed variable-length. Interesan el aislamiento entre documentos, la gestión de longitudes variables y los kernels backward. El proyecto publica oráculo FP64, pruebas por diferencias finitas, pruebas simbólicas Z3 y benchmarks Apple Silicon.

No es un runtime LLM ni un compresor jerárquico KV. Su código Metal no se traslada directamente a CUDA o NASM, pero la metodología y los algoritmos pueden servir de referencia.

Fuentes: [repositorio](https://github.com/davedx/mlx-photon), [README](https://github.com/davedx/mlx-photon/blob/main/README.md), [verificación](https://github.com/davedx/mlx-photon/blob/main/VERIFICATION.md).

---

## 5. DAFO individual

### 5.1 Lux

| Dimensión | Evaluación |
|---|---|
| **Fortalezas** | Arquitectura integrada; pesos base congelados; KV jerárquica; recuperación dinámica; k8v4; prefetch; gestión de estado; optimizaciones de prefill/decode. |
| **Debilidades** | Complejidad elevada; dependencia de calibración/restauración; stack Python/PyTorch; compatibilidad declarada más amplia que la evidencia publicada con pesos reales; calidad no mejora uniformemente en todas las evaluaciones. |
| **Oportunidades** | Adaptar gestión de KV a Strata; estudiar recuperación dinámica para Inkling/MoE; extraer prefetch, Zero-Breaker y gestión de estado; comparar su diseño con photon-plugin. |
| **Amenazas** | Licencia Noncommercial No-Fee 1.2 según el repositorio; restricciones de uso comercial; regresiones por complejidad; cambios de arquitectura/modelo que rompan contratos. |

**Veredicto:** candidato principal para estudiar algoritmos de gestión de memoria e inferencia. No convertir todo el runtime en dependencia obligatoria.

### 5.2 PHOTON Rebuilt

| Dimensión | Evaluación |
|---|---|
| **Fortalezas** | Flujo GGUF → `.photon`; bundle conserva pesos originales byte a byte; Shino Engine; integración con llama.cpp; varios backends según build. |
| **Debilidades** | Estado experimental; conversión puede fallar; degradación documentada en documentos largos; calidad aún insuficientemente demostrada. |
| **Oportunidades** | Reutilizar ideas de empaquetado; estudiar sidecar/configuración y compatibilidad GGUF; comparar con sidecars de Lux y photon-plugin. |
| **Amenazas** | Licencia Noncommercial No-Fee 1.2 según el repositorio; dependencia de versiones de llama.cpp; falsa sensación de compatibilidad por smoke tests. |

**Veredicto:** aprovechar el formato, conversor y flujo de ejecución como referencia; no aceptar su conversión sin pruebas de calidad.

### 5.3 Recurloop

| Dimensión | Evaluación |
|---|---|
| **Fortalezas** | Core Transformer compartido; feedback recurrente; checkpoints variados; evaluación pública; backend Triton/CUDA. |
| **Debilidades** | Parallel KV mantiene cachés por pasada; no reduce automáticamente memoria; contextos publicados limitados; dependencia de PyTorch/GPU. |
| **Oportunidades** | Investigación de recurrencia para LoopCD/Cortheon; combinar experimentalmente recurrencia y compresión KV; comparar coste por pasada y calidad. |
| **Amenazas** | Más pasadas pueden aumentar latencia y memoria; incompatibilidad con runtimes existentes; licencia no confirmada en esta revisión. |

**Veredicto:** línea de investigación arquitectónica; no es un compresor KV ni un modelo plug-and-play.

### 5.4 photon-experiment

| Dimensión | Evaluación |
|---|---|
| **Fortalezas** | Referencia explícita de la arquitectura; correcciones v1→v2 documentadas; HierGen/RecGen; pruebas de causalidad/equivalencia. |
| **Debilidades** | Escala pequeña frente al paper; no demuestra calidad de modelos PHOTON grandes; no es runtime de producción. |
| **Oportunidades** | Oráculo de arquitectura para comparar Lux/openphoton/PHOTON Rebuilt; extraer tests; reproducir experimentos pequeños. |
| **Amenazas** | Confundir fidelidad arquitectónica con reproducción de resultados; escala insuficiente para validar claims del paper. |

**Veredicto:** referencia técnica de alto valor para detectar errores conceptuales.

### 5.5 verify-photon

| Dimensión | Evaluación |
|---|---|
| **Fortalezas** | Contratos Transformers; baselines; evaluación independiente; calendarios de generación; servidor concurrente; protocolo TPM/memoria. |
| **Debilidades** | Entrenamiento 134B pendiente; métricas headline del paper no reproducidas; diferencias entre cache multinivel y contratos estándar. |
| **Oportunidades** | Harness común para todas las implementaciones; pruebas de calidad/memoria/throughput; evaluación multiusuario reproducible. |
| **Amenazas** | Coste de entrenamiento a escala; diferencias de framework; comparaciones engañosas si no se iguala el calendario de generación. |

**Veredicto:** debe ser la referencia metodológica central del laboratorio PHOTON.

### 5.6 openphoton

| Dimensión | Evaluación |
|---|---|
| **Fortalezas** | Rust modular; conversión H1–H4; entrenamiento; servidor OpenAI-compatible; Metal; tests; licencia BSD-4-Clause declarada. |
| **Debilidades** | Proyecto joven; componentes propios de autograd/runtime; parte de la evidencia usa modelos pequeños; compatibilidad de modelos grandes sin reproducir localmente. |
| **Oportunidades** | Arquitectura modular Rust; conversión; servidor; separación de runtime; referencia para componentes no dependientes de Python. |
| **Amenazas** | Complejidad de mantener motor completo; errores en kernels/autograd; formatos incompatibles; claims de rendimiento sin reproducción. |

**Veredicto:** candidato de alto interés para estudiar una base de runtime modular y tooling de conversión.

### 5.7 photon-plugin

| Dimensión | Evaluación |
|---|---|
| **Fortalezas** | Modelo congelado; adaptadores externos; compresión piramidal; restauración selectiva; recompute; multi-turn. |
| **Debilidades** | Overhead en prompts cortos; calibración; recuperación dispersa puede ser insuficiente para síntesis; dependencias de cuantización/runtime. |
| **Oportunidades** | Selección de bloques; sidecars; restauración selectiva; integración con RAG; comparación directa con Lux. |
| **Amenazas** | Pérdida de información por mala calibración; incompatibilidad con arquitecturas híbridas; transferencia CPU-GPU; confundir slots con memoria total. |

**Veredicto:** uno de los componentes más concretos para investigar KV comprimida con pesos congelados.

### 5.8 OpenPHOTON

| Dimensión | Evaluación |
|---|---|
| **Fortalezas** | Conversión Qwen3-0.6B; cirugía de capas; destilación por etapas; matching de estados; medición de KV; licencia MIT declarada. |
| **Debilidades** | Calidad RecGen insuficiente; checkpoint HF pendiente según README; entrenamiento adicional; modelo experimental. |
| **Oportunidades** | Pipeline de distilación; cirugía de capas; análisis de pérdida; estudiar cómo recuperar fidelidad RecGen. |
| **Amenazas** | Ahorro KV puede quedar invalidado por degradación de calidad; coste de destilación; sobreajuste a modelos pequeños. |

**Veredicto:** laboratorio de conversión/destilación, no modelo desplegable.

### 5.9 Photon-unofficial

| Dimensión | Evaluación |
|---|---|
| **Fortalezas** | TurboQuant/Triton; sidecar; KV cuantizada; verificación de logits; speculative decoding; instrumentación declarada; licencia Apache-2.0 declarada. |
| **Debilidades** | Complejidad; resultados ligados a GPU/modelo/tarea; mezcla de métricas de speculative decoding y decode convencional; claims extraordinarios pendientes de reproducción. |
| **Oportunidades** | Extraer algoritmos de cuantización; verificación de logits; speculative cascade; sidecar; trazabilidad de aceptación y tráfico. |
| **Amenazas** | Roofline mal interpretado; sesgos de benchmark; integración específica llama.cpp; errores sutiles en aceptación/recuperación; degradación de calidad. |

**Veredicto:** prioridad máxima de auditoría de código y medición independiente; no aceptar aún su motor completo ni sus cifras máximas.

### 5.10 mlx-photon

| Dimensión | Evaluación |
|---|---|
| **Fortalezas** | Kernels Metal; packed varlen; forward/backward; oráculo FP64; diferencias finitas; pruebas Z3. |
| **Debilidades** | Dependencia de MLX/Metal; no es runtime LLM; no comprime KV jerárquicamente. |
| **Oportunidades** | Metodología de verificación; diseño packed varlen; técnicas de atención; inspiración para kernels de otros backends. |
| **Amenazas** | Portabilidad limitada; cambios de MLX/Metal; código no trasladable directamente a CUDA/NASM; confundir atención de entrenamiento con decode. |

**Veredicto:** componente auxiliar de kernels y verificación, no prioridad directa de integración en MSI.

---

## 6. Matriz cruzada DAFO × funcionalidad

Leyenda: **Aprovechar** = existe un activo concreto y con utilidad clara; **Adaptar** = requiere cambios de contrato/backend; **Validar** = potencial sin evidencia suficiente; **—** = no hay aportación directa.

| Proyecto | Arquitectura PHOTON | KV comprimida | Conversión/destilación | Runtime/servidor | Kernels/atención | Verificación |
|---|---|---|---|---|---|---|
| Lux | Aprovechar | Aprovechar | Adaptar | Adaptar | Adaptar | Aprovechar |
| PHOTON Rebuilt | Aprovechar | Validar | Aprovechar | Adaptar | Adaptar | Validar |
| Recurloop | Adaptar | Validar | Adaptar | Adaptar | Adaptar | Aprovechar |
| photon-experiment | Aprovechar | Adaptar | — | Validar | Adaptar | Aprovechar |
| verify-photon | Aprovechar | Aprovechar | Adaptar | Aprovechar | Adaptar | Aprovechar |
| openphoton | Aprovechar | Adaptar | Aprovechar | Aprovechar | Adaptar | Aprovechar |
| photon-plugin | Adaptar | Aprovechar | Aprovechar | Aprovechar | Adaptar | Aprovechar |
| OpenPHOTON | Aprovechar | Adaptar | Aprovechar | Validar | — | Aprovechar |
| Photon-unofficial | Aprovechar | Validar | Adaptar | Validar | Aprovechar | Validar |
| mlx-photon | — | Adaptar | — | — | Aprovechar | Aprovechar |

### 6.1 Activo prioritario por repositorio

| Proyecto | Activo que merece extraerse | No incorporar sin más |
|---|---|---|
| Lux | Zero-Breaker, recuperación dinámica, k8v4, prefetch y gestión de estado | Todo el runtime Python como dependencia obligatoria |
| PHOTON Rebuilt | Conversión GGUF, bundle `.photon`, configuración Shino | Conversión automática sin test de calidad |
| Recurloop | Feedback recurrente, shared core y esquema Parallel KV | Suponer que Parallel KV reduce memoria |
| photon-experiment | Decoder recursivo, HierGen/RecGen y tests de causalidad | Extrapolar sus métricas pequeñas a producción |
| verify-photon | Harness, baselines, TPM, evaluación de calidad y pruebas de calendario | Usar tiny tests como reproducción a escala |
| openphoton | Modularidad Rust, H1–H4, servidor y estructura runtime | Claims de modelos grandes sin reproducir |
| photon-plugin | Compresión piramidal, restauración selectiva, adaptadores y recompute | Routing disperso sin validar síntesis global |
| OpenPHOTON | Destilación por etapas, cirugía de capas, hidden-state matching | Checkpoint experimental como modelo productivo |
| Photon-unofficial | TurboQuant, sidecar, verificación de logits y speculative decoding | Cifras máximas como rendimiento garantizado |
| mlx-photon | Packed varlen, diseño de kernels y verificación numérica | Código Metal como sustituto directo de CUDA/NASM |

---

## 7. Destinos de integración en LEONES

### 7.1 Strata — Inkling-2-Mini y modelos MoE/looped

**Prioridad:** alta para investigación de memoria, condicionada a preservar la arquitectura del modelo.

- Lux: gestión de KV, restauración dinámica, k8v4 y prefetch.
- photon-plugin: selección de bloques, recompute y gestión multi-turn.
- Photon-unofficial: investigar sidecar cuantizado y speculative verification.
- PHOTON Rebuilt: estudiar conversión/empaquetado GGUF.

**Objetivo:** reducir presión de memoria sin alterar el comportamiento de expertos, los contratos del modelo ni el flujo recurrente de Inkling.

**No hacer:** incorporar directamente un runtime alternativo completo ni asumir que el contexto anunciado es contexto activo residente.

### 7.2 TensorFold + LoopCD/Cortheon

**Prioridad:** investigación arquitectónica, no integración inmediata.

- Recurloop: estudiar feedback recurrente y Parallel KV.
- Lux: investigar compresión/restauración de KV para atención global.
- openphoton: estudiar modularidad Rust y contratos de servidor.
- verify-photon: establecer protocolos de comparación y calidad.

**Objetivo:** determinar si recurrencia, compresión de KV y verificación de respuestas se combinan sin elevar excesivamente coste por token, latencia o memoria.

**No hacer:** tratar Recurloop como un modelo convencional compatible por defecto o atribuirle las mejoras de Cortheon sin ablaciones.

### 7.3 LLM.asm — backend CPU puro NASM

**Prioridad:** selectiva; solo algoritmos que se puedan expresar y medir en CPU.

- Photon-unofficial: estudiar algoritmos de cuantización y lógica de verificación, no trasladar kernels CUDA directamente.
- photon-plugin/Lux: estudiar selección y restauración de información como algoritmos independientes del backend.
- mlx-photon: aprovechar metodología numérica y diseño packed, no código Metal.
- openphoton: estudiar modularidad y contratos de runtime.

**Invariante:** no sacrificar batched prefill ni el camino AVX-VNNI de 256 bits ya validado. Cualquier optimización debe compararse con el baseline actual en el mismo hardware, modelo, cuantización y configuración.

### 7.4 Laboratorio PHOTON de LEONES

**Prioridad:** máxima como trabajo metodológico.

- photon-experiment: referencia arquitectónica.
- verify-photon: protocolo de validación.
- openphoton: segunda implementación independiente.
- OpenPHOTON: conversión/destilación.
- PHOTON Rebuilt: formato y runtime GGUF.

**Objetivo:** batería común para comparar arquitectura, calidad, KV, memoria física y rendimiento.

---

## 8. Priorización de activos

| Orden | Activo | Fuente | Destino | Riesgo |
|---:|---|---|---|---|
| 1 | Recuperación dinámica y Zero-Breaker | Lux | Strata | Medio-alto |
| 2 | Harness de calidad, TPM y generación | verify-photon | Laboratorio PHOTON | Bajo-medio |
| 3 | Adaptadores, compresión piramidal y recompute | photon-plugin | Strata/investigación | Medio |
| 4 | TurboQuant y sidecar | Photon-unofficial | Strata/CUDA | Alto |
| 5 | Verificación de logits y speculative cascade | Photon-unofficial | Strata | Alto |
| 6 | Recurrencia y feedback | Recurloop | TensorFold/LoopCD | Alto |
| 7 | Conversión H1–H4 y destilación | openphoton | Laboratorio PHOTON | Medio-alto |
| 8 | Decoder recursivo y pruebas de fidelidad | photon-experiment | Laboratorio PHOTON | Bajo-medio |
| 9 | Conversión GGUF y bundle | PHOTON Rebuilt | Strata/llama.cpp | Medio-alto |
| 10 | Kernels packed varlen y verificación formal | mlx-photon | Investigación de kernels | Alto en portabilidad |

---

## 9. Licencias y reutilización

Esta tabla es un cribado inicial basado en la información identificada durante la revisión documental. **No es una auditoría legal completa**. Antes de copiar código, pesos, datasets o dependencias, verificar el archivo LICENSE en el commit exacto, licencias de terceros, avisos de copyright, modelos base y condiciones de distribución.

| Proyecto | Situación observada | Consecuencia |
|---|---|---|
| Lux | Noncommercial No-Fee 1.2 declarada | No asumir uso comercial permitido; requiere permiso/condiciones aplicables |
| PHOTON Rebuilt | Noncommercial No-Fee 1.2 declarada | Uso sujeto a condiciones no comerciales |
| Recurloop | Licencia no confirmada en esta revisión | No copiar ni redistribuir hasta aclararlo |
| photon-experiment | Pendiente de comprobación completa | Revisar antes de incorporar |
| verify-photon | Pendiente de comprobación completa | Revisar antes de incorporar |
| openphoton | BSD-4-Clause declarada | Reutilización sujeta a las condiciones BSD-4-Clause |
| photon-plugin | MIT declarada | Reutilización sujeta a MIT y avisos |
| OpenPHOTON | MIT declarada | Reutilización sujeta a MIT y avisos |
| Photon-unofficial | Apache-2.0 declarada | Reutilización sujeta a Apache-2.0, avisos y patentes |
| mlx-photon | Pendiente de comprobación completa | Revisar antes de incorporar |

---

## 10. Plan de trabajo HDAE

No ejecutar todavía los diez proyectos en MSI. Continuar primero con auditoría GitHub y gates pequeñas.

### Fase 1 — Auditoría profunda de componentes de memoria/inferencia

**Repositorios:** Lux, photon-plugin, Photon-unofficial.

Entregables:
- mapa de módulos y dependencias;
- algoritmos exactos de compresión, selección, recuperación y recompute;
- contratos de sidecar/cache;
- puntos de integración;
- licencias y riesgos;
- matriz de afirmaciones del README frente a código y pruebas.

**Gate:** no recomendar integración si no se puede identificar el código que implementa la función y una prueba que la ejercite.

### Fase 2 — Verificación independiente de PHOTON

**Repositorios:** photon-experiment, verify-photon, openphoton, OpenPHOTON.

Entregables:
- tabla de equivalencia arquitectónica;
- contratos HierGen/RecGen;
- diferencias de calendario;
- pruebas de causalidad y calidad;
- reproducción de resultados pequeños, si es viable.

**Gate:** misma arquitectura, mismo modelo/datos, mismo calendario y baselines comparables.

### Fase 3 — Conversión y empaquetado

**Repositorios:** PHOTON Rebuilt y openphoton.

Entregables:
- formatos y sidecars;
- preservación de pesos;
- flujo de conversión;
- dependencias runtime;
- pruebas de paridad antes/después.

**Gate:** ninguna conversión se considera válida sin paridad de pesos/metadata y evaluación de calidad.

### Fase 4 — Arquitectura recurrente y kernels

**Repositorios:** Recurloop y mlx-photon.

Entregables:
- análisis del coste de recurrencia y Parallel KV;
- mapa de kernels y contratos;
- técnicas de packed varlen;
- separación entre ideas portables y backend específico.

**Gate:** estimación de portabilidad y coste antes de iniciar un port.

### Fase 5 — Especificaciones de integración

**Destinos:** Strata, TensorFold/LoopCD-Cortheon y LLM.asm.

Cada propuesta debe incluir:
- problema concreto;
- activo de origen y commit;
- licencia;
- interfaz y cambios necesarios;
- baseline;
- pruebas de calidad, memoria y latencia;
- recursos requeridos;
- condición de parada y criterio de aceptación.

**Gate:** integración solo tras revisión del diseño y autorización; MSI únicamente para validaciones físicas imprescindibles.

---

## 11. Conclusión y decisión

El mejor aprovechamiento del conjunto es una arquitectura de investigación por capas:

- **Lux** como fuente de algoritmos avanzados de gestión KV y recuperación.
- **photon-plugin** como referencia de compresión piramidal y restauración selectiva.
- **verify-photon + photon-experiment** como controles de fidelidad y calidad.
- **openphoton** como referencia de modularidad Rust, conversión y servidor.
- **Photon-unofficial** como laboratorio de cuantización, sidecars y especulación, sujeto a auditoría rigurosa.
- **Recurloop** como línea independiente de recurrencia.
- **PHOTON Rebuilt** como referencia de conversión GGUF y empaquetado.
- **OpenPHOTON** como laboratorio de destilación y cirugía de capas.
- **mlx-photon** como fuente de kernels y metodología de verificación.

**Decisión recomendada:** iniciar Fase 1 con Lux, photon-plugin y Photon-unofficial, mientras verify-photon se convierte en el protocolo transversal de evaluación. No modificar todavía Strata, TensorFold ni LLM.asm.

**Riesgos transversales que no deben perderse de vista:**
1. slots KV no equivalen a memoria total;
2. contexto anunciado no equivale a contexto activo residente;
3. speculative tokens/s no equivalen a decode autoregresivo;
4. smoke test no equivale a calidad/rendimiento;
5. compatibilidad declarada no equivale a validación con pesos reales;
6. licencia pública no equivale a permiso comercial.

---

## 12. Fuentes primarias

- [Lux](https://github.com/Altena-Works/Lux)
- [PHOTON Rebuilt](https://github.com/kiyo2010/Fujitsu-Kozuchi-PHOTON-Rebuilt-Ver)
- [Recurloop](https://github.com/zgcagi/Recurloop)
- [photon-experiment](https://github.com/Chiytako/photon-experiment)
- [verify-photon](https://github.com/arumada-5u/verify-photon)
- [openphoton](https://github.com/miolini/openphoton)
- [photon-plugin](https://github.com/kmizu/photon-plugin)
- [OpenPHOTON](https://github.com/nj-1015/OpenPHOTON)
- [Photon-unofficial](https://github.com/adybag14-cyber/Photon-unofficial)
- [mlx-photon](https://github.com/davedx/mlx-photon)

## 13. Estado HDAE del documento

- **REVIEWED:** revisión documental comparativa realizada.
- **CLONED:** los diez repositorios clonados, según evidencia de terminal aportada.
- **TESTED:** no ejecutado.
- **MEASURED:** no medido en hardware LEONES.
- **LICENSE-CLEARED:** no; cribado inicial, quedan comprobaciones.
- **INTEGRATION-ACCEPTED:** no.
- **Siguiente checkpoint:** Fase 1, auditoría profunda de Lux, photon-plugin y Photon-unofficial.

---

# AMPLIACIÓN 2026-12-12 — Ecosistema Fujitsu, iniciativas relacionadas y conversaciones comunitarias

**Fecha:** 2026-12-12  
**Estado:** REVIEWED — investigación documental ampliada. No equivale a TESTED, MEASURED, LICENSE-CLEARED ni INTEGRATION-ACCEPTED.  
**Relación con el documento base:** se conserva íntegro el inventario original y se añade el contexto académico e industrial de Fujitsu, proyectos comunitarios adicionales, debates públicos, recursos de Hugging Face y conexiones de investigación con Strata, TensorFold/LoopCD-Cortheon y LLM.asm.

## 14. Resumen ejecutivo de la ampliación

PHOTON debe estudiarse como una parte de un ecosistema de tecnologías, no como un runtime aislado. Las líneas que convergen son:

1. **Representación y acceso contextual:** PHOTON, HierGen/RecGen y arquitecturas de contexto jerárquico.
2. **Compresión y recuperación de KV:** Lux, photon-plugin, photon2/IPC-PHOTON y experimentos con pesos congelados.
3. **Compresión de pesos:** OneCompression, QEP, LPCD, JointQ, DBF/MDBF y AutoBit.
4. **Razonamiento recurrente:** Recurloop y la investigación propia de bucles/LoopCD.
5. **Planificación y ejecución multiagente:** Fujitsu Multi AI Agent Framework (MAAF), Multi LLM Orchestrator y Cortheon.
6. **Evaluación, seguridad y adaptación:** verify-photon, benchmarks de agentes, red-team de RAG y hojas de ruta Kozuchi.
7. **Infraestructura soberana y física:** Kozuchi, Takane, MONAKA, AI Computing Broker, Physical OS y BRAIN.

La hipótesis central para LEONES es que la productividad de tareas completas puede mejorar si se combinan optimizaciones de memoria/contexto, razonamiento recurrente, planificación adaptativa y verificación. Esto no implica que exista ya una integración funcional entre estos proyectos.

### 14.1 Separación obligatoria de conceptos

No confundir:

- PHOTON como arquitectura jerárquica de modelado/generación.
- PHOTON 35B A3B como modelo anunciado por Fujitsu.
- El conversor industrial de Fujitsu como herramienta para transformar modelos existentes.
- PHOTON Rebuilt, openphoton, OpenPHOTON y otros proyectos como implementaciones independientes.
- La compresión de KV con pesos congelados como una familia de técnicas relacionada, pero no necesariamente idéntica al entrenamiento/conversión PHOTON.
- Multi LLM Orchestrator como capa de planificación/selección de modelos, no como una variante de PHOTON.

Cada cifra publicada debe conservar su métrica, hardware, contexto, concurrencia, tasa de aciertos de caché y definición de throughput. No convertir throughput agregado por GPU en una afirmación de aceleración de latencia por petición.

## 15. PHOTON académico e industrial de Fujitsu

### 15.1 Paper y arquitectura

**Referencia académica:** [PHOTON — arXiv:2512.20687](https://arxiv.org/abs/2512.20687), *Hierarchical Autoregressive Modeling for Lightspeed and Memory-Efficient Language Generation*.

El trabajo propone una arquitectura jerárquica para el modelado autoregresivo. La motivación es reducir el coste asociado al procesamiento y acceso a contextos extensos mediante representaciones a distintas resoluciones y generación jerárquica. El trabajo fue presentado como oral en ACL 2026 según las referencias recopiladas en esta auditoría.

La cifra de hasta 475× citada en comunicaciones del ecosistema debe tratarse como un resultado de un escenario específico de throughput/memoria y concurrencia; no es una aceleración universal de decode ni una promesa de 475× en tok/s para una petición individual.

**Conexión con el inventario:** photon-experiment y verify-photon son importantes para separar fidelidad arquitectónica, calendario de generación, calidad y rendimiento. PHOTON Rebuilt y los conversores independientes exploran empaquetado y transformación de modelos, pero no demuestran por sí mismos equivalencia con el paper.

### 15.2 Anuncio industrial del 4 de diciembre de 2026

Fujitsu anunció la industrialización de Fujitsu Kozuchi PHOTON y varias piezas complementarias:

- Conversión de modelos Transformer open-weight existentes a la arquitectura PHOTON.
- Resultados comunicados de hasta **11,4×** para Laguna S 2.1 y **9,3×** para Inkling 2 Small (594B), en condiciones de contexto largo próximas a un millón de tokens y con configuraciones de evaluación específicas.
- El modelo **PHOTON 35B A3B**, entrenado desde cero.
- **Multi LLM Orchestrator**, para selección de modelos y planificación de workflows con varios LLM.
- Inicio de pruebas de concepto con clientes.

Estas cifras son afirmaciones de Fujitsu y deben conservarse como resultados publicados por el proveedor. No han sido reproducidas en hardware LEONES ni verificadas de forma independiente en este documento. Las comparaciones requieren igualar modelo/tarea, hardware, contexto, ratio entrada/salida, concurrencia, cache hit-rate, calidad y métrica de throughput.

**Fuentes:**
- [Comunicado de Fujitsu — 4 diciembre 2026](https://global.fujitsu/en-global/pr/news/2026/12/04-02)
- [Cobertura técnica y explicación del Orchestrator](https://blog-en.fltech.dev/entry/2026/12/09/fujitsu-kozuchi-multi-llm-orchestrator-en)

### 15.3 PHOTON 35B A3B

El modelo anunciado tiene 35B parámetros totales y 3B activos (A3B), según la nomenclatura comunicada. Fujitsu publicó una comparación con Gemma 4 26B A4B: media geométrica de 56,5 % frente a 37,6 %, con mejor resultado declarado en 21 de 26 benchmarks. También se ha comunicado una cifra de throughput de hasta 8,3× en condiciones específicas.

La cobertura y comentarios atribuidos a investigadores de Fujitsu describen el uso de selección de datos, un modelo pequeño como apoyo a esa selección, optimización de Sonic MoE y entrenamiento asistido por agentes. Debe conservarse como explicación pública atribuida, no como receta técnica completamente reproducible ni como prueba independiente de causalidad.

**Conexión con LEONES:** separar la investigación sobre arquitectura PHOTON de la investigación sobre entrenamiento de MoE, selección de datos y calidad de modelos. Sonic MoE y el pipeline de datos pueden constituir líneas de estudio independientes.

## 16. Iniciativas Fujitsu relacionadas

### 16.1 Kozuchi

Kozuchi es la plataforma/portfolio de tecnologías de IA de Fujitsu, no un único modelo. Agrupa modelos generativos, agentes, análisis, RAG/conocimiento empresarial, seguridad e infraestructura.

**Relación:** sería el plano de plataforma donde encajan PHOTON, Takane, MAAF y el Orchestrator. Para LEONES es una referencia de arquitectura de servicios, no una dependencia que deba incorporarse.

### 16.2 Takane y Enterprise AI Factory

Takane es la línea de modelos lingüísticos empresariales de Fujitsu, desarrollada con Cohere y orientada a necesidades empresariales y lingüísticas específicas. La estrategia Enterprise AI Factory aborda adaptación, especialización, despliegue y operación de modelos.

**Relación:** Takane representa la construcción/adaptación del modelo; PHOTON aborda eficiencia de ejecución y contexto. Son capas complementarias, no tecnologías equivalentes.

### 16.3 Multi AI Agent Framework (MAAF)

El framework de agentes múltiples de Fujitsu persigue construir equipos de agentes especializados, incorporar feedback y mejorar workflows a partir de resultados y conocimiento empresarial.

**Relación con Cortheon:** ambos plantean que la unidad de trabajo no sea una única respuesta del LLM, sino una operación compuesta por pasos, herramientas, agentes y comprobaciones. La comparación debe centrarse en contratos de tareas, estado, recuperación, feedback y evaluación; no asumir que sus mecanismos internos son iguales.

### 16.4 Multi LLM Orchestrator

El Orchestrator introduce dos funciones diferenciadas:

- **Worker Selection:** seleccionar el modelo adecuado para cada suboperación según capacidades, coste, latencia, contexto y herramientas.
- **Workflow Planning:** descomponer una tarea en pasos, decidir qué modelo ejecuta cada paso, transmitir los resultados necesarios y paralelizar cuando proceda.

La estrategia descrita como *learning-free* ajusta selección/workflows mediante perfiles y condiciones operativas, sin requerir necesariamente reentrenar un selector.

Fujitsu ha comunicado mejoras en evaluaciones de programación al combinar respuestas de varios modelos (por ejemplo, LiveCodeBench de 90,2 % a 92,2 % en una comparación publicada). Es un resultado atribuido a su evaluación y no debe generalizarse a otras mezclas de modelos o tareas.

**Relación con LEONES:** es la conexión industrial más directa con la planificación de Cortheon y la selección adaptativa de bifurcaciones. Una rama de verificación puede ser asignada a un modelo distinto del que ejecutó la tarea principal. Debe medirse si la mejora de calidad compensa el coste adicional de las llamadas.

### 16.5 Soberanía de IA

La estrategia diferencia soberanía de datos, modelos e infraestructura. La propuesta permite combinar modelos externos con ejecución privada para operaciones y datos sensibles.

Fujitsu ha presentado ejemplos de reducción del volumen de tokens enviados a servicios externos mediante planificación y separación de información.

**Relación:** una arquitectura LEONES podría mantener el contexto privado en el entorno local y enviar a servicios externos únicamente tareas abstraídas o no sensibles. Requiere análisis de amenazas, filtración indirecta, trazabilidad y políticas de datos; no basta con reducir tokens.

### 16.6 OneCompression y compresión de pesos

[Repositorio FujitsuResearch/OneCompression](https://github.com/FujitsuResearch/OneCompression).

OneCompression agrupa investigación y herramientas de compresión de modelos. Entre los conceptos y trabajos asociados figuran:

- **QEP:** propagación/compensación del error de cuantización.
- **LPCD:** marco unificado desde cuantización por capas hasta submódulos.
- **JointQ:** optimización conjunta de escalas y cuantización.
- **DBF/MDBF:** factorización binaria y variantes con múltiples envolventes.
- **AutoBit:** asignación automática de precisión.
- **GPTQ/RTN:** métodos de cuantización post-entrenamiento.
- **LoRA/SFT:** recuperación de calidad o adaptación cuando corresponda.

**Relación:** OneCompression optimiza los pesos; PHOTON optimiza la representación/acceso al contexto; Lux y photon-plugin trabajan sobre gestión de KV. Son ejes potencialmente complementarios, pero la compatibilidad, orden de aplicación y efecto conjunto deben medirse.

### 16.7 Amalgamation AI for Vision

Iniciativa para generar y adaptar workflows de visión a partir de instrucciones y ejemplos limitados, utilizando blueprints y componentes de procesamiento.

**Relación:** comparte con Cortheon la idea de convertir objetivos en pipelines verificables, aunque el dominio sea visión y no inferencia lingüística.

### 16.8 Physical OS, BRAIN y coordinación multi-robot

Fujitsu anunció Physical OS V1.0 y líneas relacionadas con:

- **Brain Intelligence:** ejecución y adaptación de modelos robóticos.
- **World Intelligence:** representación espacial y gemelos digitales.
- **Multi-robot Coordination:** asignación y coordinación de tareas entre robots.
- Seguridad mediante simulación y análisis de comportamientos peligrosos.

Se han comunicado mejoras de rendimiento en movimiento y coordinación en entornos de prueba. Deben citarse como métricas del proveedor, con sus escenarios y condiciones, no como resultados generales de robótica.

**Relación:** amplía la filosofía de planificación y optimización de operaciones completas desde el software al mundo físico. No es una integración LLM inmediata para LEONES.

### 16.9 Hoja de ruta Kozuchi 2.0–6.0

La hoja de ruta estratégica describe una evolución desde modelos ligeros y frameworks de agentes hacia multimodalidad, adaptación colaborativa, planificación estratégica/autocomprobación y autoorganización/meta-learning.

- **Kozuchi 2.0:** modelos especializados ligeros y framework de agentes.
- **Kozuchi 3.0:** fusión multimodal y comprensión de datos empresariales.
- **Kozuchi 4.0:** adaptación a cambios y aprendizaje colaborativo.
- **Kozuchi 5.0:** planificación, generación de hipótesis y autocomprobación.
- **Kozuchi 6.0:** meta-learning, autoevolución y autoorganización.

Estas etiquetas describen una hoja de ruta, no una lista de capacidades ya desplegadas. La relación más interesante para LEONES es Kozuchi 5.0 con bifurcaciones y verificación, y Kozuchi 6.0 con aprendizaje de políticas de ejecución.

### 16.10 Infraestructura, seguridad y redes

Líneas relacionadas identificadas:

- LLM Scanner, guardrails y AI Threat Hunting.
- Secure Inter-Agent Gateway.
- Confidential Computing.
- AI Computing Broker y gestión de recursos.
- FUJITSU-MONAKA, CPU con orientación a eficiencia de IA.
- AI-RAN y All Photonics Network.

**Relación:** AI Computing Broker puede inspirar selección de backend/modelo según coste y capacidad; MONAKA y las redes fotónicas son referencias de infraestructura. No implican compatibilidad directa con el MSI ni con el backend NASM actual.

## 17. Proyectos comunitarios adicionales y debates técnicos

### 17.1 photon2 — IPC-PHOTON

[wrong-nebula/photon2](https://github.com/wrong-nebula/photon2).

Proyecto descrito como implementación clean-room de caché jerárquica/implícita, con compilación de prefijos por zonas, caché radix multinivel, cuantización k8v4, almacenamiento NVMe y restauración exacta bajo demanda.

**Relación:** coincide con la línea de pesos congelados, recuperación dinámica y restauración selectiva. Su licencia declarada debe verificarse en el commit que se pretenda utilizar; no asumir que la etiqueta Apache-2.0 cubre todas las dependencias, modelos o datos.

### 17.2 qwen4-photon-decision

[urawazakun/qwen4-photon-decision](https://github.com/urawazakun/qwen4-photon-decision).

Caso de uso de compresión contextual orientada a decisiones, con ContextChunker guiado por consulta y 384 slots para reglas largas/decisiones binarias según la descripción del proyecto.

**Relación:** puede inspirar gates de Cortheon para validar criterios de aceptación, políticas y restricciones. Es necesario medir precisión, falsos positivos/negativos y robustez ante reglas contradictorias; el número de slots por sí solo no demuestra calidad.

### 17.3 photon-nova

Mencionado en X por @QWEASDQWEA45925 como experimento/conversor que combina ideas de conversión PHOTON y Shino. En la búsqueda recogida no se confirmó un repositorio público verificable.

**Estado:** mención comunitaria pendiente de identificar; no contar como código disponible ni como implementación auditada.

### 17.4 Compresión con pesos congelados sobre Inkling-2-Small

El hilo de @yu_ichi_suzuki describe un experimento sobre Inkling-2-Small de 594B que congela los pesos y añade adaptadores ligeros en capas de atención global, con compresión de KV y restauración dinámica bajo demanda desde GPU/NVMe.

La descripción pública menciona compresión 8:1, contexto largo concurrente y pruebas needle-in-a-haystack, además de una región corta sin degradación por bypass del adaptador.

**Estado:** afirmaciones del autor en X; no reproducidas por LEONES. La descripción de 1M tokens × 3 y la configuración de memoria/hardware deben verificarse directamente en el hilo completo antes de utilizarse como benchmark comparable.

**Relación:** es una línea muy cercana a photon-plugin, Lux y photon2: mantener pesos base congelados y aprender/añadir únicamente mecanismos auxiliares de compresión y recuperación.

### 17.5 Limitaciones estructurales de reimplementaciones personales

El hilo de @rS_alonewolf (8 de diciembre) sostiene que el principal cuello de botella de la reproducción no es escribir el runtime, sino disponer de recursos de entrenamiento suficientes. Compara el coste de entrenamiento descrito en el paper con los resultados de OpenPHOTON sobre Qwen3-0.6B y señala una degradación de PPL de aproximadamente 7× en una PoC, pese a reducir KV.

**Relación:** refuerza las reglas de la sección 2.3 y el veredicto sobre OpenPHOTON: reducción de slots o memoria no sirve si la pérdida de calidad invalida la tarea. Los números citados son los del hilo y requieren contraste con paper, configuración y artefactos.

### 17.6 Licencias y legitimidad de reimplementaciones

El hilo de @kusurichan_ discute la publicación de PHOTON Rebuilt bajo condiciones no comerciales/investigación y diferencia la licencia del código propio de posibles derechos de patentes o de terceros.

**Relación:** complementa la sección 9. La reproducción académica, la licencia del repositorio, los derechos sobre marcas/patentes, los pesos y las dependencias son cuestiones distintas. Una licencia de código no resuelve automáticamente las demás.

### 17.7 Otras referencias comunitarias

- @Naritaasah1: releases y evolución de PHOTON Rebuilt/Shino, incluidos cambios como el flag --header-first.
- @rinder_alpha: optimizaciones/forks de empaquetado MTP mencionados en la comunidad.
- @johndpope y @AgentSparko: referencias comunitarias a photon2 y otros proyectos de caché.
- @QWEASDQWEA45925: mención de photon-nova.
- @sturoxcompany, @choblin29 y @AxelGarciaK: cobertura/comentarios del anuncio de Fujitsu.
- @hazingvoid01 y @Naoki_Kouda: debates sobre licencia, reproducción y filosofía de eficiencia.

Estas referencias se conservan como pistas de investigación social/técnica; no constituyen prueba de código, benchmark ni aval oficial.

## 18. Conversaciones comunitarias en Reddit y evaluación pública

Se identifican tres conversaciones que ayudan a comprender qué preguntas está haciendo la comunidad:

1. **r/LocalLLaMA — PHOTON y gestión jerárquica del contexto:** discusión sobre sustitución de KV densa, pérdida de información, restauración, similitudes conceptuales con estructuras jerárquicas de búsqueda y disponibilidad de implementaciones.
2. **r/LocalLLaMA — PHOTON 35B A3B:** debate sobre la diferencia entre el modelo PHOTON y la arquitectura/conversor, comparabilidad de benchmarks, pesos públicos y reproducibilidad.
3. **r/singularity — aceleración de inferencia:** debate sobre throughput frente a latencia, speculative decoding, reutilización de prefijos, coste de construcción de jerarquías y dependencia de concurrencia.

**Regla de interpretación:** Reddit es evidencia de preguntas, recepción y problemas percibidos por la comunidad, no fuente primaria para validar resultados técnicos. Las afirmaciones de usuarios deben comprobarse contra papers, código, documentación y mediciones.

## 19. Recursos de Hugging Face, Kaggle y Substack

### 19.1 Hugging Face

No se ha identificado en la búsqueda una publicación pública inequívoca de los pesos del PHOTON 35B A3B ni del conversor industrial oficial. Sí se han localizado recursos de Fujitsu relacionados con agentes, conocimiento y evaluación:

- [PHOTON en Hugging Face Papers](https://huggingface.co/papers/2512.20687)
- [agentic-rag-redteam-bench](https://huggingface.co/datasets/Fujitsu/agentic-rag-redteam-bench)
- [FieldWorkArena_Dataset](https://huggingface.co/datasets/Fujitsu/FieldWorkArena_Dataset)
- [FieldWork_Knowledge_Dataset](https://huggingface.co/datasets/Fujitsu/FieldWork_Knowledge_Dataset)
- [ForQA_Knowledge_Dataset](https://huggingface.co/datasets/Fujitsu/ForQA_Knowledge_Dataset)
- [ManufacturingRCA_Knowledge_Dataset](https://huggingface.co/datasets/Fujitsu/ManufacturingRCA_Knowledge_Dataset)
- [Kozuchi Mini SWE Agent — Qwen3.5-27B](https://huggingface.co/datasets/Fujitsu/20260429_kozuchi-mini-swe-agent_qwen3.5-27b)

**Relación:** estos datasets y recursos son útiles para evaluar agentes, RAG, conocimiento empresarial, seguridad y automatización SWE, aunque no sean implementaciones PHOTON. Revisar fichas, licencias, restricciones de acceso y condiciones de uso antes de incorporarlos.

### 19.2 Kaggle

En la búsqueda documental realizada no se identificó un notebook, dataset o benchmark de Kaggle que pudiera vincularse con suficiente confianza a PHOTON o a las iniciativas Fujitsu descritas. Registrar como **sin coincidencia verificable localizada**, no como prueba de inexistencia.

### 19.3 Substack

Se identificaron publicaciones de divulgación/resumen y análisis de contexto industrial:

- ArXivIQ — PHOTON: resumen divulgativo del trabajo académico; usar el paper como fuente primaria. [ArXivIQ en Substack](https://arxiviq.substack.com/)
- The State of Tech — European Edition, 5 December 2026: contexto de eficiencia, coste energético y soberanía tecnológica. [Substack](https://substack.com/)

La presencia en Substack es secundaria y no sustituye las fuentes originales. La URL genérica de una publicación no debe citarse como artículo concreto hasta localizar el permalink exacto.

## 20. Síntesis técnica para LEONES: arquitectura de investigación por capas

| Capa | Tecnologías/proyectos | Función que se estudia |
|---|---|---|
| Pesos | OneCompression, QEP, LPCD, MDBF, AutoBit | Reducir memoria de parámetros y controlar error |
| Contexto | PHOTON, photon-experiment, PHOTON Rebuilt | Representación jerárquica y generación |
| KV y recuperación | Lux, photon-plugin, photon2, Inkling frozen-weight compression | Comprimir, recuperar y restaurar información |
| Recurrencia | Recurloop, LoopCD y bucles LEONES | Refinar estados/respuestas con pasadas adicionales |
| Planificación | Multi LLM Orchestrator, MAAF, Cortheon | Dividir y asignar suboperaciones |
| Verificación | verify-photon, gates y bifurcaciones finales | Medir fidelidad, calidad y cumplimiento |
| Infraestructura | AI Computing Broker, MONAKA, GPU/CPU locales | Asignar recursos según coste y capacidad |
| Seguridad | Guardrails, red-team RAG, gateways | Proteger datos, herramientas y agentes |

### 20.1 Hipótesis de integración

**Hipótesis A — PHOTON + LoopCD + Cortheon:** una representación contextual más eficiente podría reducir el coste de las iteraciones y de las bifurcaciones de verificación. Debe medirse coste total por tarea, no solo tok/s.

**Hipótesis B — PHOTON + Lux/photon2:** jerarquía contextual y recuperación exacta podrían combinarse para reducir memoria residente sin perder detalles relevantes. Primero hay que definir quién es propietario de cada nivel de caché y evitar compresión duplicada.

**Hipótesis C — OneCompression + PHOTON:** compresión de pesos y compresión contextual podrían reducir componentes distintos del footprint. Medir memoria total, calidad, latencia y coste de descompresión/conversión.

**Hipótesis D — MAAF/Orchestrator + Cortheon:** selección de modelos y planificación adaptativa podrían determinar qué agente ejecuta una tarea, qué ramas se abren y qué verificaciones se necesitan. No asumir que más modelos o más ramas siempre mejoran la productividad.

**Hipótesis E — aprendizaje de políticas:** registrar éxito, coste, latencia, errores y necesidad de intervención para ajustar la selección futura de workflows. Mantener separación entre memoria de experiencias y modificación de pesos del modelo.

### 20.2 Métrica de éxito

La métrica principal de LEONES debe seguir siendo productividad de tareas completas (por ejemplo, exits/hora), acompañada de:

- tasa de finalización correcta;
- calidad/aceptación de resultados;
- coste total de tokens y llamadas;
- latencia p50/p95 por tarea;
- tiempo de verificación y retrabajo;
- memoria física pico (RAM/VRAM);
- bytes leídos/escritos y tráfico de caché;
- número de iteraciones/bucles;
- número de bifurcaciones y tasa de ramas útiles;
- tasa de intervención humana.

No declarar una mejora de productividad si aumenta exits/hora a costa de una caída material de corrección o de cumplimiento.

### 20.3 Prioridades actualizadas

1. **Protocolo de evaluación:** verify-photon + tareas LEONES con calidad, memoria física y coste por tarea.
2. **Auditoría de caché/recuperación:** Lux, photon-plugin y photon2.
3. **Fidelidad de arquitectura:** photon-experiment y contraste con PHOTON Rebuilt/openphoton.
4. **Orquestación:** comparar Multi LLM Orchestrator/MAAF como referencias de diseño para Cortheon.
5. **Compresión de pesos:** OneCompression, empezando por los métodos cuyo código y licencia estén claros.
6. **Recurrencia:** Recurloop frente a bucles actuales, con ablaciones de memoria/latencia.
7. **Modelos de decisión:** qwen4-photon-decision como caso de estudio para gates, no como componente aceptado.

Mantener la regla operativa de LEONES: GitHub-first para análisis y documentación; MSI solo para validaciones imprescindibles, pequeñas y con estimación de duración/consulta de resultados.

## 21. Registro de evidencia y limitaciones de esta ampliación

- Los anuncios y cifras de Fujitsu se atribuyen al proveedor.
- Los resultados descritos en hilos de X se atribuyen a sus autores y no se consideran reproducidos.
- Reddit se utiliza para registrar debates y preguntas comunitarias, no como validación.
- Los recursos de Hugging Face se consideran artefactos de datos/evaluación; no equivalen a pesos PHOTON.
- Kaggle: no se encontró una coincidencia verificable en la búsqueda realizada.
- Substack: material secundario; localizar la publicación exacta antes de usarla como soporte de cifras.
- La disponibilidad pública de repositorios no implica permiso comercial ni compatibilidad de licencias.
- No se ejecutó código, no se midió hardware y no se modificaron Strata, TensorFold, LoopCD/Cortheon ni LLM.asm.

---

## 22. Referencias de X.com — publicaciones y conversaciones (añadidas al final)

**Criterio:** se conservan los enlaces directos facilitados/identificados durante la investigación. Los posts son fuentes primarias de las declaraciones de sus autores, pero las métricas y conclusiones técnicas siguen pendientes de reproducción independiente. Cuando se menciona un hilo, revisar respuestas, citas y posts enlazados antes de extraer una conclusión.

### 22.1 Anuncio oficial y cobertura de Fujitsu

- **@fujitsulabs** — publicaciones y cobertura del anuncio de Fujitsu Kozuchi PHOTON del 4 de diciembre de 2026. Seguir el hilo oficial y contrastarlo con el [comunicado de Fujitsu](https://global.fujitsu/en-global/pr/news/2026/12/04-02).
- **@choblin29** — cobertura/comentarios comunitarios del anuncio y de los resultados.
- **@AxelGarciaK** — cobertura/comentarios sobre PHOTON y la iniciativa Fujitsu.
- **@sturoxcompany** — cobertura/comentarios sobre el anuncio industrial.

**Relación con LEONES:** origen de las afirmaciones de conversión, throughput y lanzamiento del Orchestrator. Para cifras, utilizar primero el comunicado/documentación oficial; X sirve para localizar contexto, preguntas y aclaraciones.

### 22.2 PHOTON Rebuilt, Shino y licencia

- **@Naritaasah1** — releases de PHOTON Rebuilt/Shino, incluidas versiones α1.x y cambios de conversión/ejecución como el flag --header-first mencionado el 11 de diciembre.
- **@Naritaasah1** — [anuncio/cambio de licencia a versión 1.3](https://x.com/Naritaasah1/status/2130279250465055023).
- **@rinder_alpha** — menciones a forks y optimizaciones de empaquetado, incluido speedup-mtp-packing.

**Relación con LEONES:** amplía el punto 7 de las decisiones preliminares y la sección de PHOTON Rebuilt. Las releases y smoke tests no demuestran paridad de calidad en long-context. Revisar el texto exacto de la licencia en el commit utilizado.

### 22.3 Limitaciones de reimplementaciones personales

- **@rS_alonewolf, 8 diciembre 2026:** [análisis de coste de entrenamiento y brecha de calidad](https://x.com/rS_alonewolf/status/2130301877241954329).

El hilo argumenta que el cuello de botella de reproducir PHOTON no es solo implementar el runtime, sino disponer de recursos de entrenamiento suficientes. Compara el coste descrito para el paper (modelos de 600M–1.2B, 8×H200 y alrededor de 134B tokens, según el hilo) con resultados de OpenPHOTON sobre Qwen3-0.6B y una degradación de PPL aproximada de 7× en una PoC, pese a reducir KV.

**Relación con LEONES:** refuerza las secciones 2.3, 4.1.8 y 5.8. No confundir reducción de slots KV con mejora útil si la calidad se degrada. Contrastar números y condiciones con paper, repositorio y configuración original.

### 22.4 Debate de legitimidad, licencias y reproducción

- **@kusurichan_** — [debate sobre PHOTON Rebuilt, investigación no comercial y licencias](https://x.com/kusurichan_/status/2130261681356124426).
- **@urawazakun** — intervención/respuesta en el debate sobre proliferación de implementaciones independientes y percepción del proyecto original.
- **@hazingvoid01** — [debate relacionado con licencia del paper y reimplementaciones](https://x.com/hazingvoid01/status/2130297622380581014).
- **@Naoki_Kouda** — [comentario sobre la filosofía de reducción de KV/cómputo](https://x.com/Naoki_Kouda/status/2130310688287637992).

**Relación con LEONES:** complementa la sección 9. Diferenciar licencia del repositorio, licencia de modelos/datasets, patentes, marcas, derechos de terceros y permisos comerciales. Las opiniones de X no sustituyen asesoramiento legal ni el texto de las licencias.

### 22.5 Compresión KV con pesos congelados sobre Inkling-2-Small

- **@yu_ichi_suzuki** — [hilo principal del experimento](https://x.com/yu_ichi_suzuki/status/2129932068402741601).
- **@yu_ichi_suzuki** — [detalle técnico adicional](https://x.com/yu_ichi_suzuki/status/2129932244630520271).

El autor describe un experimento sobre Inkling-2-Small 594B que mantiene congelados los pesos y añade adaptadores ligeros de compresión KV en capas de atención de largo alcance, con restauración dinámica GPU/NVMe. El hilo menciona compresión 8:1, pruebas de contexto largo/concurrencia, needle-in-a-haystack y bypass de adaptador para una región inicial corta.

**Relación con LEONES:** coincide con la línea prioritaria de photon-plugin, Lux y photon2: pesos congelados, sidecars/adaptadores y recuperación exacta bajo demanda. Todas las cifras deben etiquetarse como declaraciones del autor hasta reproducirlas con definición de memoria, hardware, calidad y tráfico físico.

### 22.6 photon2 y referencias comunitarias cruzadas

- **@johndpope** — menciones/enlaces a PHOTON Rebuilt, photon2 y qwen4-photon-decision en conversaciones sobre reimplementaciones.
- **@AgentSparko** — menciones comunitarias a photon2/IPC-PHOTON y caché jerárquica.
- **@johndpope** — respuesta al hilo de @rS_alonewolf con referencias a proyectos alternativos.

**Relación con LEONES:** pistas para seguir la evolución de photon2 y sus comparaciones con Lux y photon-plugin. El repositorio y sus commits son la evidencia primaria de implementación.

### 22.7 qwen4-photon-decision y photon-nova

- **@QWEASDQWEA45925** — [mención de photon-nova](https://x.com/QWEASDQWEA45925/status/2130224414591795246).
- **@urawazakun** — proyecto [qwen4-photon-decision](https://github.com/urawazakun/qwen4-photon-decision), enlazado en respuestas comunitarias sobre compresión contextual para decisiones.

**Relación con LEONES:** qwen4-photon-decision es un caso de estudio para compresión guiada por consulta y gates de decisión. photon-nova queda como mención de X sin repositorio público verificable localizado.

### 22.8 Índice de URLs X citadas

1. https://x.com/rS_alonewolf/status/2130301877241954329
2. https://x.com/kusurichan_/status/2130261681356124426
3. https://x.com/yu_ichi_suzuki/status/2129932068402741601
4. https://x.com/yu_ichi_suzuki/status/2129932244630520271
5. https://x.com/Naritaasah1/status/2130279250465055023
6. https://x.com/QWEASDQWEA45925/status/2130224414591795246
7. https://x.com/hazingvoid01/status/2130297622380581014
8. https://x.com/Naoki_Kouda/status/2130310688287637992

## 23. Estado HDAE tras la ampliación

- **REVIEWED:** sí, ampliación documental.
- **CLONED:** se conserva la evidencia de los diez repositorios del informe original; los proyectos adicionales requieren clonación/verificación si se seleccionan.
- **TESTED:** no.
- **MEASURED:** no.
- **LICENSE-CLEARED:** no; revisión legal y de dependencias pendiente.
- **INTEGRATION-ACCEPTED:** no.
- **Decisión:** conservar el mapa ampliado como guía de investigación; priorizar auditoría de código y protocolo común antes de proponer cambios en Strata, TensorFold/LoopCD-Cortheon o LLM.asm.
