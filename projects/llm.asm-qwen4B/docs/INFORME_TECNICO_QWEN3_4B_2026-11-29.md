# llm.asm — Informe técnico de Qwen3-4B y escalado Qwen3

**Fecha de corte:** 2026-11-29\
**Repositorio de investigación:** `robertosantosx2/LEONES`\
**Repositorio upstream objetivo:** `alesha-pro/llm.asm`\
**Rama de trabajo:** `research/llm-asm-qwen4b-2026-11-26`\
**Commit de documentación de referencia:** `e1085e2a`\
**Snapshot upstream de referencia usado en la investigación:**\
`48feccbfd57cb669440f31ff64958d95bb8b848e`

> Este informe registra el estado técnico alcanzado hasta la fecha de corte. Distingue expresamente entre auditoría, compilación, exportación, validación estructural e inferencia. Una fase superada no implica que las siguientes estén demostradas.

## 1. Resumen ejecutivo

El objetivo es ampliar `llm.asm` para admitir progresivamente modelos Qwen3 mayores que el Qwen3-0.6B original, preservando la funcionalidad existente y preparando una contribución que pueda integrarse en el repositorio upstream.

El trabajo se ha desarrollado primero en LEONES, en una rama de investigación separada. No se pretende trasladar toda esa rama al upstream: la intención es preparar una o varias contribuciones pequeñas, revisables y basadas en el `main` upstream vigente cuando se prepare el PR.

### Estado demostrado a la fecha de corte

| Área | Estado | Evidencia / alcance |
|---|---|---|
| Qwen3-0.6B original | Validado | Exportación ASMBIN y regresión funcional conservada |
| Guard ASMBIN Python/NASM | Validado | Fixtures, límites BPE, harness y CLI |
| Integración aislada en `model_init` | Validada en Linux | Aplicación del patch, compilación y ejecución real con Qwen3-0.6B |
| Builds upstream Linux | Validados | `FAST_Q8=1` y `FAST_Q8=0` en CI |
| Builds upstream bare-metal | Compilación validada | No equivale a arranque o inferencia en hardware/QEMU |
| Auditoría Safetensors Qwen3-4B | PASS | 398 tensores BF16, 3 shards, configuración e índice coherentes |
| Exportación Qwen3-4B ASMBIN v2 | PASS | Artefacto real creado y aceptado por el validador nativo |
| Memoria del exportador Qwen3-4B | Medida | RSS máximo observado: 856.731.648 bytes |
| Inferencia Qwen3-4B CPU | Smoke test ejecutado; validación ampliada pendiente | Carga y generación real de 2 tokens, código de inferencia 0; finalización del runner recuperada tras un fallo del trap EXIT. Pendiente repetir end-to-end con el arreglo |
| PR upstream | Pendiente | Requiere adaptar la propuesta al `main` upstream vigente y recibir orientación del mantenedor |

### Resultado principal

Se ha exportado el checkpoint oficial `Qwen/Qwen3-4B` a ASMBIN v2 Q8_0 en el MSI:

- Tamaño: `4.284.422.336` bytes.
- SHA-256: `8d93d50192f834d592b3ac97ad333472d054b38aee9d609356eb57dd050bf7bc`.
- Tiempo de exportación observado: aproximadamente 46,153 segundos.
- RSS máximo observado: `856731648` bytes.
- Validación nativa NASM: PASS.
- Validación del tokenizer: PASS.
- Estado final registrado: `STATUS=PASS`.

Este resultado demuestra la ruta de auditoría y exportación para ese checkpoint concreto. **No demuestra todavía que el runtime pueda cargarlo y generar tokens correctamente.**

## 2. Objetivo y estrategia upstream

### 2.1 Objetivo funcional

Ampliar gradualmente el soporte de Qwen3:

1. Preservar Qwen3-0.6B como regresión funcional obligatoria.
2. Conseguir exportación reproducible de Qwen3-4B.
3. Demostrar carga e inferencia real de Qwen3-4B.
4. Separar las modificaciones de exportación, validación y runtime cuando eso facilite la revisión upstream.
5. Extender el procedimiento a Qwen3-8B, 14B y 32B únicamente después de validar cada escalón.

El escalado futuro es un objetivo de diseño, no una declaración de compatibilidad. Cada tamaño requerirá auditoría de arquitectura, recursos, exportación y ejecución.

### 2.2 Repositorios y ramas

- Upstream: `https://github.com/alesha-pro/llm.asm`
- Fork de trabajo: `https://github.com/robertosantosx2/LEONES`
- Rama de investigación: `research/llm-asm-qwen4b-2026-11-26`
- PR de investigación en LEONES: `https://github.com/robertosantosx2/LEONES/pull/291`
- Snapshot upstream utilizado como base inicial: `48feccbfd57cb669440f31ff64958d95bb8b848e`

La rama LEONES contiene experimentación, herramientas, CI, pruebas y documentación. No debe asumirse que todos sus commits son apropiados para un PR upstream.

### 2.3 Política de integración

Antes de abrir el PR definitivo:

