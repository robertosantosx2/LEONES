# Qwen3-8B — auditoría inicial y plan de escalado

**Fecha:** 2026-11-30  
**Estado:** fase de auditoría; no se declara soporte ni exportabilidad.  
**Rama de investigación:** `research/llm-asm-qwen8b-2026-11-30`  
**Base de trabajo:** `research/llm-asm-qwen4b-2026-11-26`  
**Baseline que debe preservarse:** Qwen3-0.6B y el trabajo independiente Qwen3-4B.

## 1. Decisión de alcance

El siguiente escalón es el checkpoint oficial `Qwen/Qwen3-8B`, en cuantización Q8_0 y formato ASMBIN. **Todo el proyecto será CPU-only x86-64**: inspección de metadatos, exportación, validación, runtime y benchmarks. No se utilizarán GPU, CUDA ni aceleradores. Se permite SIMD de CPU (AVX2 y AVX-VNNI con detección runtime cuando esté disponible). El primer objetivo de ejecución será Linux x86-64 CPU. UEFI/QEMU se utilizará únicamente como referencia técnica, no como objetivo de ejecución.

No se descargarán los shards de pesos hasta completar el preflight de metadatos, las estimaciones de espacio/memoria y la revisión de las incompatibilidades del formato/runtime.

## 2. Configuración oficial fijada

