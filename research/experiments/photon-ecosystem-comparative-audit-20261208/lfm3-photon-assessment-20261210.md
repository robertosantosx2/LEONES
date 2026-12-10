# PHOTON ecosystem addendum — LFM3-Photon (2026-12-10)

> **Document status / Estado:** documentary review only / revisión documental. This addendum does not represent an execution, benchmark reproduction, security audit, license clearance, or integration acceptance by LEONES.

## 1. Resumen en español

### Identificación

- **Proyecto:** LFM3-Photon
- **Repositorio:** https://github.com/BlivionIaG/lfm3-photon
- **Checkpoint publicado:** https://huggingface.co/BlivionIaG/LFM3-Omni-2B-PHOTON
- **Modelo base:** `LiquidAI/LFM3-Omni-2B` (2.17B, multimodal).
- **Enfoque declarado:** runtime de caché KV jerárquica PHOTON-KV v5, sin entrenamiento ni modificación de los pesos base.
- **Licencias:** el código del repositorio declara Apache-2.0; el checkpoint y los pesos derivados conservan las condiciones de LFM Open License v1.0. No deben confundirse ambas licencias.

### Arquitectura observada en la documentación

El backbone textual tiene 24 capas: 13 capas de convolución corta, 5 capas de atención de ventana deslizante (SWA, ventana 256) y 6 capas de atención global. La implementación deja intactas las 13 capas convolucionales y las 5 SWA; aplica la caché jerárquica a las 6 capas globales.

La caché descrita combina:

1. **Sink exacto:** primeros 16 tokens en FP16.
2. **Ventana local exacta:** últimos 2.048 tokens en FP16.
3. **Promoción de outliers:** claves de norma alta conservadas como tokens FP16 individuales.
4. **Chunks dinámicos L1:** segmentación por similitud coseno NoPE, centroides FP16, límites AABB centrados UINT8 y corrección de varianza Jensen en 16 bandas.
5. **Archivo fino:** almacenamiento GPU INT4 contiguo, grupo 32, con drill-down adaptativo guiado por agregación de probabilidades GQA.

El prefill largo se procesa por bloques de 8.192 tokens; la atención SWA usa prefill tiled. El proyecto declara `batch_size=1` sin padding para los caminos de prefill verificados.

### Resultados publicados por el autor (no reproducidos por LEONES)

La documentación informa pruebas en una única AMD Radeon PRO V620 (`gfx1030`), FP16, Python 3.12.16, PyTorch 2.12.0+ROCm 7.14.0 y Transformers 5.17.0.

| Contexto | KL vs. modelo base | Coincidencia top-1 | KV global PHOTON / base | Decode PHOTON / base |
|---:|---:|---:|---:|---:|
| 4.096 | 0,0005 | 98,8 % | 38,3 / 48,0 MiB (1,25×) | 22,8 / 25,0 tok/s (0,91×) |
| 16.384 | 0,0050 | 95,3 % | 123,0 / 192,0 MiB (1,56×) | 22,2 / 15,6 tok/s (1,42×) |
| 32.768 | 0,0249 | 93,0 % | 236,3 / 384,0 MiB (1,63×) | 18,5 / 11,4 tok/s (1,62×) |
| 65.536 | 0,0492 | 91,0 % | 463,8 / 768,0 MiB (1,66×) | 14,9 / 6,4 tok/s (2,33×) |
| 128.000 | 0,0086 | 95,3 % | 900,5 / 1.500,0 MiB (1,67×) | 11,6 / 5,2 tok/s (2,24×) |

También se declaran 9/9 recuperaciones NIAH de passkeys a 32K, 64K y 127,5K, paridad multimodal muy alta para prompts de menos de 2.048 tokens y recarga del checkpoint sin claves ausentes o inesperadas.

**Lectura crítica:** las cifras son resultados publicados por el proyecto y no una validación independiente. La compresión de KV global (1,67× a 128K) no equivale a una reducción 1,67× de la VRAM total del proceso. En la tabla del autor, el pico de VRAM a 128K baja de 11.743 a 10.775 MiB. A 4K, el decode PHOTON es más lento que el baseline; la ventaja declarada aparece en contextos más largos. Los valores de KL/top-1 y NIAH tampoco sustituyen a suites downstream como RULER o LongBench.

### Compatibilidad y límites