- Obtener y registrar el SHA actual de `alesha-pro/llm.asm` `main`.
- Revisar diferencias entre ese `main` y el snapshot histórico utilizado.
- Reaplicar únicamente los cambios necesarios sobre una base actual.
- Ejecutar las regresiones de Qwen3-0.6B.
- Dividir el trabajo si exportador, guard y runtime tienen ciclos de revisión diferentes.
- No fusionar ni cerrar PR sin autorización explícita.

La comunicación con el mantenedor debe explicar el objetivo y solicitar orientación sobre la organización de la contribución. La comunicación no sustituye la validación técnica.

## 3. Entorno de validación local

Equipo utilizado para las pruebas físicas:

- Sistema: Ubuntu 26.04.1 LTS.
- CPU: Intel Core i7-12650H.
- Memoria física: aproximadamente 16 GB.
- GPU: NVIDIA RTX 3050 Laptop, 4 GB.
- Arquitectura GPU: SM 8.6.
- Driver NVIDIA observado en el inventario del equipo: 580.178.04.
- CUDA observada: 13.0; toolkit instalado en `/usr/local/cuda-13.4`.
- Almacenamiento principal: NVMe.

El MSI es el entorno de validación física. Los resultados de CI, las estimaciones y los builds no deben confundirse con mediciones de ejecución local.

### 3.1 Directorios de trabajo conocidos

- Worktree LEONES:
  `$HOME/leones-work/LEONES-llm-asm-qwen4b`
- Clone upstream de referencia:
  `$HOME/leones-work/llm.asm-qwen4B-reference`
- Modelo fuente Qwen3-4B:
  `$HOME/models/qwen3-4b-bf16`
- ASMBIN Qwen3-4B generado:
  `$HOME/models/qwen3-4b-q8_0.asmbin`
- Manifiesto:
  `$HOME/models/qwen3-4b-q8_0.asmbin.manifest.json`
- Estado de exportación:
  `$HOME/qwen3-4b-msi-export.state`
- Log de exportación:
  `$HOME/qwen3-4b-msi-export.log`

Los artefactos grandes son resultados locales del experimento; no se presupone que estén versionados en Git.

## 4. Arquitectura del trabajo implementado

El subproyecto se encuentra en `projects/llm.asm-qwen4B/`.

### 4.1 Auditoría de metadatos Safetensors

Herramienta:

`tools/safetensors_metadata_audit.py`

Responsabilidades:

- Inspeccionar `config.json`.
- Inspeccionar índices de checkpoints fragmentados.
- Leer cabeceras Safetensors sin leer ni mapear el payload completo.
- Comprobar dtype, dimensiones y tamaños esperados.
- Comprobar offsets, rangos y solapamientos.
- Comprobar coherencia entre el índice y los shards.
- Validar formas estándar Qwen3 cuando la configuración aporta los campos necesarios.

La auditoría es de metadatos. No demuestra que los valores numéricos de los pesos sean correctos ni que el runtime pueda ejecutarlos.

### 4.2 Estimador de recursos

Herramienta:

`tools/qwen3_resource_estimate.py`

Calcula:

- Tamaños de layout ASMBIN Q8_0 v1/v2.
- Strides y tamaños por capa.
- Restricciones de `Q8_MAX_K`.
- KV-cache FP32 según contexto.
- Algunos buffers y dimensiones conocidos.

Consideraciones importantes:

- `head_dim` puede ser distinto de `hidden_size / num_attention_heads`.
- El tamaño ASMBIN calculado es un límite inferior cuando no se incluyen todos los bytes del tokenizer.
- No predice el RSS máximo real del exportador.
- No incorpora todas las activaciones y buffers del runtime.
- No es una garantía de que el modelo vaya a caber en RAM o VRAM.

### 4.3 Lector Safetensors incremental

Herramienta:

`tools/safetensors_stream_reader.py`

Características:

- Lectura de checkpoints monolíticos y fragmentados.
- Mapeo de solo lectura.
- Acceso a matrices por chunks.
- Lectura de BF16, F16 y F32.
- Lectura de vectores para normas y parámetros.
- Acceso bajo demanda a los shards.

La vida útil de las vistas mmap debe respetarse: el consumidor debe liberar las vistas F32 antes de cerrar el lector. Las conversiones BF16/F16 producen arrays FP32 propios según el camino implementado.

### 4.4 Cuantización Q8_0 por bloques

Herramienta:

`tools/q8_stream_quantize.py`

Características:

- Cuantización por bloques de filas.
- Entrada matricial `[rows, K]`.
- Salida Q8_0 row-split.
- Escalas FP16 o FP32.
- Restricción de K múltiplo de 32.
- Límite implementado de K de 16.384.
- Procesamiento incremental para limitar memoria temporal.

La CI compara la salida byte a byte con la implementación upstream fijada de `quantize_matrix_q8_0_row_split`, incluyendo las variantes de escalas y la concatenación de chunks.

### 4.5 Escritura incremental del tokenizer

Herramienta:

`tools/asmbin_stream_tokenizer.py`

Escribe secuencialmente la sección tokenizer del ASMBIN. Evita materializar simultáneamente el blob completo de tokens y la sección final completa.

La representación BPE y sus invariantes siguen siendo verificadas por los validadores y el comparador externo.