Fuente: [Qwen/Qwen3-8B/config.json](https://huggingface.co/Qwen/Qwen3-8B/blob/e8bbd8252970581ea5b08b6a5b3e668adaf3161a/config.json)

Revisión de Hugging Face fijada para esta auditoría: `e8bbd8252970581ea5b08b6a5b3e668adaf3161a`.

| Campo | Valor |
|---|---:|
| `architectures` | `Qwen3ForCausalLM` |
| `model_type` | `qwen3` |
| `hidden_size` | 4096 |
| `intermediate_size` | 12288 |
| `num_hidden_layers` | 36 |
| `num_attention_heads` | 32 |
| `num_key_value_heads` | 8 |
| `head_dim` | 128 |
| `vocab_size` | 151936 |
| `max_position_embeddings` | 40960 |
| `rope_theta` | 1000000 |
| `torch_dtype` | `bfloat16` |
| `tie_word_embeddings` | `false` |

El archivo de configuración no declara explícitamente `qk_norm`, pero el preflight de cabeceras verificó los tensores `q_norm` y `k_norm` con sus formas esperadas en las 36 capas; por tanto, el perfil registra `qk_norm=true`. La auditoría de formas Safetensors terminó sin tensores ausentes ni discrepancias.

## 3. Lo que ya existe en upstream

### PR #28 — UEFI high-memory loading for Qwen3-8B

[PR #28](https://github.com/alesha-pro/llm.asm/pull/28) está **abierta y no fusionada**. Su descripción declara:

- loader UEFI x86-64 que carga el modelo en memoria física por encima de 4 GiB;
- división de modelos en fragmentos FAT32 y lectura por bloques;
- handoff de direcciones/tamaños de 64 bits al kernel;
- extensión de ASMBIN para un `lm_head` no ligado;
- carga del Qwen3-8B Q8_0 real, aproximadamente 8.31 GiB, bajo QEMU + OVMF;
- inicialización SMP 4/4 y una prueba de generación aritmética.

La propia PR limita la validación de rendimiento: la inferencia se ejecutó con QEMU TCG y fue muy lenta. Esto no demuestra rendimiento ni viabilidad residente en el MSI.

La implementación añade un offset `off_lm_head` en la cabecera ASMBIN (bytes 112–119), un puntero dedicado en el contexto del runtime y selección entre embeddings y matriz de salida. Es una referencia técnica importante para el contrato de formato, pero no se debe asumir que está integrada en `main`.

### PR #56 — Exportador streaming

[PR #56](https://github.com/alesha-pro/llm.asm/pull/56) está **abierta y no fusionada**. Aporta lectura de checkpoints fragmentados y cuantización por bloques para 0.6B/1.7B/4B. Sin embargo, rechaza expresamente `tie_word_embeddings=false`, que es precisamente la configuración de Qwen3-8B.

### PR #57 — Guard del runtime

[PR #57](https://github.com/alesha-pro/llm.asm/pull/57) está **abierta y no fusionada**. Su guard de carga rechaza modelos con embeddings no ligados. Por tanto, no es suficiente integrar #56 y #57 sin resolver antes el contrato de `lm_head`.

### Conclusión upstream

Hay una implementación UEFI/ASMBIN candidata para 8B en #28, pero el trabajo más reciente de exportador/runtime en #56 y #57 conserva explícitamente la limitación de embeddings ligados. El camino correcto es reconciliar las tres líneas, no declarar que el upstream actual soporta 8B ni duplicar el loader UEFI.

## 4. Estado de las herramientas de LEONES

La rama de investigación ya contiene componentes reutilizables:

- `SafetensorsStreamReader`: inspección de metadatos y lectura por filas/chunks con mmap de solo lectura.
- `q8_stream_quantize.py`: cuantización Q8_0 acotada por bloques.
- `asmbin_stream_writer.py`: escritura transaccional e incremental ASMBIN v1/v2.
- `asmbin_validate.py`, guard NASM y CLI: validación estructural independiente.
- `qwen3_resource_estimate.py`: estimación de pesos, buffers y KV-cache.

Bloqueos concretos identificados en el código existente:

1. La versión anterior del writer rechazaba `tie_word_embeddings=false`; la rama actual ya acepta el booleano explícito y exige el tensor independiente mediante la auditoría de formas.
2. El writer de esta rama añade `lm_head.weight` por chunks acotados después de RMSNorm, sin materializar la matriz completa.
3. El estimador contabiliza por separado embeddings y `lm_head` y calcula el límite inferior del archivo con la matriz independiente.
4. El validador Python y el guard NASM ahora interpretan byte 112 como `off_lm_head`, exigen consistencia con `FLAG_TIED_EMB`, alineación de 64 bytes, colocación canónica, rangos y tamaño final.
5. Se ha preparado un patch Linux que añade `CTX_LMHEAD_PTR` en el espacio libre del contexto y dirige la proyección final de logits a ese puntero.

La implementación sigue provisionalmente el diseño observable de upstream PR #28. No se ha recibido confirmación del mantenedor. La integración y los builds han pasado CI, pero el contrato byte-112 sigue siendo provisional y no debe presentarse como formato upstream confirmado.

## 4.1. Avance GitHub — 2026-11-30

Se ha actualizado `tools/qwen3_resource_estimate.py` para calcular por separado embeddings y `lm_head` cuando el checkpoint no las comparte; los valores explícitos de `tie_word_embeddings` deben ser booleanos y la ausencia del campo conserva el default ligado histórico. Se añadieron pruebas unitarias para el caso ligado, no ligado y una configuración sintética con las dimensiones oficiales de Qwen3-8B.

Estimación estática Q8_0 para Qwen3-8B, con escalas FP16:

| Elemento | Bytes | MiB |
|---|---:|---:|
| Embeddings (`151936 × 4352`) | 661,225,472 | 630.59 |
| `lm_head` independiente (`151936 × 4352`) | 661,225,472 | 630.59 |
| Ambas matrices | 1,322,450,944 | 1,261.19 |

Cada fila de 4096 elementos ocupa 4352 bytes en este layout Q8_0 (4096 bytes de valores y 128 escalas FP16). Por tanto, tratar el modelo como ligado subestimaría el almacenamiento Q8 de matrices de vocabulario en **630.59 MiB**.

El estimador por sí solo no valida tensores reales ni autoriza la exportación. Writer y validadores implementan provisionalmente el offset byte 112; las pruebas sintéticas Python/NASM y los builds pasaron CI (run 46426857579). La validación MSI completada fue metadata-only: no se descargó payload ni se realizó exportación Qwen3-8B.

## 4.2. Preflight remoto Safetensors completado sin descargar pesos

El preflight HTTP Range de la CI pasó para la revisión oficial \`e8bbd8252970581ea5b08b6a5b3e668adaf3161a\` en el workflow run **46411932914** (job **141824788351**, 2026-11-30 11:43 UTC). Resultado:

- **399/399 tensores** inventariados; los 399 son BF16.
- \`shape_audit.checked=true\`, \`missing=[]\`, \`mismatches=[]\`.
- \`model.embed_tokens.weight\` está en el shard 1 y \`lm_head.weight\` independiente en el shard 5.
- \`metadata.total_size\` y suma de payloads: **16,381,470,720 bytes**.
- Solo se descargaron **46,056 bytes de cabeceras Safetensors** y **11,422,654 bytes de \`tokenizer.json\`**. \`weight_payload_bytes_downloaded=0\`.

Hashes del preflight:

| Fichero | SHA-256 |
|---|---|
| \`config.json\` | \`f7c4eadfbbf522470667b797a3c89be2524832d2d599797248dc304fff447c30\` |
| \`model.safetensors.index.json\` | \`f9fdbcb91c23971c13ec5d5f2573d2349e8f61f2f049371ec699281748fdb1bc\` |
| \`tokenizer.json\` | \`aeb13307a71acd8fe81861d94ad54ab689df773318809eed3cbe794b4492dae4\` |

| Shard | Bytes exactos | Tensores | Bytes de cabecera | SHA-256 de cabecera |
|---|---:|---:|---:|---|
| \`model-00001-of-00005.safetensors\` | 3,996,250,744 | 81 | 9,336 | \`ed346f107488641acd6f53d38806d2781333953d011dfe0dc94f428694e30ced\` |
| \`model-00002-of-00005.safetensors\` | 3,993,160,032 | 114 | 13,152 | \`2c44d0fa7849265ae98de8ecb61d2ddb3535b50a9828a26276ab2b90f87972b3\` |
| \`model-00003-of-00005.safetensors\` | 3,959,604,768 | 111 | 12,832 | \`3f86da86dba4b3a4896323c3f1f660682ef93e0ed966e5ce72a23bae056f16a9\` |
| \`model-00004-of-00005.safetensors\` | 3,187,841,392 | 92 | 10,608 | \`f6affbde08a5eca2233a6f23b9a3e3ed60e8d985f04c7e962501589304708b83\` |
| \`model-00005-of-00005.safetensors\` | 1,244,659,840 | 1 | 128 | \`2358f01593ffc5065e2d8ed4d3c0d7edacb36168aca59ac9bba27b226499ede2\` |

Los SHA-256 completos de los cinco shards procedentes de los metadatos Xet también están en el inventario JSON. El tokenizer reporta 151,387 merges, 976,309 bytes de tokens, sección de 9,973,824 bytes y máximo de 12 probes desplazados.

El informe completo está archivado como artefacto \`qwen3-8b-metadata-preflight\` del run 46411932914. El inventario reproducible queda en [\`profiles/qwen3-8b-checkpoint-inventory.json\`](../profiles/qwen3-8b-checkpoint-inventory.json). **El gate A de metadatos y formas está completado.** No se descargó, descomprimió ni ejecutó ningún payload de pesos.

## 4.3. Implementación provisional de writer, validadores y runtime

En esta rama se ha implementado el contrato compatible con la extensión visible en upstream PR #28: cabecera `<4s9I2f4I7Q8s`, `off_lm_head` en byte 112 y bytes 120–127 reservados a cero. Los artefactos ligados mantienen `FLAG_TIED_EMB` y `off_lm_head=0`, por lo que conservan la semántica y el tamaño de cabecera históricos.

- `asmbin_stream_writer.py`: acepta el default ligado histórico si falta `tie_word_embeddings`, rechaza valores explícitos no booleanos y, para `false`, exige `lm_head.weight` y lo cuantiza con el mismo Q8_0 row-split en chunks acotados.
- `asmbin_validate.py`: comprueba flag/offset, alineación, ubicación exacta tras RMSNorm, overflow, rango y tamaño final.
- `asmbin_validate.asm`: replica las comprobaciones estructurales para el CLI NASM.
- `patches/upstream-untied-lm-head-runtime.patch`: selecciona `CTX_EMB_PTR` para tied y `CTX_LMHEAD_PTR` para untied, dentro del contexto existente de 384 bytes.
- Tests sintéticos añadidos para metadata, writer y layout. El workflow de CI aplica ambos patches y ejecuta builds Linux/bare-metal y pruebas Python/native.

La CI base **46412634724** pasó 72 tests y los gates iniciales de metadata, writer y builds. La ampliación nativa untied quedó cerrada después en Actions run **[46426857579](https://github.com/robertosantosx2/LEONES/actions/runs/46426857579)**, commit `3004c5ccbc778989b79fea520624070aed37a606`: el harness NASM acepta un fixture untied y rechaza offset cero, desalineado, alineado no canónico y extensión fuera del archivo. En el mismo run pasaron ambos preflights, paridad del cuantizador, aplicación de patches, exportador transaccional, validación Python/NASM, frontera BPE y builds Linux/bare-metal `FAST_Q8=1/0`. La CI no sustituye inferencia real ni paridad de logits.

La CI de código, validadores y builds está verde (run 46426857579). El mantenedor aún no ha confirmado el contrato. El runner metadata-only del MSI terminó `STATUS=PASS`, `EXIT_CODE=0`, con 0 bytes de payload de pesos; no se ha ejecutado inferencia real ni exportación Qwen3-8B.

## 5. Presupuesto preliminar

La PR #28 informa de un artefacto Qwen3-8B Q8_0 de aproximadamente **8.31 GiB**. Es una cifra de referencia de esa PR, no el tamaño certificado de un artefacto generado por nuestro exportador.

Con el layout Q8_0 actual de LEONES y escalas FP16, el estimador calcula **8,703,561,728 bytes (8.1058 GiB)** para embeddings, `lm_head`, capas y normas. El límite inferior del fichero ASMBIN, excluyendo las cadenas de tokens, es **8,712,559,360 bytes (8.1142 GiB)**. Para contexto 128, pesos más KV-cache, scores de atención y logits suman **8,741,934,592 bytes (8.1416 GiB)**. Son límites inferiores aritméticos sobre la configuración, no un artefacto exportado ni RSS medido; no incluyen activaciones, tokenizer completo, runtime, asignador, SO ni margen.

El MSI dispone de 16 GB de RAM de sistema y 32 GB de swap. La RAM disponible registrada en auditorías anteriores rondaba 7.17 GiB; no debe tratarse como una lectura actual. Todas las decisiones y mediciones de esta campaña serán exclusivamente de CPU y memoria del sistema. GPU/VRAM quedan fuera del alcance.

Con el layout de KV-cache FP32 documentado por el proyecto:

`KV = 2 × layers × context × KV_heads × head_dim × 4 bytes`

| Contexto | KV-cache FP32 estimada |
|---:|---:|
| 128 | 36 MiB |
| 512 | 144 MiB |
| 1024 | 288 MiB |
| 2048 | 576 MiB |
| 4096 | 1.125 GiB |

Estas cifras no incluyen pesos, activaciones, logits, tokenizer, runtime, sistema operativo ni margen de seguridad. El fichero de pesos es mayor que la RAM disponible histórica; por ello, el primer objetivo Linux deberá estudiar carga mmap y presión real de RSS/page cache. No se asumirá que el modelo cabe residente ni que el swap convierte la ejecución en viable.

## 6. Secuencia de trabajo y gates

### Fase A — Preflight sin descargar pesos

- [x] Fijar revisión y SHA-256 de `config.json`.
- [x] Obtener `model.safetensors.index.json` y los headers de todos los shards, sin descargar los cuerpos de pesos.
- [x] Verificar inventario completo, nombres, dtypes, shapes, offsets, tamaños y ausencia de solapamientos.
- [x] Confirmar forma y presencia de `lm_head.weight`, y que no está ligado a `embed_tokens`.
- [x] Confirmar tokenizer, vocabulario, merges y tokens especiales.
- [x] Calcular el tamaño estimado de salida ASMBIN Q8_0 y el presupuesto de memoria/disco.

**Gate A:** no descargar pesos si el inventario no es completo, consistente y reproducible.

### Fase B — Contrato ASMBIN para embeddings no ligados

- [x] Definir compatibilidad retroactiva provisional: `off_lm_head=0` conserva la semántica de modelos ligados.
- [x] Reservar byte 112 como campo u64 para `off_lm_head` y documentar flags/bytes reservados (pendiente de confirmación upstream).
- [x] Extender escritor streaming para exportar `lm_head.weight` por chunks, sin materializar la matriz completa.
- [x] Extender estimador de recursos para contabilizar embeddings y `lm_head` por separado (pruebas sintéticas CI).
- [x] Extender validador Python/NASM: offset alineado, rango, tamaño, overflow y final exacto del archivo.
- [x] Añadir fixtures sintéticos tied/untied y pruebas negativas de offset; native harness PASS en run 46426857579.
- [ ] Preservar paridad byte a byte de Qwen3-0.6B y Qwen3-4B existentes.

**Gate B:** fixtures y regresiones pasan antes de usar pesos reales.

### Fase C — Runtime Linux CPU

- [x] Integrar la selección de matriz de salida en `model_init`/proyección final mediante patch aislado; aplicación y builds Linux CI PASS.
- [ ] Probar modelos tied y untied con inferencia real y salidas deterministas.
- [ ] Ejecutar validación estructural, tokenizer y comparación de logits frente a una referencia independiente.
- [x] Mantener el alcance de ejecución CPU-only Linux; los builds bare-metal de CI son solo una comprobación de compilación del código compartido, no un objetivo de ejecución.

**Gate C:** el motor debe producir logits/generación coherentes, no solo cargar el fichero.

### Fase D — MSI: validación funcional controlada

Solo cuando el contrato upstream esté resuelto y los gates funcionales C estén cerrados:

- [ ] Descargar/exportar con límites de RSS y espacio libre comprobados.
- [ ] Primer smoke CPU con contexto 128 y generación mínima.
- [ ] Registrar RSS, memoria disponible, swap, major faults, tiempo de carga y exit code.
- [ ] Detener si el sistema entra en presión sostenida de memoria o swap.
- [ ] Aumentar contexto de forma gradual solo tras un smoke correcto.

No ejecutar benchmarks de rendimiento hasta que la corrección estructural, tokenización y paridad numérica estén verificadas.

### Fase E — Coordinación upstream (alcance CPU-only)

Usar la PR #28 como referencia de diseño para `lm_head` no ligado y archivos de gran tamaño, pero no programar ejecución GPU, CUDA, UEFI ni bare-metal en este proyecto. Coordinar con upstream los cambios compartidos del contrato ASMBIN.

## 7. Criterio de éxito

Qwen3-8B no se considerará exportable por tener dimensiones compatibles con Q8 ni por existir una PR que lo arranque en QEMU. La promoción requerirá, como mínimo:

- revisión oficial y hashes fijados;
- auditoría completa de todos los shards/tensores;
- exportación ASMBIN reproducible y transaccional;
- validación estructural Python + NASM;
- tokenizer idéntico a la referencia;
- comparación de logits con tolerancias documentadas;
- generación funcional repetible en Linux CPU;
- memoria y contexto medidos en MSI;
- evidencia archivada con SHA-256.

**Estado actual: `planned` con metadata oficial auditada y software/CI sintético validado.** El MSI solo ejecutó preflight metadata-only; no se descargó ni exportó Qwen3-8B. No se afirma compatibilidad ni soporte real.

## Referencias

- [Qwen3-8B config.json, revisión fijada](https://huggingface.co/Qwen/Qwen3-8B/blob/e8bbd8252970581ea5b08b6a5b3e668adaf3161a/config.json)
- [Upstream PR #28 — UEFI high-memory loading](https://github.com/alesha-pro/llm.asm/pull/28)
- [Upstream PR #56 — sharded/streaming exporter](https://github.com/alesha-pro/llm.asm/pull/56)
- [Upstream PR #57 — runtime model guard](https://github.com/alesha-pro/llm.asm/pull/57)
- [LEONES Qwen3 scaling roadmap](ROADMAP_ESCALADO_QWEN3_0.6B_A_32B.md)


## 8. Preparación de regresión tied y campaña MSI (2026-11-30)

Se prepararon tres runners, sin ejecutarlos todavía en el MSI:

1. `tools/run_qwen3_tied_regression_msi.sh`: reexporta el checkpoint Qwen3-4B local, verifica el fingerprint de sus tres shards y exige el mismo SHA-256 histórico del ASMBIN; comprueba que byte 112 y el tail reservado permanecen a cero; aplica ambos patches de runtime y hace un smoke tied de contexto 128/dos tokens. Qwen3-0.6B se reexporta solo si su checkpoint local existe; si no, registra claramente skip o comprobación de artefacto histórico.
2. `tools/run_qwen3_8b_download_export_msi.sh`: descarga la revisión Qwen3-8B fijada, verifica hashes completos de config/índice/tokenizer y cinco shards, valida las cabeceras Safetensors, ejecuta auditoría local y exportación streaming Q8_0 con validador NASM. Exige 32 GiB libres y 4 GiB MemAvailable.
3. `tools/run_qwen3_8b_cpu_smoke_msi.sh`: después de exportación PASS, aplica ambos patches, compila Linux CPU `FAST_Q8=0` y realiza smoke de contexto 128/dos tokens/cuatro hilos; exige 5 GiB MemAvailable y 8 GiB de swap libre.

El runbook de lanzamiento está en [QWEN3_8B_MSI_RUNBOOK_2026-11-30.md](QWEN3_8B_MSI_RUNBOOK_2026-11-30.md). El downloader y el smoke están bloqueados salvo aceptación explícita mediante `ALLOW_PROVISIONAL_LM_HEAD_CONTRACT=1`, porque el contrato byte-112 aún no está confirmado por upstream.

**Estado:** runners preparados y con sintaxis verificada por CI; la regresión tied real y la descarga de pesos siguen pendientes. No declarar aún preservación byte a byte real de Qwen3-4B ni compatibilidad Qwen3-8B.


## 9. Validación real Qwen3-8B en MSI — 2026-11-30

Esta sección **actualiza y sustituye las afirmaciones de las secciones anteriores que indicaban que todavía no se habían descargado/exportado pesos ni ejecutado inferencia**. Los estados históricos describían la situación en el momento de redactarlos.

### Descarga y auditoría local

Se descargó el checkpoint oficial fijado en `e8bbd8252970581ea5b08b6a5b3e668adaf3161a`. Los cinco shards Safetensors pasaron la verificación de tamaño, SHA-256 completo y hash de cabecera. La auditoría local comprobó los 399 tensores BF16 y sus formas: `QWEN3_8B_LOCAL_METADATA_AUDIT=PASS`.

### Exportación real

- Resultado: `QWEN3_8B_EXPORT=PASS`.
- ASMBIN v2: **8,713,535,680 bytes**.
- SHA-256: `7ec60f1784797259fad13e13339f342a9fb84881cc9dd6ac4513b7777d0a5c5f`.
- RSS máximo del exportador: **1,315,864,576 bytes** (≈1.23 GiB).
- Manifest SHA-256: `cc34186ab18de4404fe5afa28644b017f90596de8d30cc526809b2fc283ff391`.
- Tokenizer validado: vocabulario 151,936, 151,387 merges, máximo 12 probes desplazados.

### Inferencia real Linux CPU-only

El runner compiló el runtime NASM con `make inference FAST_Q8=0` y ejecutó el smoke en Linux x86-64, sin GPU ni aceleradores:

| Medida | Resultado |
|---|---:|
| Estado / exit | `PASS` / 0 |
| Contexto / tokens máximos | 128 / 2 |
| Hilos | 4 |
| Salida | `READY`; `GEN_TOKENS:45578` |
| Prefill | 1.00 tok/s (20 tokens, 20,093.70 ms) |
| Decode | 4.28 tok/s (1 token, 233.43 ms) |
| RSS máximo | 7,869,304 KiB |
| Major faults | 28,728 |
| Tiempo total | 20.43 s |

El proceso terminó correctamente. El resumen de ejecución tiene SHA-256 `6eb1c3d8f71394e4080e5c1b0ee6fcce6f240fa76e7dfe356b2f88c7479ae55e`. El informe reproducible completo está en [QWEN3_8B_MSI_CPU_SMOKE_2026-11-30.md](QWEN3_8B_MSI_CPU_SMOKE_2026-11-30.md).

### Interpretación y límites

Queda demostrado el camino experimental de descarga, auditoría, exportación Q8_0 y carga/generación mínima del runtime Linux CPU-only con un LM-head independiente. **No se promueve el perfil a `validated` ni a `supported`**: el contrato `off_lm_head` en byte 112 sigue siendo provisional y no confirmado por upstream. Tampoco se ha completado comparación de logits frente a una implementación de referencia, validación de calidad/repetibilidad, benchmark sostenido ni ejecución bare-metal con módulos por encima de 4 GiB.

La prueba es una smoke funcional mínima y no debe presentarse como demostración de rendimiento general. El perfil Qwen3-8B permanece `planned` hasta cerrar el contrato de formato y los gates numéricos/funcionales definidos en la sección 7.

## 10. Inferencia funcional acotada Qwen3-8B — 2026-11-30

La validación MSI avanzó más allá del smoke de un token descrito en la sección 9. El runner `tools/run_qwen3_8b_cpu_inference_msi.sh` completó una generación acotada de texto en español en Linux x86-64 CPU-only:

- **Estado:** `STATUS=PASS`, `EXIT_CODE=0`; proceso finalizado.
- **LEONES commit ejecutado:** `d8ddabe97a17912d55b244e485f413b6c319ebff`.
- **Upstream commit:** `48feccbfd57cb669440f31ff64958d95bb8b848e`.
- **Modelo:** SHA-256 `7ec60f1784797259fad13e13339f342a9fb84881cc9dd6ac4513b7777d0a5c5f`, sin cambios tras la prueba.
- **Configuración:** contexto 512, máximo 64 tokens, 4 hilos, `FAST_Q8=0`.
- **Generación:** 64 token IDs; prefill 51 tokens en 30,354.73 ms (**1.68 tok/s**); decode 64 tokens en 18,891.93 ms (**3.33 tok/s**).
- **Memoria/tiempo:** RSS máximo 7,891,476 KiB; 69,906 major faults; 49.38 s de tiempo total.
- **Salida:** respuesta en español que empieza describiendo gestión de procesos y memoria. El texto queda truncado durante el segundo punto al alcanzar el límite configurado de 64 tokens; no se interpreta como una respuesta completa.
- **Summary SHA-256:** `9d64cbad8bb379a612c0e371a3f72157aa3e14862575d7bd15aa53bbc5052306`.

El resultado demuestra generación funcional acotada de lenguaje natural a través del runtime experimental con LM-head independiente. No demuestra logits parity frente a una referencia, calidad general ni repetibilidad, benchmark sostenido, compatibilidad del formato con upstream o carga bare-metal por encima de 4 GiB. El contrato `off_lm_head` en byte 112 sigue provisional; el perfil se mantiene `planned`.

Informe y plan reproducibles: [QWEN3_8B_CPU_FUNCTIONAL_INFERENCE_PLAN_2026-11-30.md](QWEN3_8B_CPU_FUNCTIONAL_INFERENCE_PLAN_2026-11-30.md). Informe del smoke inicial: [QWEN3_8B_MSI_CPU_SMOKE_2026-11-30.md](QWEN3_8B_MSI_CPU_SMOKE_2026-11-30.md).