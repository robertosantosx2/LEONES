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