- **Documentado como compatible:** Hugging Face Transformers mediante `trust_remote_code=True` y clases `auto_map` incluidas en el checkpoint.
- **No compatible out-of-the-box según el autor:** vLLM, SGLang y llama.cpp; requerirían un backend propio de atención/KV.
- **No medido por el proyecto:** NVIDIA CUDA, CPU, Apple Silicon, BF16, batch mayor que 1, conversaciones largas multi-turn y prompts multimodales superiores a 2.048 tokens.
- El checkpoint exige código remoto de Hugging Face; su revisión de seguridad y de la cadena de suministro es requisito previo antes de ejecutarlo.

### Relevancia para LEONES

LFM3-Photon amplía el inventario como implementación práctica de **compresión KV en tiempo de inferencia con pesos congelados**, y como caso multimodal con estado híbrido (convolución, SWA y atención global). Es especialmente útil para estudiar separación por tipo de capa, ventana local exacta, outlier retention, archivo fino residente en GPU y recuperación selectiva.

- **Strata:** referencia para estudiar políticas de caché por tipo de capa y tiers exactos/aproximados; no demuestra que su implementación sea directamente portable ni que sus cifras se reproduzcan en otro hardware.
- **TensorFold / LoopCD-Cortheon:** referencia conceptual para separar estado recurrente/convolucional, ventanas locales y KV global comprimido. No implica compatibilidad directa.
- **LLM.asm:** fuente de ideas algorítmicas (AABB UINT8, outlier promotion, selección GQA y corrección Jensen), no código para portar. Cualquier adaptación debe respetar las reglas de implementación propias de LLM.asm y demostrar exactitud, límites de memoria y rendimiento con pruebas independientes.
- **LEONES:** candidato prioritario para auditoría estática de contratos de caché, formato del checkpoint, reproducibilidad y seguridad de `trust_remote_code`.

### Estado HDAE

- **DISCOVERED:** repositorio y checkpoint públicos identificados.
- **REVIEWED:** README, informe de experimentos, model card y licencia del repositorio inspeccionados documentalmente.
- **CLONED / TESTED / MEASURED:** no acreditados por esta revisión.
- **LICENSE-CLEARED:** no; se ha identificado la separación Apache-2.0 (código) / LFM Open License v1.0 (checkpoint/modelo), pero no se ha realizado dictamen jurídico.
- **INTEGRATION-ACCEPTED:** no.

## 2. English assessment

### Project identity

- **Project:** LFM3-Photon
- **Repository:** https://github.com/BlivionIaG/lfm3-photon
- **Published checkpoint:** https://huggingface.co/BlivionIaG/LFM3-Omni-2B-PHOTON
- **Base model:** `LiquidAI/LFM3-Omni-2B` (2.17B, multimodal).
- **Claimed approach:** zero-training PHOTON-KV v5 hierarchical KV-cache runtime; pretrained base weights remain unchanged.
- **Licensing:** repository code is declared Apache-2.0; the checkpoint and model weights remain subject to the LFM Open License v1.0 terms. These licenses must not be conflated.

### Documented architecture

The 24-layer text backbone consists of 13 short-convolution layers, 5 sliding-window attention (SWA) layers (window 256), and 6 global-attention layers. The implementation leaves the convolution and SWA layers untouched and applies hierarchical KV caching to the six global-attention layers.

The documented cache combines:

1. **Exact sink:** first 16 tokens retained in FP16.
2. **Exact local window:** last 2,048 tokens retained in FP16.
3. **Outlier promotion:** high-norm key tokens retained individually in FP16.
4. **Dynamic L1 chunks:** NoPE cosine segmentation, FP16 centroids, centered UINT8 AABBs, and a 16-band Jensen variance correction.
5. **Fine archive:** contiguous group-32 INT4 GPU storage with adaptive GQA-probability-based drill-down.

Long prefill is chunked into 8,192-token blocks; SWA uses tiled prefill. The author documents the verified prefill paths for unpadded `batch_size=1`.

### Author-reported results (not reproduced by LEONES)

The project reports evaluation on one AMD Radeon PRO V620 (`gfx1030`), FP16, Python 3.12.16, PyTorch 2.12.0+ROCm 7.14.0, and Transformers 5.17.0.