### 4.6 Exportador ASMBIN v2 incremental

Herramienta:

`tools/asmbin_stream_writer.py`

Responsabilidades:

- Recorrer el inventario Qwen3 y validar formas y dtypes esperados.
- Leer pesos desde shards por chunks.
- Cuantizar matrices Q8_0.
- Escribir el layout ASMBIN v2.
- Procesar embeddings, normas, matrices y capas.
- Comprobar valores no finitos.
- Generar manifiesto de integridad.
- Validar el tokenizer y el archivo producido.
- Invocar el validador NASM cuando está disponible o se exige.
- Publicar el resultado mediante archivo temporal y `os.replace`.
- Preservar el artefacto anterior si la exportación falla antes de publicar.

La publicación atómica evita que una interrupción deje un archivo parcial con el nombre definitivo.

#### Límites de memoria

La opción `--max-rss-gib` comprueba el RSS máximo observado entre chunks y fases. Es una comprobación cooperativa del proceso, no un límite impuesto por el kernel. No debe interpretarse como garantía absoluta frente a cualquier pico transitorio.

El parser del tokenizer todavía utiliza `json.load`, por lo que la tabla BPE permanece materializada durante esa fase.

### 4.7 Preflight remoto de cabeceras

Herramienta:

`tools/hf_safetensors_header_preflight.py`

La lectura remota exige respuestas HTTP `206` y `Content-Range` coherentes para aceptar los rangos parciales. La herramienta permite auditar cabeceras sin descargar los payloads completos de los pesos.

No debe confundirse un preflight satisfactorio con una descarga completa o una exportación.

## 5. Validación ASMBIN y guard NASM

### 5.1 Guard estructural

Herramientas:

- `tools/asmbin_validate.asm`
- `tests/test_asmbin_validate.asm`
- `tools/asmbin_validate_cli.c`

La rutina `asmbin_validate(base, actual_size)` comprueba, entre otras invariantes:

- Puntero y tamaño.
- Cabecera, magic, versión y flags.
- Dimensiones y límites Q8.
- GQA y escalares FP32 positivos y finitos.
- Alineación de 64 bytes.
- Layout canónico del tokenizer.
- Monotonía de offsets.
- Continuidad exacta de capas.
- Cálculo de `layer_stride`.
- Tamaño final y alineación de RMSNorm.
- Tabla BPE, IDs y ranks.
- Ranuras vacías y cadenas de sondeo.
- Byte-to-token IDs.

La validación de la tabla BPE recorre 524.288 entradas. El bitmap BSS ocupa 64 KiB y se protege con un lock atómico fail-fast. El guard no modifica el ASMBIN.

### 5.2 Límite de sondeo BPE

La política validada admite un máximo de 1.024 desplazamientos de sondeo y rechaza 1.025.

Casos de frontera:

- 1.024: aceptado.
- 1.025: rechazado.

La frontera se prueba tanto en Python como en NASM/CLI. El exportador upstream de referencia no impone por sí mismo este límite; es una política del guard desarrollado en este trabajo.

### 5.3 CLI nativo

El CLI abre el ASMBIN en solo lectura, utiliza `mmap(PROT_READ)` y llama al guard NASM.

Salida satisfactoria esperada:

`ASMBIN_VALID version=2 bytes=...`

El CLI no modifica el archivo.

### 5.4 Comparador externo de tokenizer

`tools/asmbin_tokenizer_check.py` reconstruye desde el `tokenizer.json` original:

- Tabla byte-to-token.
- Offsets y bytes de tokens.
- Tabla BPE Fibonacci.

Exige igualdad byte a byte con la representación ASMBIN y calcula SHA-256 por bloques.

Es una verificación independiente del guard NASM. El guard estructural y el comparador no sustituyen una auditoría exhaustiva de todos los tamaños y rangos internos de tensores del loader.

## 6. Integración aislada en model_init

Patch:

`patches/upstream-model-init-guard.patch`

La integración propuesta llama a `asmbin_validate(base,size)` inmediatamente después del mapeo y antes de validar el resto de la cabecera, configurar operaciones FP16, escribir el contexto o resolver punteros internos.

En caso de error conserva el código del guard, libera el mapeo mediante `sys_munmap` y retorna. En bare-metal, la implementación de `sys_munmap` es un no-op.

La CI aplica el patch sobre un snapshot temporal del upstream fijado y compila las configuraciones correspondientes.

### 6.1 Resultado real Qwen3-0.6B

La validación local del 28-11-2026 demostró:

- Aplicación del patch aislado.
- Build Linux `FAST_Q8=1`.
- Carga del ASMBIN real Qwen3-0.6B.
- Generación de la salida solicitada: `ASMBIN guard accepted.`
- ASMBIN truncado rechazado con exit code 2.
- Tabla BPE con rank duplicado rechazada con exit code 2.
- Estado del worker: PASS.

Medición puntual observada con cuatro hilos:

- Prefill: 84,44 tok/s.
- Decode: 53,19 tok/s.

No es una caracterización estadística ni una comparación de calidad frente a Hugging Face.

Hashes del Qwen3-0.6B usado:

- ASMBIN: `14dc92c18dfd4182be6627558f716b9e7c5ebf9bc657b0ff700304e5a6502796`
- Tokenizer: `aeb13307a71acd8fe81861d94ad54ab689df773318809eed3cbe794b4492dae4`

El commit del script probado fue `809a3dfbf0857df69f8df982d4334ac4492cc206`; sus seis workflows asociados terminaron en `success`.

### 6.2 Límites de esta validación

No demuestra:

- Arranque QEMU o en hardware bare-metal.
- Paridad de logits con Hugging Face.
- Validación exhaustiva de todos los valores de tensores.
- Soporte Qwen3-4B.
- Seguridad completa del loader frente a cualquier archivo malformado.

Qwen3-0.6B sigue siendo la regresión funcional obligatoria.

## 7. CI y pruebas automatizadas

La CI cubre distintas capas:

- Auditoría de metadatos Safetensors.
- Fixtures monolíticos y sharded.
- Casos de offsets, solapamientos y formas incorrectas.
- Cuantización por chunks con paridad byte a byte.
- Lectura incremental BF16/F16/F32.
- Fronteras BPE 1.024/1.025.
- Harness NASM, ABI y canarios.
- Lock BSS y reutilización.
- Aplicación del patch de `model_init`.
- Builds Linux `FAST_Q8=1/0`.
- Builds `BARE_METAL` `FAST_Q8=1/0`.
- Preflight remoto del checkpoint Qwen3-4B.

Referencias de ejecuciones registradas:

- CI de guard, comparador y pruebas estructurales:\
  `https://github.com/robertosantosx2/LEONES/actions/runs/46191984272`
- CI de preflight remoto Qwen3-4B:\
  `https://github.com/robertosantosx2/LEONES/actions/runs/46204668886`

Los resultados de CI demuestran las tareas ejecutadas por esos workflows; no sustituyen la ejecución local de inferencia.

## 8. Checkpoint oficial Qwen3-4B

### 8.1 Procedencia

- Repositorio: `Qwen/Qwen3-4B`
- Revisión fijada: `1cfa9a7208912126459214e8b04321603b3df60c`

Hashes de metadatos:

- `config.json`:\
  `8ba006f74fecfaaeb392872a60f4a480e7ec9860153d2e1b769ec81f9a147f8a`
- Índice Safetensors:\
  `6dc0981b8829fead746441f68f38f24c5ca4a3a66351f652c26c6df0efc43ab2`
- Tokenizer:\
  `aeb13307a71acd8fe81861d94ad54ab689df773318809eed3cbe794b4492dae4`

### 8.2 Configuración auditada

- `hidden_size`: 2560.
- `intermediate_size`: 9728.
- Capas: 36.
- Attention heads: 32.
- KV heads: 8.
- `head_dim`: 128.
- Vocabulario: 151.936.
- Merges: 151.387.
- Pesos fuente: 398 tensores BF16.
- Shards: 3.

`head_dim=128` es un dato independiente de `hidden_size / num_attention_heads`; el estimador y la auditoría deben respetar el valor explícito del checkpoint.

### 8.3 Shards

| Archivo | Bytes | Cabecera |
|---|---:|---:|
| `model-00001-of-00003.safetensors` | 3.957.900.840 | 20.008 |
| `model-00002-of-00003.safetensors` | 3.987.450.520 | 25.240 |
| `model-00003-of-00003.safetensors` | 99.630.640 | 560 |
| **Total payload** | **8.044.936.192** | **45.808** |

Tamaño completo de archivos: 8.044.982.000 bytes.

La auditoría encontró 398 tensores BF16, sin tensores faltantes ni discrepancias de forma frente a la configuración. `lm_head.weight` no aparece como tensor separado porque el checkpoint declara `tie_word_embeddings=true`.

### 8.4 Preflight

El preflight remoto verificó las cabeceras mediante rangos HTTP. Se registraron 45.808 bytes de cabeceras Safetensors y 33.545 bytes de configuración/índice, además de 11.422.654 bytes del tokenizer.

No se transfirió el payload de los pesos durante esa fase.

## 9. Estimación de layout Q8_0 y memoria

Los tamaños K auditados para matrices Q8 relevantes fueron:

- 2560.
- 4096.
- 9728.

Los tres son múltiplos de 32 y están dentro del límite `Q8_MAX_K=16384`.

Strides de fila observados:

- K=2560: 2720 bytes.
- K=4096: 4352 bytes.
- K=9728: 10336 bytes.

La estimación previa del ASMBIN v2 era un límite inferior de 4.283.446.016 bytes, aproximadamente 3,99 GiB, antes de incluir los bytes de strings del tokenizer.

El tamaño final fue mayor porque incluye la sección tokenizer y el layout completo escrito por el exportador.

## 10. Exportación real Qwen3-4B en MSI

### 10.1 Runner

Herramienta:

`tools/run_qwen3_4b_msi.sh`

El runner automatiza la descarga fijada, preflight, auditoría local, preparación del entorno Python aislado y exportación.

Se corrigieron durante el proceso varios problemas prácticos:

1. El Python del sistema no disponía de NumPy.
2. Se incorporó `tools/requirements-export.txt`.
3. Se aisló la dependencia en un virtualenv.
4. El exportador se adaptó para utilizar el intérprete seleccionado mediante `PYTHON`.
5. El estado se reinicia antes del preflight para evitar que un resultado anterior se confunda con el intento actual.

Dependencia fijada:

`numpy==2.2.6`

Entorno virtual:

`$HOME/.cache/llm-asm-qwen3-4b-venv`

### 10.2 Ejecución

El primer intento de exportación se detuvo por una condición de memoria disponible inferior al umbral de preflight. No llegó a ejecutar la exportación de pesos.

Tras completar actividad de compilación CUDA que estaba consumiendo memoria, la memoria disponible volvió a superar el umbral y se repitió el runner. Se reutilizaron los archivos ya descargados.

El segundo intento terminó correctamente.

### 10.3 Resultado final registrado

Archivo:

`$HOME/models/qwen3-4b-q8_0.asmbin`

Estado:

```text
STATUS=PASS
EXPORT_EXIT_CODE=0
OUTPUT_BYTES=4284422336
OUTPUT_SHA256=8d93d50192f834d592b3ac97ad333472d054b38aee9d609356eb57dd050bf7bc
PEAK_RSS_BYTES=856731648
```

Manifiesto:

`$HOME/models/qwen3-4b-q8_0.asmbin.manifest.json`

SHA-256 del manifiesto:

`7d48f3d22cd57968bc24784db7316c76445478d94111336595ad1bfb35612fba`

Parámetros y resultados registrados:

- Formato: ASMBIN v2.
- Cuantización: Q8_0.
- `chunk_rows=64`.
- Escalas FP16.
- 36 capas.
- Vocabulario: 151.936.
- Merges: 151.387.
- Desplazamiento BPE máximo: 12.
- Tokenizer: válido.
- Validador nativo: `ASMBIN_VALID version=2 bytes=4284422336`.
- Tiempo: 46,153 segundos.
- RSS máximo: 856.731.648 bytes, aproximadamente 816,8 MiB.

El validador nativo aceptó el artefacto en las comprobaciones realizadas. La prueba negativa de archivo truncado que imprime `ASMBIN_INVALID code=-1 bytes=127` es un fixture de rechazo esperado, no un fallo de la exportación real.

### 10.4 Interpretación correcta

La exportación demuestra que el proceso puede convertir el checkpoint auditado en el formato ASMBIN v2 bajo las condiciones de esa ejecución.

No demuestra todavía:

- Que `model_init` pueda cargar el Qwen3-4B exportado.
- Que todas las operaciones del modelo estén soportadas por el runtime.
- Que la generación sea correcta.
- Que la salida sea equivalente a Hugging Face.
- Que el modelo quepa en cualquier configuración de RAM/VRAM.
- Que Qwen3-8B, 14B o 32B puedan exportarse o ejecutarse.

## 11. Inferencia CPU Qwen3-4B en MSI: dos ejecuciones

### Configuración común

- Backend: Linux CPU.
- `FAST_Q8=0`.
- Contexto: 128.
- Hilos: 4.
- Máximo solicitado: 8 tokens.
- Prompt controlado: solicita `READY`.
- Snapshot upstream: `48feccbfd57cb669440f31ff64958d95bb8b848e`.
- Modelo: ASMBIN v2 Q8_0.
- SHA-256 del modelo: `8d93d50192f834d592b3ac97ad333472d054b38aee9d609356eb57dd050bf7bc`.

### Primera ejecución: inferencia correcta, finalizador defectuoso

El proceso cargó el ASMBIN y generó dos tokens:

- `GEN_TOKENS:45578,13`.
- Prefill: 20 tokens en 8.441,75 ms (2,37 tok/s).
- Decode: 2 tokens en 307,07 ms (3,26 tok/s).
- Tiempo total: 8,79 s.
- RSS máximo: 4.188.656 KiB.
- Código de salida de inferencia: 0.
- SHA-256 posterior: coincidente con el original.

La inferencia terminó correctamente, pero el `trap EXIT` del runner falló al
leer `state`, variable local de una función que ya había retornado. El estado
se recuperó a partir del log y de la comprobación de integridad. Se identificó
y corrigió el ámbito de las variables del worker.

La prueba aislada del finalizador corregido pasó en los casos sintéticos de
éxito, fallo (código 7) y limpieza.

### Segunda ejecución: runner corregido, flujo end-to-end PASS

Se repitió la ejecución completa con el runner corregido. El estado final
fue escrito directamente por el finalizador, sin recuperación manual:

- `STATUS=PASS`.
- `EXIT_CODE=0`.
- `PR_HEAD=cfb1cd19694f8013a33fbd6ca781b0167a369473`.
- `GEN_TOKENS=45578,13` (dos tokens).
- Prefill: 20 tokens en 2.115,11 ms (9,46 tok/s).
- Decode: 2 tokens en 221,18 ms (4,52 tok/s).
- Tiempo de inferencia: 2,38 s.
- RSS máximo: 4.189.948 KiB.
- SHA-256 posterior: coincidente con el original.
- Finalización registrada: `2026-11-29T15:06:10Z`.

El proceso terminó y desapareció de la tabla de procesos. El archivo de
estado registra `STATUS=PASS`, `EXIT_CODE=0` y `ENDED_UTC`.

