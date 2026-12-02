# Propuesta de desarrollo: soporte y optimización CPU de Qwen3-8B en llm.asm

**Estado:** propuesta técnica validada contra el código upstream consultado en `alesha-pro/llm.asm:main` el 2026-12-02. No es una implementación ni una promesa de rendimiento.  
**Objetivo:** convertir el soporte existente de formato/exportación Qwen3-8B en soporte end-to-end comprobado del motor Linux x86-64, priorizando Q8_0 + `FAST_Q8=1` + prefill batchado AVX2.  
**Alcance:** CPU-only; AVX2 como baseline, FMA/F16C donde ya se requieren. AVX-VNNI y AVX-512 quedan como optimizaciones separadas, nunca como requisito para la ruta portable AVX2.

## 1. Veredicto ejecutivo

El plan original es técnicamente coherente en su arquitectura general, pero describe como trabajo pendiente varias piezas que ya existen en upstream. La prioridad no debe ser reescribir el exporter, los offsets del LM head, los límites del modelo o el CLI: primero hay que auditar y probar la ruta completa con la geometría real de Qwen3-8B.

**Decisión recomendada: aprobar con cambios.** Mantener el desarrollo incremental, pero dividirlo en:
1. auditoría del estado actual y pruebas de geometría;
2. validación real de exportación y carga Q8_0 untied;
3. forward de un token y paridad numérica;
4. prefill batch32 y decode;
5. benchmark comparativo reproducible;
6. Q4_K/imatrix y tuning de memoria como fase posterior.

## 2. Validación de la arquitectura Qwen3-8B

La configuración propuesta corresponde a la geometría densa Qwen3-8B que se debe comprobar en el `config.json` del checkpoint concreto antes de exportar:

| Campo | Valor esperado |
|---|---:|
| hidden_size / dim | 4096 |
| intermediate_size / hidden_dim | 12288 |
| num_hidden_layers | 36 |
| num_attention_heads | 32 |
| num_key_value_heads | 8 |
| head_dim | 128 |
| vocab_size | 151936 |
| max_position_embeddings | 40960 (Qwen/Qwen3-8B) |
| tie_word_embeddings | false |
| rms_norm_eps | 1e-6 |
| rope_theta | 1e6 |

GQA ratio: 32 / 8 = 4. Las dimensiones derivadas son:
- Q: 32 × 128 = 4096 elementos.
- K: 8 × 128 = 1024 elementos.
- V: 8 × 128 = 1024 elementos.
- QKV concatenado: 6144 elementos por token.
- Gate+Up: 2 × 12288 = 24576 elementos por token.