| Context | KL vs. stock | Top-1 match | Global KV PHOTON / stock | Decode PHOTON / stock |
|---:|---:|---:|---:|---:|
| 4,096 | 0.0005 | 98.8% | 38.3 / 48.0 MiB (1.25×) | 22.8 / 25.0 tok/s (0.91×) |
| 16,384 | 0.0050 | 95.3% | 123.0 / 192.0 MiB (1.56×) | 22.2 / 15.6 tok/s (1.42×) |
| 32,768 | 0.0249 | 93.0% | 236.3 / 384.0 MiB (1.63×) | 18.5 / 11.4 tok/s (1.62×) |
| 65,536 | 0.0492 | 91.0% | 463.8 / 768.0 MiB (1.66×) | 14.9 / 6.4 tok/s (2.33×) |
| 128,000 | 0.0086 | 95.3% | 900.5 / 1,500.0 MiB (1.67×) | 11.6 / 5.2 tok/s (2.24×) |

The author also reports 9/9 NIAH passkey retrievals at 32K, 64K, and 127.5K, very close multimodal parity for prompts below 2,048 tokens, and a standalone reload with no missing or unexpected keys.

**Critical interpretation:** these are project-reported results, not independent LEONES measurements. A 1.67× reduction in global KV memory at 128K does not mean a 1.67× reduction in total process VRAM. The author's 128K peak VRAM figures are 10,775 MiB (PHOTON) versus 11,743 MiB (stock). At 4K, PHOTON decode is slower than stock; the reported speed advantage emerges at longer contexts. KL/top-1 and NIAH results do not replace downstream suites such as RULER or LongBench.

### Compatibility and limitations

- **Documented support:** Hugging Face Transformers through `trust_remote_code=True` and checkpoint-bundled `auto_map` classes.
- **Not supported out of the box, according to the author:** vLLM, SGLang, and llama.cpp; each would need a custom attention/KV backend.
- **Not measured by the project:** NVIDIA CUDA, CPU, Apple Silicon, BF16, batch sizes above one, long multi-turn conversations, and multimodal prompts above 2,048 tokens.
- The checkpoint requires Hugging Face remote code. Reviewing that code and its software supply chain is a prerequisite before execution.

### Relevance to LEONES

LFM3-Photon expands the ecosystem inventory with a practical example of **inference-time KV compression while keeping model weights frozen**, including a multimodal hybrid backbone (convolution, SWA, and global attention). It is useful for studying layer-type-aware cache policies, exact local windows, outlier retention, GPU-resident fine archives, and selective retrieval.

- **Strata:** a reference for investigating cache policies by layer type and exact/approximate tiers; it does not establish portability or reproducibility on different hardware.
- **TensorFold / LoopCD-Cortheon:** a conceptual reference for separating recurrent/convolutional state, local windows, and compressed global KV. It does not imply direct compatibility.
- **LLM.asm:** a source of algorithmic ideas (UINT8 AABBs, outlier promotion, GQA drill selection, and Jensen correction), not code to port wholesale. Any adaptation must follow LLM.asm's own implementation rules and independently demonstrate fidelity, memory bounds, and performance.
- **LEONES:** a high-priority candidate for static review of cache contracts, checkpoint format, reproducibility, and the security implications of `trust_remote_code`.

### HDAE status

- **DISCOVERED:** public repository and checkpoint identified.
- **REVIEWED:** README, experiment report, model card, and repository license reviewed as documents.
- **CLONED / TESTED / MEASURED:** not established by this review.
- **LICENSE-CLEARED:** no; Apache-2.0 (code) and LFM Open License v1.0 (checkpoint/model) have been distinguished, but no legal clearance has been performed.
- **INTEGRATION-ACCEPTED:** no.

## 3. Primary sources

- Repository and implementation overview: https://github.com/BlivionIaG/lfm3-photon
- Experiment history and rejected approaches: https://github.com/BlivionIaG/lfm3-photon/blob/main/experiments/REPORT.md
- Published model card and evaluation details: https://github.com/BlivionIaG/lfm3-photon/blob/main/MODEL_CARD.md
- Repository code license: https://github.com/BlivionIaG/lfm3-photon/blob/main/LICENSE
- Published checkpoint: https://huggingface.co/BlivionIaG/LFM3-Omni-2B-PHOTON
- Base model: https://huggingface.co/LiquidAI/LFM3-Omni-2B
- PHOTON paper: https://arxiv.org/abs/2512.20687

**Method note:** all technical metrics in this addendum are transcribed from the project's published documentation. LEONES has not run the code, downloaded the checkpoint, or independently reproduced the measurements.