### Interpretación y límites

Se han realizado dos ejecuciones reales de carga y generación CPU. La segunda
confirma que el runner corregido completa el flujo end-to-end y registra
correctamente su estado final.

Las diferencias de tiempos entre ambas ejecuciones no constituyen un
benchmark controlado. La generación de dos tokens no demuestra:

- Calidad o corrección semántica de la respuesta.
- Paridad de logits o generación con Hugging Face.
- Rendimiento sostenido o benchmark representativo.
- Ejecución CUDA/GPU.
- Compatibilidad general con otros contextos, parámetros o máquinas.
- Viabilidad de Qwen3-8B, 14B o 32B.

La salida textual solicitada era `READY`, pero la evidencia primaria es la
secuencia de tokens registrada, junto con el código de salida y la integridad
del modelo. No se declara paridad textual a partir de estos smoke tests.

### Expediente reproducible

Los logs, estados, metadatos, manifiesto y hashes se conservan en:

`projects/llm.asm-qwen4B/artifacts/msi-2026-11-29/`

El expediente incluye los registros independientes de la primera ejecución
y de la repetición con el finalizador corregido. `SHA256SUMS` permite verificar
los nueve archivos de evidencia. El binario de 4,28 GB y el log de descarga
permanecen fuera de Git.

## 12. Comunicación con el mantenedor

La intención es informar tempranamente al mantenedor upstream antes de solicitar revisión de código.

La comunicación debe dejar claro:

- Que el trabajo busca contribuir a `alesha-pro/llm.asm`, no mantener una divergencia permanente en el fork.
- Que el Qwen3-0.6B existente debe preservarse.
- Que ya existe una exportación Qwen3-4B real y validada estructuralmente.
- Que ya se ha ejecutado un smoke test de carga y generación CPU; sus límites están documentados.
- Que se solicita orientación sobre roadmap, separación de exportador/runtime y base upstream adecuada.

La publicación de esta comunicación debe realizarse mediante GitHub CLI en el MSI. Hasta registrar una URL y verificar la incidencia, no se debe marcar como publicada.

## 13. Plan de trabajo pendiente

### Fase A — Cerrar la evidencia Qwen3-4B

- [x] Ejecutar el runner de inferencia Qwen3-4B en MSI.
- [x] Revisar log, estado recuperado, código de salida y tokens.
- [x] Registrar RSS y tiempos de prefill/decode.
- [x] Confirmar SHA-256 del modelo después de la inferencia.
- [x] Corregir el ámbito de variables del finalizador y probarlo de forma aislada.
- [x] Consolidar logs, estados, manifiesto y hashes en el expediente de evidencia.
- [ ] Repetir la inferencia completa con el runner corregido para verificar el cierre end-to-end.

### Fase B — Preparar integración upstream

- Obtener el `main` upstream vigente.
- Auditar cambios posteriores al snapshot histórico.
- Identificar las interfaces actuales del loader y del formato ASMBIN.
- Determinar qué partes del patch siguen siendo necesarias.
- Preparar una rama de integración limpia y focalizada.
- Preservar la regresión Qwen3-0.6B.

### Fase C — PR revisable

Candidatos de separación:

1. Herramientas de auditoría, estimación y exportación.
2. Guard estructural y pruebas ASMBIN.
3. Integración en loader/runtime.
4. Documentación y procedimiento reproducible.

La separación definitiva debe acordarse con el mantenedor y respetar la arquitectura upstream actual.

### Fase D — Escalado

Solo después de cerrar Qwen3-4B:

- Auditar Qwen3-8B.
- Revisar el presupuesto de memoria y almacenamiento.
- Ejecutar exportación real.
- Validar carga e inferencia.
- Repetir el procedimiento para 14B y 32B si los límites y la arquitectura lo permiten.

No se extrapolarán resultados de 4B a modelos mayores.

## 14. Reproducibilidad y custodia de evidencia

Para cada ejecución importante deben conservarse:

- Commit LEONES exacto.
- Commit upstream exacto.
- Revisión del modelo fuente.
- Hashes de configuración, índice, tokenizer, shards y salida.
- Comando completo.
- Log y estado final.
- Código de salida.
- RSS máximo y tiempo.
- Resultado de validadores.
- Resultado de CI relacionado.

Los artefactos de gran tamaño no deben añadirse al repositorio salvo decisión expresa. Los hashes y manifiestos permiten verificar que el fichero local corresponde al resultado registrado.

El clone upstream de referencia debe permanecer intacto. Los tests de integración se ejecutan en snapshots temporales.

## 15. Referencias del trabajo

- LEONES PR #291:\
  https://github.com/robertosantosx2/LEONES/pull/291
- Upstream `llm.asm`:\
  https://github.com/alesha-pro/llm.asm
- Checkpoint Qwen3-4B:\
  https://huggingface.co/Qwen/Qwen3-4B
- CI de guard y tokenizer:\
  https://github.com/robertosantosx2/LEONES/actions/runs/46191984272
- CI de preflight Qwen3-4B:\
  https://github.com/robertosantosx2/LEONES/actions/runs/46204668886

---