No debe codificarse el modelo por su etiqueta “8B”: el exporter debe seguir leyendo la configuración y validando todas las dimensiones, y los tests deben fijar esta geometría como fixture explícito. La configuración oficial publicada en Hugging Face confirma estos valores y `max_position_embeddings=40960`, `rope_scaling=null` ([config.json oficial](https://huggingface.co/Qwen/Qwen3-8B/blob/main/config.json)). El exporter, sin embargo, usa por defecto `--max-seq-len 4096`; el contexto nativo no se activa automáticamente: debe fijarse al exportar y luego limitarse con `-c` en runtime, tras validar memoria y KV-cache.

## 3. Hallazgos contra upstream actual

### 3.1 Ya implementado: exporter, shards y lm_head untied

En `scripts/export_weights.py` de upstream:
- `read_config()` ya lee dimensiones, comprueba múltiplos de 32, relación GQA, límites `MAX_K=16384`, `MAX_LAYERS=255` y vocabulario.
- El lector de checkpoints soporta un único safetensors o shards, con index opcional, y cuantiza por bloques de filas.
- El exporter ya reconoce Qwen3-8B con `tie_word_embeddings=false`, valida la existencia y forma de `lm_head.weight`, y lo escribe como matriz Q8_0 separada.
- El offset de la matriz untied se escribe en el header en byte 112; el flag tied queda desactivado.
- El exporter ya calcula las siete proyecciones y el stride uniforme de capa según las dimensiones reales.
- Ya existen `--quant q4_0`, `--quant q4_k`, `--q8-keep`, `--imatrix` y `--embed-quant`. La cabeza untied permanece Q8_0; el embedding Q4 solo está permitido cuando está tied.

Por tanto, no es correcto plantear estos elementos como implementación desde cero. El trabajo es añadir cobertura específica de 8B y demostrar que el artefacto producido carga y ejecuta correctamente.

Código a revisar:
- [Exporter](https://github.com/alesha-pro/llm.asm/blob/main/scripts/export_weights.py)
- [Tests del exporter](https://github.com/alesha-pro/llm.asm/blob/main/scripts/test_export.py)
- [Formato y constantes](https://github.com/alesha-pro/llm.asm/blob/main/shared/constants.inc)

### 3.2 Ya implementado: límites, contexto, LM head y buffers dinámicos

En el motor actual:
- `MODEL_MAX_K=16384` admite K=4096 y K=12288.
- `MODEL_MAX_LAYERS=255` admite 36 capas.
- `MAX_PROMPT_TOKENS=8192` y `MAX_GEN_TOKENS=8192` ya están definidos.
- `CTX_LMHEAD_PTR` ya existe; `model_init` selecciona embedding para modelos tied y el offset 112 para modelos untied.
- `model_check` valida la existencia, alineación y límites de la matriz LM head.
- Los buffers de prefill se dimensionan a partir de `CTX_DIM`, `CTX_Q_DIM`, `CTX_KV_DIM` y `CTX_HIDDEN_DIM`; no son buffers fijos exclusivos de 0.6B.
- `PREFILL_BATCH_MAX=32` ya está definido.
- El CLI Linux ya acepta `-c <ctx_len>`; su default actual es 2048. No hace falta inventar soporte de `-c`.

Archivos:
- [Constantes](https://github.com/alesha-pro/llm.asm/blob/main/shared/constants.inc)
- [Transformer y model_check/model_init](https://github.com/alesha-pro/llm.asm/blob/main/shared/transformer.asm)
- [CLI Linux](https://github.com/alesha-pro/llm.asm/blob/main/01-qwen3-inference/main.asm)
- [Makefile](https://github.com/alesha-pro/llm.asm/blob/main/Makefile)

### 3.3 Ya implementado: kernels Q8 y prefill batch32

El kernel Q8 usa la ruta AVX2 `vpmaddubsw/vpmaddwd` con escalas FP16 convertidas mediante F16C cuando corresponde. El camino batched mantiene slots de activaciones dimensionados por `PREFILL_MAX_K` y procesa hasta 32 tokens.

La función de prefill documenta expresamente sus límites: el batching actual es Q8_0-only; con pesos Q4, FAST_Q8 desactivado, SSE2 y determinadas arquitecturas se usa el camino por token. **No asumir que Q4_K conserva batch32.**

Archivos:
- [Matmul AVX2](https://github.com/alesha-pro/llm.asm/blob/main/shared/matmul.asm)
- [Transformer / prefill](https://github.com/alesha-pro/llm.asm/blob/main/shared/transformer.asm)

### 3.4 Tests existentes: buena base, cobertura insuficiente para certificar 8B

`scripts/test_export.py` ya prueba shards, tied/untied LM head, offsets inválidos y carga opcional del motor, pero el checkpoint sintético usa dimensiones pequeñas. `test_math.asm` cubre K=160 y RMSNorm de 128 elementos; no representa por sí solo la geometría de 8B.

La carencia principal es una prueba de integración reproducible con un checkpoint real Qwen3-8B y una batería de geometría 4096/12288/36/32/8/128. No basta con que el exporter acepte el config: hay que comprobar forward, logits, generación y contexto.

## 4. Correcciones concretas al plan original

| Propuesta original | Veredicto | Ajuste recomendado |
|---|---|---|
| Añadir soporte 8B al exporter | Ya existe en gran parte | Añadir fixture de dimensiones 8B y validar un checkpoint real |
| Implementar lm_head offset 112 | Ya existe | Probar el artefacto real y la paridad de logits con LM head untied |
| Rehacer cálculo de layer_stride | Ya es dinámico | Añadir aserciones de geometría y verificar tamaños/offsets por tensor |
| Aumentar MODEL_MAX_K / LAYERS | No necesario | Mantener 16384 / 255 |
| Subir MAX_PROMPT/MAX_GEN | No necesario para 4K–8K | Mantener 8192; probar límites y memoria |
| Crear CTX_LMHEAD_PTR | Ya existe | Auditar y probar ruta untied |
| Redimensionar buffers QKV/GU | Ya se dimensionan dinámicamente | Comprobar tamaños derivados y guardas |
| Hacer configurable el batch | No prioritario | Mantener batch32 como baseline; medir antes de aumentar |
| Añadir CLI `-c` | Ya existe | Documentar `-c 4096` y `-c 8192` |
| Añadir target `inference-8b` | Opcional, no requisito técnico | Preferir el mismo binario dinámico y un ejemplo de ejecución |
| Afinidad/NUMA | Optimización posterior | No mezclar con la primera validación funcional |
| Huge pages via tmpfs | No asumir aplicabilidad | Separar Linux THP/madvise de huge pages del kernel bare-metal; medir cada modo |
| Q4_K + imatrix | El exporter ya lo ofrece | Fase posterior; cuantización Q4 cambia el camino de ejecución y puede desactivar batch32 |

## 5. Memoria: condición crítica para la plataforma de referencia

Estimación geométrica de Q8_0 con escalas FP16, sin contar tokenizer, alineamientos ni pequeñas estructuras:
- Una matriz de embedding `[151936,4096]`: aproximadamente 661,2 MB.
- La matriz untied LM head tiene tamaño equivalente.
- Pesos Q8_0 de todas las capas y normas: aproximadamente 7,38 GB.
- Total estimado: aproximadamente **8,70 GB decimales (8,11 GiB)**. El tamaño real debe tomarse del exporter y del fichero generado.

KV-cache FP32, suponiendo K y V, 36 capas, 8 KV heads y head_dim 128:
- Contexto 4096: **1,125 GiB**.
- Contexto 8192: **2,25 GiB**.

Esto no incluye activaciones de batch32, logits, tokenizer, runtime, sistema operativo ni otras aplicaciones. En el MSI de 16 GB, Q8_0 + contexto 4096 es el punto inicial razonable, pero se debe vigilar RSS, MemAvailable y swap; 8192 no debe ser el primer objetivo. Un modelo Q8_0 de 8B no cabe en los 4 GB de VRAM de la RTX 3050, por lo que esta propuesta es CPU-only y no debe reservar VRAM.

## 6. Roadmap revisado y criterios de salida

### Sprint 0 — Auditoría reproducible (sin MSI)

1. Fijar SHA del commit upstream y del checkpoint.
2. Obtener el `config.json` real y verificar los valores de la sección 2.
3. Revisar el mapping de nombres de tensor, shards y tokenizer.
4. Calcular el tamaño teórico de cada tensor, strides y offsets, incluyendo LM head.
5. Documentar la ruta exacta Q8_0 y las limitaciones Q4/batched.

**Salida:** tabla de geometría y memoria revisada, sin cambios de código si los tests actuales bastan.

### Sprint 1 — Pruebas de geometría y exporter

1. Añadir un test de configuración 8B que valide dimensiones, GQA y límites.
2. Añadir tests unitarios del cálculo de row stride, layer stride, tamaño esperado y offset untied.
3. Evitar materializar un checkpoint sintético completo de 8B en CI: sería enorme y lento. Usar fixtures pequeños para la lógica de serialización y pruebas de geometría separadas; añadir una prueba de integración optativa con checkpoint real.
4. Ejecutar `make export-check` y `python3 scripts/test_export.py` con el binario.

**Aceptación:** header legible por `model_check`, LM head untied no nulo, aligned, in-bounds; flag tied desactivado; dimensiones y tamaño de archivo coherentes; los tests tied existentes siguen pasando.

### Sprint 2 — Integración Q8_0 en motor Linux

1. Exportar Qwen3-8B BF16 a Q8_0 FP16 scales con la versión upstream fijada.
2. Cargar el modelo con `model_check`; conservar logs y hashes.
3. Ejecutar un forward de un token y comprobar ausencia de errores de memoria.
4. Comparar logits con una referencia que use exactamente los mismos pesos cuantizados y tokenizer.
5. Probar greedy corto, primero 1–8 tokens, después secuencias más largas.

**Aceptación:** carga estable; logits dentro de tolerancias acordadas; no hay corrupción de memoria; LM head untied se usa efectivamente. Comparar contra `FAST_Q8=0` es útil como referencia de kernel, pero no sustituye una referencia independiente PyTorch/llama.cpp.

### Sprint 3 — Prefill batch32 y GQA

1. Probar prompts 128, 512 y 2048 tokens; después 4096.
2. Comparar batch32 con `--no-batch` en el mismo binario, modelo, afinidad, contexto y carga de sistema.
3. Registrar throughput, TTFT, tiempos por prompt, RSS, page faults, swap y temperatura/frecuencia.
4. Comprobar paridad de logits o tokens entre batch y token-wise.
5. Verificar GQA ratio 4 en prefill y decode, incluyendo posiciones KV y causalidad.

**Criterio de rendimiento:** publicar el resultado medido, no exigir de antemano 2.5×. Como referencia empírica independiente, la campaña MSI Qwen3-8B Q8_0 sobre upstream #80 midió 8,6960 vs 4,9674 tok/s de prefill, aproximadamente +75,06 % (1,75×), con 10/10 parejas favorables a batch32; esa campaña no certifica todavía el forward end-to-end del nuevo modelo/commit ni decode.

### Sprint 4 — Decode, contexto y memoria

1. Benchmark de decode con prompt corto y 128/256 tokens generados.
2. Medir TPOT y tokens/s con 1, 2, 4, 8 y el número de hilos adecuado al host.
3. Contextos 4096 y 8192, separados; comprobar KV allocation/reuse y sesiones multi-turn.
4. Comparar contra llama.cpp CPU-only usando la misma cuantización, tokenizer, contexto, afinidad e hilos.
5. Publicar métricas y configuración del host; no extrapolar desde 0.6B.

**Aceptación:** generación estable, KV-cache correcta, sin swap thrashing incontrolado. El objetivo +15 % sobre llama.cpp es una hipótesis de rendimiento, no una condición de aceptación del soporte funcional.

### Sprint 5 — Q4_K, imatrix y optimizaciones

1. Calibrar imatrix específicamente con Qwen3-8B y el dominio de prompts elegido.
2. Evaluar Q4_K y variantes mixtas con `--q8-keep`; mantener embedding y LM head untied en Q8_0 al inicio.
3. Medir calidad (perplexity/logit error/tokens greedy), tamaño, RAM, prefill y decode.
4. Investigar un camino de prefill batchado Q4 solo como desarrollo separado; el camino actual no debe presentarse como batch32 Q4.
5. Probar THP/huge pages, afinidad y prefetch como experimentos independientes, con A/B y misma presión de memoria.

## 7. Benchmark inicial propuesto

| ID | Trabajo | Prompt | Generación | Comparación |
|---|---|---:|---:|---|
| B1 | Prefill corto | 128 / 512 | 1 token | batch32 vs `--no-batch` |
| B2 | Prefill medio | 2048 | 1 token | throughput + TTFT |
| B3 | Prefill largo | 4096 | 1 token | contexto y memoria |
| B4 | Decode | 64 | 128 / 256 | llm.asm vs llama.cpp |
| B5 | Multi-turn | 512 + historial | 64 | KV reuse |
| B6 | Paridad greedy | 34–128 | 64 | logits y tokens frente a referencia |

Para cada ejecución guardar: commit, SHA del modelo, SHA del binario, comando completo, CPU/ISA, governor/frecuencia, afinidad, hilos, contexto, batch, FAST_Q8, cuantización, prefill tok/s, TTFT, decode tok/s, TPOT, RSS, page faults, swap y salida de paridad.

Usar al menos 3 repeticiones como mínimo de smoke benchmark; para claims comparativos importantes, preferir parejas A/B alternadas y suficientes repeticiones. Reportar mediana y dispersión; no mezclar ejecuciones con swap desigual sin señalarlo.

## 8. Criterios de aceptación consolidados

**Funcionales (obligatorios):**
- Qwen3-8B Q8_0 untied exportado y aceptado por `model_check`.
- Forward de un token y generación end-to-end sin fallos.
- Logits contrastados contra referencia independiente con tolerancias explícitas.
- Prefill batch32 y token-wise coherentes; GQA 32/8 correcto.
- Contexto 4096 estable y memoria documentada.
- Sin regresiones en Qwen3-0.6B ni en los tests existentes.

**Rendimiento (objetivos, no promesas):**
- Prefill batch32 mejor que token-wise bajo condiciones emparejadas; registrar speedup medido. 2.5× queda como objetivo aspiracional, no puerta de entrada.
- Comparación decode contra llama.cpp sin prometer +15 % hasta medir.
- 64/64 tokens idénticos en varios prompts es un objetivo fuerte; si no se cumple, analizar logits, cuantización, tokenizer y acumulación antes de concluir fallo.

## 9. Relación con la evidencia existente en LEONES

La campaña MSI de Qwen3-8B Q8_0 sobre el merge upstream #80 ya proporciona evidencia de rendimiento del prefill batch32 frente a token-wise, pero no sustituye las pruebas end-to-end de esta propuesta.

- [Experimento MSI Qwen3-8B batched prefill](https://github.com/robertosantosx2/LEONES/tree/research/qwen3-8b-batched-prefill-20261202/research/experiments/qwen3-8b-batched-prefill-20261202)
- [Auditoría independiente del experimento](https://github.com/robertosantosx2/LEONES/blob/research/qwen3-8b-batched-prefill-20261202/research/experiments/qwen3-8b-batched-prefill-20261202/evidence/msi-20261202/INDEPENDENT-AUDIT-2026-12-02.md)
- [README upstream llm.asm](https://github.com/alesha-pro/llm.asm)
- [Exporter upstream](https://github.com/alesha-pro/llm.asm/blob/main/scripts/export_weights.py)
- [Transformer upstream](https://github.com/alesha-pro/llm.asm/blob/main/shared/transformer.asm)

## 10. Conclusión

La propuesta es viable y encaja con la arquitectura de llm.asm, pero debe reformularse como **certificación e integración end-to-end de Qwen3-8B**, no como una reimplementación de funciones ya presentes. El primer hito es un modelo Q8_0 real, untied, cargado y ejecutado por el motor Linux con logits contrastados. Solo después debe optimizarse decode, memoria y Q4_K.

No se han modificado archivos ni código de upstream `alesha-pro/llm.asm`; este documento es una propuesta de desarrollo en LEONES, pendiente de priorización y de validaciones reales.
