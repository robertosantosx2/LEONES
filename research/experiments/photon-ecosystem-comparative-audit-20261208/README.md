# LEONES — Auditoría comparativa del ecosistema PHOTON y arquitecturas relacionadas

**Fecha:** 2026-12-08 (actualizado 2026-12-08 con actividad X)  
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

**Veredicto:** candidato principal para estudiar algoritmos de gestión de memoria e inferencia. No convertir todo el runtime en dependencia obligatoria todavía.

### 5.2–5.10 (resumen)

Se mantienen las evaluaciones DAFO del documento original para PHOTON Rebuilt, Recurloop, photon-experiment, verify-photon, openphoton, photon-plugin, OpenPHOTON, Photon-unofficial y mlx-photon. Las nuevas señales de X refuerzan especialmente la línea de pesos congelados + adaptadores (Lux / photon-plugin / experimentos de @yu_ichi_suzuki) y la necesidad de protocolos de fidelidad de contenido (verify-photon + crítica de @eiho_tsukuyomi).

---

## 6–10. Secciones de análisis detallado, riesgos y protocolos

(Se conservan las secciones originales de análisis por capas, riesgos de integración, protocolos de evaluación y recomendaciones de Fase 1.)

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

---

## 14. Actividad comunitaria reciente en X (dic 2026) y perfiles activos

Actualización documental a partir de hilos públicos en X (7–8 dic 2026) y búsquedas relacionadas. Estas aportaciones son experimentales y no validadas en el entorno LEONES; se registran como señales de dirección y posibles activos a auditar.

### Perfiles activos y aportaciones

| Perfil | Aportación principal | Enlaces clave |
|---|---|---|
| **@Naritaasah1 (Shino)** | Autor de **PHOTON Rebuilt** (α experimental). Conversor GGUF → `.photon` + Shino Engine (llama.cpp). Licencia no-comercial, permiso de Fujitsu AI Lab (Yuma Ichikawa). Actualizaciones de multi-GPU/CUDA, licencia 1.3 y benchmarks propios que muestran degradación en long-context reading. | [Repo](https://github.com/kiyo2010/Fujitsu-Kozuchi-PHOTON-Rebuilt-Ver) · [Anuncio](https://x.com/Naritaasah1/status/2129794870185459919) |
| **@yu_ichi_suzuki** | Implementación propia estilo PHOTON sobre **Inkling-2-Small 594B congelado** (4× DGX-Spark / 200GbE). Solo comprime las 8 capas de atención de largo alcance con adaptadores ligeros destilados; resto del modelo intacto. Logra 1M tokens × 3 paralelo en 128 GB × 4, caché 30K ≈ 0.3 GB/nodo, latencias de re-hit 0.21–2.8 s y 5/5 needle en 32K–256K. Prioriza no-degradación en zona < 9 216 tokens. | [Hilo detallado](https://x.com/yu_ichi_suzuki/status/2129932068402741601) |
| **@eiho_tsukuyomi** | Auditoría independiente de PHOTON Rebuilt vs paper. Con Qwen2.5-0.5B (CPU) demostró que los vectores de resumen no transfieren contenido útil cuando el modelo generador está congelado (todas las condiciones de “corrección” fallan igual). Propone: (1) documentar limitaciones, (2) entrenar solo el encoder/summarizer (estilo ICAE), (3) LoRA en generador si hace falta. Aportó scripts de reproducción e Issue al autor. | [Hilo + análisis](https://x.com/eiho_tsukuyomi/status/2129924696108110016) |
| **@umeboshiai** | Experimentos de integración de ideas PHOTON en **Strata** (Neon + Grok). Reporta ~2× velocidad en Qwen4 tras iteraciones de modificación. | [Post](https://x.com/umeboshiai/status/2130107622405890542) |
| **@johndpope** | Agregación de repos relacionados y issues (photon2, qwen4-photon-decision). | [Enlaces](https://x.com/johndpope/status/2130372836762308701) |
| **@rS_alonewolf** | Análisis de costes de entrenamiento full-scratch vs conversión; señala la brecha de recursos entre Fujitsu (594B) y reproducciones personales (0.6B con degradación de PPL). | [Hilo](https://x.com/rS_alonewolf/status/2130301877241954329) |

### Repositorios y artículos adicionales detectados

| Recurso | Utilidad | Enlace |
|---|---|---|
| **Paper oficial PHOTON** | Arquitectura jerárquica (bottom-up encoder + top-down decoders + recursive generation). Hasta ~10³× throughput/memoria en tareas multi-query/long-context. ACL 2026 / arXiv. | [arXiv:2512.20687](https://arxiv.org/abs/2512.20687) · [ACL](https://aclanthology.org/2026.acl-long.1778/) |
| **Fujitsu official announcement** | Conversión de modelos open-weight (Laguna S 2.1 11.4×, Inkling-2-Small 9.3×) + modelo full-scratch 35B A3B. | [Fujitsu Global](https://global.fujitsu/en-global/technology/research/article/topics/202606-photon-architecture) |
| **PHOTON Rebuilt** | Conversor + runtime experimental (ya inventariado). | [GitHub](https://github.com/kiyo2010/Fujitsu-Kozuchi-PHOTON-Rebuilt-Ver) |
| **OpenPHOTON** | Destilación staged de Qwen3-0.6B (ya inventariado). | [GitHub](https://github.com/nj-1015/OpenPHOTON) |
| **photon2 / qwen4-photon-decision** | Experimentos comunitarios adicionales (menciones en X; estado experimental / issues abiertos). | [photon2](https://github.com/wrong-nebula/photon2) · [qwen4-photon-decision](https://github.com/urawazakun/qwen4-photon-decision) |

**Nota metodológica:** las cifras de velocidad y “needle accuracy” de los hilos de X son declaraciones de los autores bajo hardware específico. No se han reproducido aquí. El patrón más relevante para LEONES es la **línea de pesos congelados + adaptadores ligeros de compresión KV** (@yu_ichi_suzuki) y la **crítica de transferencia de contenido** en conversiones post-hoc (@eiho_tsukuyomi).

---

## 13. Estado HDAE del documento

- **REVIEWED:** revisión documental comparativa realizada.
- **CLONED:** los diez repositorios clonados, según evidencia de terminal aportada.
- **TESTED:** no ejecutado.
- **MEASURED:** no medido en hardware LEONES.
- **LICENSE-CLEARED:** no; cribado inicial, quedan comprobaciones.
- **INTEGRATION-ACCEPTED:** no.
- **Siguiente checkpoint:** Fase 1, auditoría profunda de Lux, photon-plugin y Photon-unofficial.