## Registro de cambios de estado

| Fecha | Hito | Resultado |
|---|---|---|
| 2026-11-28 | Integración aislada `model_init` con Qwen3-0.6B | PASS Linux real |
| 2026-11-28/29 | Auditoría de Qwen3-4B y diseño incremental | PASS en metadatos y componentes |
| 2026-11-29 | Exportación Qwen3-4B ASMBIN v2 en MSI | PASS |
| 2026-11-29 | Smoke test de inferencia Qwen3-4B CPU | Generación real de 2 tokens; código de inferencia 0; finalizador recuperado y corregido localmente |
| Pendiente | Aviso al mantenedor upstream | No marcar publicado hasta verificar URL |
| Pendiente | PR focalizado contra upstream `main` vigente | No abierto |

**Conclusión:** el proyecto dispone de exportación real Qwen3-4B validada por el guard nativo y de dos ejecuciones CPU de carga y generación de dos tokens. La primera detectó un fallo en el finalizador posterior a la inferencia, cuyo estado se recuperó con evidencia. Tras corregirlo, la segunda ejecución completó el flujo end-to-end con `STATUS=PASS` y `EXIT_CODE=0`. Sigue pendiente ampliar las pruebas de semántica, paridad HF, rendimiento y compatibilidad antes de presentar soporte general Qwen3-4B como funcional o solicitar la integración definitiva en upstream.


## 16. Arranque e inferencia real mediante UEFI/KVM — 2026-12-12

Se amplió la validación desde los smoke tests Linux CPU anteriores a una ruta UEFI → ExitBootServices → kernel bare-metal → inferencia del Qwen3-4B Q8_0 real, usando OVMF/QEMU con aceleración KVM en el MSI. No es un arranque UEFI nativo ni una ejecución Linux-host: el kernel del proyecto se ejecuta dentro de una VM acelerada por hardware.

### Identidad y configuración

- Modelo ASMBIN v2 Q8_0: 4.284.422.336 bytes.
- SHA-256: `8d93d50192f834d592b3ac97ad333472d054b38aee9d609356eb57dd050bf7bc`.
- Header: dim=2560, hidden_dim=9728, 36 capas, 32 heads, 8 KV heads, head_dim=128, vocab=151936, max_seq=4096.
- MSI Thin 15 B12UC, Intel Core i7-12650H, 16 GB RAM.
- OVMF/QEMU KVM, `-cpu host -m 8G`; SMP invitado 2, 4 y 8.
- Contexto 1024.

El loader validó la cabecera y el presupuesto de memoria, reservó el buffer del modelo, completó la carga, cruzó ExitBootServices y transfirió el control al kernel. El kernel inicializó heap/CPU/SMP y alcanzó el prompt interactivo con el modelo real.

### Benchmark de nueve ejecuciones

Se ejecutaron tres rondas intercaladas 2 → 4 → 8 vCPU. Cada ejecución usó `/max 32` y el prompt `Hola`; el modelo consumió 13 tokens de prompt y generó 13 tokens antes de EOS. En todos los casos `/status` devolvió `ready=true`, el número de cores correcto, contexto 28/1024, y QEMU terminó con exit 0 tras `/halt`.

| Ronda | vCPU | Prefill tok/s | Decode tok/s |
|---:|---:|---:|---:|
| 1 | 2 | 19.36 | 7.94 |
| 1 | 4 | 29.71 | 9.54 |
| 1 | 8 | 24.29 | 9.38 |
| 2 | 2 | 17.98 | 7.74 |
| 2 | 4 | 21.69 | 8.67 |
| 2 | 8 | 24.51 | 9.48 |
| 3 | 2 | 16.19 | 7.73 |
| 3 | 4 | 22.59 | 8.84 |
| 3 | 8 | 20.88 | 7.86 |

Medias aritméticas:

| vCPU | Prefill medio | Decode medio |
|---:|---:|---:|
| 2 | 17.843 tok/s | 7.803 tok/s |
| 4 | 24.663 tok/s | 9.017 tok/s |
| 8 | 23.227 tok/s | 8.907 tok/s |

Respecto a 2 vCPU, 4 vCPU mejoró +38,2 % en prefill y +15,5 % en decode. 8 vCPU mejoró +30,2 % y +14,1 %, respectivamente. Cuatro vCPU fue la mejor configuración medida en este experimento; ocho no mejoró sobre cuatro.

### Interpretación y límites

Es una caracterización preliminar: n=3 por configuración, prompt de solo 13 tokens y 13 tokens generados. El prefill presenta variabilidad apreciable. No se extrapola a prompts largos, contextos mayores, generación sostenida, temperatura estable ni a un arranque nativo. No se usó GPU/CUDA. No se declara paridad semántica o de logits frente a Hugging Face. Las cifras no deben mezclarse con los smoke tests anteriores de Linux CPU ni con QEMU TCG.

### Custodia

Expediente: `projects/llm.asm-qwen4B/artifacts/msi-2026-12-12-kvm-qwen3-4b/`.
Incluye README metodológico, `benchmark-9.tsv` y `benchmark-9.state` con las nueve filas y timestamps. El modelo de 4,28 GB y las imágenes de VM no se versionan; quedan identificados por tamaño y SHA-256.

La siguiente prueba debe usar prompts sustancialmente más largos y generación de 64/128 tokens, con warm-up, 2/4/8 vCPU, rondas intercaladas y telemetría térmica/frecuencia para evaluar si el resultado de cuatro vCPU se mantiene bajo carga más representativa.


## 17. Segunda campaña KVM con prompt largo y generación de 128 tokens — 2026-12-12

Se completó una segunda campaña de nueve ejecuciones con el mismo Qwen3-4B Q8_0 ASMBIN v2 real, manteniendo el contexto 1024 y comparando 2, 4 y 8 vCPU invitadas. Esta vez se amplió la carga de trabajo para evitar que el prompt y la generación fueran demasiado cortos.

### Protocolo y validez

- Inicio: 2026-12-12 15:50:35 +01:00. Fin: 16:51:37 +01:00.
- OVMF + QEMU/KVM, -cpu host -m 8G; SMP invitado 2/4/8.
- Tres rondas en orden 2 → 4 → 8 vCPU.
- Prompt idéntico: 729 bytes, 181 tokens; SHA-256: 7dfe8b334270df3ae7fa8d05676658ed028144c2adb2af9660669d06d34a7e7f.
- Generación greedy con límite 128; las nueve ejecuciones generaron 128 tokens.
- En las nueve: SMP esperado, LLM_STATUS ready=true, contexto 309/1024 y QEMU exit 0 después de /halt.

### Datos por ejecución

| Ronda | vCPU | Prefill ms | Prefill tok/s | Tokens generados | Decode ms | Decode tok/s |
|---:|---:|---:|---:|---:|---:|---:|
| 1 | 2 | 10561.37 | 17.14 | 128 | 17155.57 | 7.40 |
| 1 | 4 | 9302.20 | 19.46 | 128 | 13478.14 | 9.42 |
| 1 | 8 | 7719.09 | 23.45 | 128 | 13696.13 | 9.27 |
| 2 | 2 | 11597.64 | 15.61 | 128 | 17226.70 | 7.37 |
| 2 | 4 | 7940.12 | 22.80 | 128 | 13111.65 | 9.69 |
| 2 | 8 | 7710.50 | 23.47 | 128 | 13194.43 | 9.63 |
| 3 | 2 | 11662.35 | 15.52 | 128 | 17320.11 | 7.33 |
| 3 | 4 | 8134.06 | 22.25 | 128 | 13169.72 | 9.64 |
| 3 | 8 | 8497.16 | 21.30 | 128 | 14643.27 | 8.67 |

### Estadística (media ± desviación estándar muestral, n=3)

| vCPU | Prefill tok/s | Decode tok/s | CV prefill | CV decode |
|---:|---:|---:|---:|---:|
| 2 | 16.09 ± 0.91 | 7.37 ± 0.04 | 5.66% | 0.48% |
| 4 | 21.50 ± 1.79 | 9.58 ± 0.14 | 8.33% | 1.50% |
| 8 | 22.74 ± 1.25 | 9.19 ± 0.48 | 5.48% | 5.28% |

Respecto a 2 vCPU, 4 vCPU mejora +33.6% en prefill y +30.1% en decode. Ocho vCPU mejora +41.3% en prefill y +24.8% en decode. Respecto a 4 vCPU, ocho obtiene +5.8% en prefill, pero -4.1% en decode. Cuatro vCPU es el mejor equilibrio observado; ocho vCPU ofrece el prefill medio más alto.

### Telemetría térmica y limitaciones

Los snapshots facilitados registraron hasta 95 °C en coretemp Package/Core 8 y 97 °C en un sensor ACPI separado. Son muestras puntuales inmediatamente antes/después de ejecuciones, no series temporales. Las frecuencias scaling_cur_freq también son instantáneas y no representan frecuencias medias por ejecución.

El orden fue fijo (2 → 4 → 8) y no hubo enfriamiento controlado entre ejecuciones. Por ello, temperatura y frecuencia son posibles factores de confusión, especialmente en las últimas pruebas. No se recogieron contadores de throttling ni trazas continuas; no se puede afirmar ni descartar thermal throttling. El sensor ACPI mostró cambios abruptos respecto a coretemp y debe tratarse como una lectura separada.

### Conclusión y alcance

Para este prompt de 181 tokens y generación de 128 tokens, cuatro vCPU ofrecen la mejor combinación de prefill y decode. Ocho vCPU solo aportan una mejora moderada en prefill y empeoran el decode medio y su variabilidad. La conclusión es preliminar (n=3 por configuración), no un óptimo universal.

La ejecución es inferencia del modelo real dentro del kernel bare-metal del proyecto bajo virtualización acelerada por KVM. No demuestra arranque UEFI nativo, inferencia Linux-host, inferencia GPU/CUDA ni paridad con Hugging Face. Los resultados no deben mezclarse con los de TCG ni con el benchmark corto anterior.

Expediente actualizado: projects/llm.asm-qwen4B/artifacts/msi-2026-12-12-kvm-qwen3-4b/ (benchmark-long-9.tsv, prompt.txt, prompt.sha256, thermal-summary.md).
