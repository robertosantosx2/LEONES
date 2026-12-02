# llm.asm-qwen4B

Subproyecto de LEONES dedicado a estudiar la adaptación y ejecución
de Qwen3-4B mediante el motor de inferencia llm.asm.

## Objetivo

Ampliar experimentalmente el soporte existente de llm.asm para evaluar
Qwen3-4B, preservando la implementación funcional de Qwen3-0.6B.

## Repositorios

- LEONES: https://github.com/robertosantosx2/LEONES
- Upstream: https://github.com/alesha-pro/llm.asm
- Clon local independiente: `/home/ssantos/leones-work/llm.asm-qwen4B-reference`

## Referencia upstream

- Commit de referencia: `48feccbfd57cb669440f31ff64958d95bb8b848e`
- Rama reportada: `main`
- Clon superficial: profundidad 1

El clon upstream se mantiene fuera del árbol Git de LEONES.
No modificarlo como parte de los experimentos de adaptación.

## Líneas de trabajo

1. Auditoría de arquitectura y dimensiones de Qwen3-4B.
2. Análisis de las limitaciones del formato ASMBIN.
3. Adaptación del exportador de pesos.
4. Adaptación del motor x86-64 y sus límites de memoria.
5. Validación numérica frente a una implementación de referencia.
6. Inferencia, rendimiento y escalado de contexto.
7. Archivo reproducible de resultados y registros.

## Experimento de partida

El antecedente es la campaña Qwen3-0.6B archivada en:

`docs/benchmarks/llm-asm-qwen3-0.6b-context-2026-11-25.md`

Los nuevos experimentos tendrán registros y resultados propios.
No sobrescribirán los datos históricos.

## Estado del trabajo

**Fase actual:** exportación real Qwen3-4B completada y dos ejecuciones de carga/generación CPU realizadas en MSI. La segunda confirma el flujo end-to-end con el finalizador corregido; la validación semántica, la paridad numérica y el rendimiento sostenido siguen pendientes.

Ya están documentados:
- El experimento reproducible Qwen3-0.6B, incluida la exportación,
  compilación, validación numérica y campaña de contexto.
- La auditoría estática del exportador, ASMBIN y motor NASM.
- La configuración oficial Qwen3-4B y estimaciones iniciales de
  pesos Q8_0 y KV-cache.
- Los riesgos pendientes y los criterios para iniciar pruebas locales.

Documento principal:
`docs/HISTORIAL_TECNICO_Y_VISION.md`

**Estado de validación Qwen3-4B (MSI, 2026-11-29):**
- Checkpoint oficial fijado en `1cfa9a7208912126459214e8b04321603b3df60c`.
- Exportación real BF16 sharded → ASMBIN v2 Q8_0 completada: 4.284.422.336 bytes.
- SHA-256 ASMBIN: `8d93d50192f834d592b3ac97ad333472d054b38aee9d609356eb57dd050bf7bc`.
- SHA-256 manifiesto: `7d48f3d22cd57968bc24784db7316c76445478d94111336595ad1bfb35612fba`.
- Tiempo de exportación: 46,153 s; pico RSS: 856.731.648 bytes, frente al límite configurado de 4 GiB.
- Tokenizer validado: 151.387 merges, vocabulario 151.936, máximo desplazamiento BPE 12.
- Validador NASM nativo: dos comprobaciones reales `ASMBIN_VALID version=2 bytes=4284422336`.
- Se realizaron dos ejecuciones reales de inferencia CPU con `FAST_Q8=0`, contexto 128 y cuatro hilos. Ambas cargaron el modelo y generaron dos tokens con código de inferencia 0. La segunda terminó end-to-end con `STATUS=PASS` y `EXIT_CODE=0` mediante el finalizador corregido. La validación semántica, la paridad HF y el rendimiento sostenido siguen pendientes.

El código upstream de referencia se mantiene sin modificaciones; los builds y pruebas se realizan sobre snapshots desechables creados con `git archive`.

## Investigación activa: Qwen3-8B

- Rama: `research/llm-asm-qwen8b-2026-11-30`
- [Auditoría inicial, estado upstream y plan de validación](docs/QWEN3_8B_AUDITORIA_INICIAL_Y_PLAN_2026-11-30.md)
- [Inventario remoto fijado del checkpoint (hashes Xet, shards y tokenizer; sin pesos descargados)](profiles/qwen3-8b-checkpoint-inventory.json)

El perfil oficial se mantiene `planned`. **Toda esta campaña es CPU-only x86-64; no se utilizarán GPU ni CUDA.** No se han descargado pesos. El preflight HTTP Range pasó en GitHub Actions run `46411932914`: 399 tensores BF16, formas sin ausencias ni discrepancias, cinco shards auditados y 0 bytes de payload de pesos. Config, índice, tokenizer y hashes de cabeceras están fijados en el inventario. El writer streaming, los validadores Python/NASM y un patch aislado del runtime Linux contienen una implementación provisional compatible con el layout de upstream PR #28. CI completa verde en run `46412634724`: 72 tests, preflight 8B, aplicación de patches, validador NASM, exportador transaccional y builds Linux/bare-metal para `FAST_Q8=1/0`. Falta la confirmación del mantenedor, validación MSI y paridad de logits real.

- [Contrato e implementación provisional ASMBIN para LM head ligado/no ligado](docs/ASMBIN_UNTIED_LM_HEAD_CONTRACT.md)
- [Patch aislado para el runtime Linux CPU-only](patches/upstream-untied-lm-head-runtime.patch)
- [Runner detached de validación CPU-only para MSI](tools/run_qwen3_8b_cpu_validation_msi.sh)
- [Seguimiento de implementación y criterios de aceptación — LEONES #298](https://github.com/robertosantosx2/LEONES/issues/298)
- [PR de trabajo en borrador — LEONES #299](https://github.com/robertosantosx2/LEONES/pull/299)

## Escalado a modelos mayores

La arquitectura del trabajo se prepara para evaluar progresivamente Qwen3-8B, Qwen3-14B y Qwen3-32B, además de Qwen3-0.6B y 4B. Esto es una hoja de ruta, no una declaración de soporte. La estrategia exige perfiles de arquitectura explícitos, validador ASMBIN genérico, exportación incremental, presupuesto de memoria y validación por escalones.

- [Hoja de ruta de escalado Qwen3 0.6B–32B](docs/ROADMAP_ESCALADO_QWEN3_0.6B_A_32B.md)

## Perfiles de arquitectura

- [Esquema versionado de perfiles](profiles/model-profile.schema.json)
- [Registro de perfiles Qwen3 0.6B/4B/8B/14B/32B](profiles/qwen3-profiles.json)

Los perfiles futuros se mantienen sin dimensiones hasta inspeccionar y fijar sus configuraciones oficiales y metadatos de tensores. El nombre o número de parámetros no basta para inferir la topología.

## Validador ASMBIN

- [Validador estructural independiente](tools/asmbin_validate.py)
- [Comparador semántico tokenizer.json ↔ ASMBIN](tools/asmbin_tokenizer_check.py)
- [Pruebas sintéticas](tests/test_asmbin_validate.py)
- [Workflow CI](../../.github/workflows/llm-asm-qwen4b-validator.yml)

Ejecución local desde la raíz de LEONES:

```bash
python3 -m unittest discover -s projects/llm.asm-qwen4B/tests -p 'test_*.py' -v
python3 projects/llm.asm-qwen4B/tools/asmbin_validate.py modelo.asmbin --json
python3 projects/llm.asm-qwen4B/tools/asmbin_tokenizer_check.py modelo.asmbin tokenizer.json --json
```

## Auditoría y especificaciones

- [Historial técnico y visión estratégica](docs/HISTORIAL_TECNICO_Y_VISION.md)
- [Auditoría de kernels, formato ASMBIN y riesgos](docs/AUDITORIA_KERNELS_FORMATO_Y_RIESGOS.md)
- [Auditoría del loader NASM y runtime bare-metal](docs/AUDITORIA_LOADER_NASM_RUNTIME_2026-11-26.md)
- [Auditoría de paridad BPE entre exportador y guards](docs/AUDITORIA_BPE_GUARD_PARITY_2026-11-28.md)
- [Especificación del validador ASMBIN v1/v2](docs/ASMBIN_VALIDATOR_SPEC.md)

## Hallazgos actuales

- Las dimensiones de Qwen3-4B caben en el límite estático Q8 del kernel
  inspeccionado (`Q8_MAX_K=16384`), pero falta paridad numérica.
- El loader upstream no se modifica directamente; la integración se entrega como
  `patches/upstream-model-init-guard.patch`. CI [run 46192893106](https://github.com/robertosantosx2/LEONES/actions/runs/46192893106)
  aplica el patch a un clone desechable del upstream fijado y compila/enlaza Linux y
  BARE_METAL con `FAST_Q8=1/0`. La llamada al guard queda antes de leer el header y
  antes de cambiar el modo global FP16. El bitmap BSS, canarios y lock pasan en
  [run 46192214580](https://github.com/robertosantosx2/LEONES/actions/runs/46192214580);
  la frontera exacta BPE 1.024/1.025 pasa en [run 46191984272](https://github.com/robertosantosx2/LEONES/actions/runs/46191984272).
  Aún falta ejecutar inferencia real con el patch en MSI y probar cleanup/estado parcial
  en runtime; el kernel bare-metal compila, pero todavía no se ha arrancado.
- El tokenizer requiere comprobar los merges reales del checkpoint.
- El exportador puede tener un pico de memoria superior al tamaño del
  archivo final; se necesita una estrategia de exportación monitorizada.
- El artefacto Q8_0 estimado queda cerca de 4 GiB; el arranque bare-metal
  actual tiene un mapa físico de 4 GiB, módulos Multiboot de 32 bits y un
  allocator bajo 3,75 GiB. Su carga no es viable de forma general sin
  rediseñar el protocolo de carga y la gestión de memoria.

**Validador Python y comparador de tokenizer:** implementados con mmap de solo lectura y fixtures sintéticos. CI [run 46191984272](https://github.com/robertosantosx2/LEONES/actions/runs/46191984272) pasa con la suite Python y el comparador exacto tokenizer.json ↔ ASMBIN. Incluye fixtures reales del límite: 1.024 desplazamientos aceptados y 1.025 rechazados tanto por Python como por el CLI NASM. El comparador calcula SHA-256 por bloques para no cargar el ASMBIN completo en RAM.

**Validador NASM inicial:** añadidos `tools/asmbin_validate.asm` y `tests/test_asmbin_validate.asm`. La rutina `asmbin_validate(base, actual_size)` comprueba puntero no nulo, cabecera y tamaño declarado, magic/version/flags, dimensiones, límites Q8, GQA, escalares FP32 positivos y finitos, alineación de 64 bytes, layout canónico del tokenizer, offsets de tokens monótonos, continuidad exacta de capas y tamaño final alineado tras RMSNorm. Recalcula `layer_stride` a partir de las normas y las siete matrices Q8 en orden, con tamaños de fila v1/v2. Recorre las 524288 entradas BPE (8 MiB), valida IDs/ranks y ranuras vacías, y verifica slot Fibonacci y cadenas de sondeo lineal sin huecos ni claves duplicadas, con límite de 1.024 probes (alineado con Python; el exportador upstream aún no impone este límite). Comprueba además los 256 byte-to-token IDs distintos y la unicidad/continuidad global de ranks mediante un bitmap BSS de 64 KiB protegido por lock atómico fail-fast, sin modificar el ASMBIN. El harness comprueba además ABI SysV (callee-saved y stack), un cluster de 130 colisiones con 129 sondeos desplazados y casos negativos de puntero, escalares, layout, tokenizer, byte IDs duplicados, ranks duplicados y ranks con huecos. CI específica [run 46191984272](https://github.com/robertosantosx2/LEONES/actions/runs/46191984272) pasa: pruebas Python, ensamblado/enlace/ejecución del harness, ensamblado `BARE_METAL` con BSS verificado, frontera escalada y exacta 1.024/1.025 en el CLI NASM, smoke test del CLI y builds upstream `FAST_Q8=1/0`.

**CLI para validar un ASMBIN real:** `tools/asmbin_validate_cli.c` abre el archivo en solo lectura, lo mapea con `mmap(PROT_READ)` y llama al guard NASM. Requiere NASM, GCC y el checkout upstream fijado para resolver `constants.inc`:

```bash
UPSTREAM_DIR=/path/to/llm.asm
nasm -f elf64 -I "$UPSTREAM_DIR/shared/" \
  projects/llm.asm-qwen4B/tools/asmbin_validate.asm \
  -o /tmp/asmbin_validate.o
gcc -std=c11 -O2 -Wall -Wextra -Werror -no-pie \
  projects/llm.asm-qwen4B/tools/asmbin_validate_cli.c \
  /tmp/asmbin_validate.o -Wl,-z,noexecstack \
  -o /tmp/asmbin_validate_cli
/tmp/asmbin_validate_cli /path/to/model.asmbin
```

Salida esperada: `ASMBIN_VALID version=2 bytes=...` y exit code 0. Los errores imprimen el código negativo y devuelven exit code 1. El CLI no modifica el archivo.

El comparador `asmbin_tokenizer_check.py` reconstruye con Python estándar la tabla byte-to-token, los offsets/bytes de tokens y la tabla BPE Fibonacci desde el `tokenizer.json` original; exige igualdad byte a byte con el ASMBIN y registra SHA-256 de ambos ficheros. Es una comprobación separada del guard NASM y no modifica ninguno de los dos artefactos.

**Límite explícito:** el guard comprueba la estructura y las invariantes BPE acotadas; el comparador externo comprueba equivalencia byte a byte con `tokenizer.json` cuando se dispone de la fuente original. Ninguno demuestra todos los tamaños internos de cada tensor ni sustituye la auditoría de rangos del loader. La integración en `model_init` está preparada en un patch aislado y compila en CI para Linux/BARE_METAL, pero aún no se ha validado en ejecución con un modelo real. El guard no constituye por sí solo una barrera de seguridad completa ni soporte para modelos nuevos.

**Auditoría NASM:** completada estáticamente para `model_init`, resolución de punteros, cálculo del arena y runtime Multiboot/bump allocator. El upstream permanece intacto; la rutina nueva vive en el subproyecto LEONES.

Seguimiento: [Issue #289 — validador ASMBIN v1/v2](https://github.com/robertosantosx2/LEONES/issues/289).


## 12. Validación runtime en MSI

El patch aislado compila y enlaza en CI, pero la primera validación de carga/generación requiere el MSI. El script
[`run_asmbin_guard_msi.sh`](https://github.com/robertosantosx2/LEONES/blob/ab6b8fc39445d98f6b79c21666e7a593b7145bd6/projects/llm.asm-qwen4B/tools/run_asmbin_guard_msi.sh)
está diseñado para:

- comprobar upstream, PR code commit, blobs y SHA-256 del modelo/tokenizer;
- crear snapshots temporales sin modificar el clone upstream de referencia;
- aplicar el patch, compilar Linux con `FAST_Q8=1` y ejecutar Qwen3-0.6B;
- comprobar rechazo de un ASMBIN truncado y de un rank BPE duplicado;
- verificar que modelo y tokenizer conservan sus hashes;
- ejecutar detached con `nice`/`ionice` y dejar log/estado en `$HOME`.

Cuando la CI del script esté verde, se podrá lanzar desde MSI con:

```bash
curl -fsSL "https://raw.githubusercontent.com/robertosantosx2/LEONES/ab6b8fc39445d98f6b79c21666e7a593b7145bd6/projects/llm.asm-qwen4B/tools/run_asmbin_guard_msi.sh" \
  -o "$HOME/run_asmbin_guard_msi.sh"
chmod 700 "$HOME/run_asmbin_guard_msi.sh"
bash "$HOME/run_asmbin_guard_msi.sh"
```

El script no toca el clone upstream ni el ASMBIN original. PID, log y estado quedan en `$HOME/llm-asm-qwen3-0.6b-guard-msi-20261128.*`.



## Estado consolidado — integración Linux validada en MSI (28-11-2026)

Esta sección prevalece sobre las notas históricas anteriores que describían la integración en `model_init` como pendiente de ejecución local.

- El patch aislado `patches/upstream-model-init-guard.patch` se aplicó en un snapshot temporal del upstream fijado `48feccbfd57cb669440f31ff64958d95bb8b848e`.
- En MSI, el build Linux `FAST_Q8=1` terminó correctamente y Qwen3-0.6B real cargó y generó la salida solicitada `ASMBIN guard accepted.`
- Pruebas negativas: ASMBIN truncado rechazado con exit 2; tabla BPE con rank duplicado rechazada con exit 2.
- Resultado del worker: `PASS`; `VALID_MODEL_EXIT=0`, `TRUNCATED_MODEL_EXIT=2`, `DUPLICATE_RANK_EXIT=2`.
- Rendimiento observado en esta ejecución: prefill 84.44 tok/s y decode 53.19 tok/s con cuatro hilos. Es una medición puntual, no una caracterización estadística.
- SHA-256 del ASMBIN original: `14dc92c18dfd4182be6627558f716b9e7c5ebf9bc657b0ff700304e5a6502796`; tokenizer: `aeb13307a71acd8fe81861d94ad54ab689df773318809eed3cbe794b4492dae4`. Coinciden con los valores fijados por el script.
- El commit del script probado es `809a3dfbf0857df69f8df982d4334ac4492cc206`; sus seis workflows asociados terminaron en `success`.

**Alcance:** se ha demostrado la ruta Linux integrada con el modelo real y el rechazo de los dos artefactos corruptos ensayados. No se ha demostrado arranque QEMU/hardware bare-metal, paridad de logits frente a Hugging Face, validación exhaustiva de cada tensor ni soporte Qwen3-4B. El guard sigue siendo una barrera estructural parcial.

El upstream y el clone de referencia permanecen inmutables. Qwen3-0.6B continúa siendo la regresión funcional obligatoria. Qwen3-4B es el siguiente escalón, pero su descarga/exportación queda condicionada a cerrar el diseño de exportación incremental, el presupuesto de memoria y la inspección de tensores oficiales.


## Inspección previa de checkpoints Safetensors

La herramienta `tools/safetensors_metadata_audit.py` inspecciona `config.json`, el índice de shards y las cabeceras Safetensors sin leer ni mapear el payload de pesos. Comprueba límites de cabecera, dtype, dimensiones, tamaño esperado por tensor, rangos y solapamientos, coherencia del índice y formas de los tensores estándar Qwen3 cuando la configuración aporta todos los campos necesarios.

```bash
python3 projects/llm.asm-qwen4B/tools/safetensors_metadata_audit.py /ruta/al/checkpoint --json
```

La salida identifica explícitamente `metadata_only=true`: no cuantiza ni carga el modelo y no demuestra compatibilidad del exportador o del runtime. Los casos sintéticos cubren archivos monolíticos y fragmentados, rangos inválidos, solapamientos, discrepancias de tamaño, índices inconsistentes, traversal de rutas y formas Qwen3 incorrectas. Esta herramienta es una puerta de inspección previa; todavía no autoriza la descarga/exportación de un checkpoint grande.


## Estimador de recursos Qwen3 / ASMBIN

`tools/qwen3_resource_estimate.py` calcula, a partir de `config.json`, tamaños del layout Q8_0 v1/v2, stride de capa, límite `Q8_MAX_K`, KV-cache FP32 y algunos buffers conocidos. Respeta `head_dim` independiente de `hidden_size / num_attention_heads`, como en el perfil Qwen3-4B auditado.

```bash
python3 projects/llm.asm-qwen4B/tools/qwen3_resource_estimate.py /ruta/config.json --context 512 --scale-dtype fp16 --json
```

La salida etiqueta el tamaño ASMBIN como límite inferior porque no conoce los bytes de tokens del tokenizer; tampoco estima RSS pico del exportador. El límite de memoria runtime excluye activaciones y otros buffers no modelados. No debe interpretarse como garantía de que un modelo quepa en RAM ni como prueba de compatibilidad. El exportador incremental sigue pendiente.


## Diseño de exportación incremental

El diseño previo a implementación está en [DISENO_EXPORTADOR_INCREMENTAL_ASMBIN.md](docs/DISENO_EXPORTADOR_INCREMENTAL_ASMBIN.md). Define acceso por shards, cuantización por chunks con paridad byte a byte frente al exportador upstream, publicación atómica, límites de RSS y pruebas de interrupción. Todavía no es una implementación y no autoriza exportar checkpoints grandes.


**Primer componente del diseño:** `tools/q8_stream_quantize.py` ya cuantiza chunks acotados. CI compara su salida byte a byte con el exportador upstream fijado para escalas FP16/FP32 y chunks concatenados. No es todavía un exportador streaming completo.


**Segundo componente del diseño:** `tools/safetensors_stream_reader.py` valida el inventario y permite leer matrices por chunks BF16/F16/F32 desde shards en mmap de solo lectura, además de vectores de normas. CI cubre lectura monolítica, sharded y conversión. El consumidor debe liberar vistas F32 antes de cerrar el reader. El escritor ASMBIN aún no está implementado.


## Exportación incremental: componentes disponibles

- `tools/safetensors_stream_reader.py`: lectura por chunks de matrices desde Safetensors monolítico o sharded.
- `tools/q8_stream_quantize.py`: cuantización Q8_0 row-split por bloques, con paridad byte a byte frente al exportador upstream.
- `tools/asmbin_stream_tokenizer.py`: escritura secuencial de la sección tokenizer ASMBIN; evita materializar el blob completo de tokens y la sección completa.
- [Diseño y límites actuales](docs/DISENO_EXPORTADOR_INCREMENTAL_ASMBIN.md).

**Exportador secuencial disponible:** `tools/asmbin_stream_writer.py` conecta el reader, el cuantizador y el escritor tokenizer. Escribe embeddings, las siete matrices de cada capa y las normas en el orden canónico; valida el inventario/shapes Qwen3, verifica igualdad de `lm_head` cuando está presente, cierra cada mmap tras consumir el tensor y publica el ASMBIN mediante temporal exclusivo + `fsync` + `os.replace`. Genera un manifiesto con SHA-256 de config, tokenizer, índice/shards y artefacto. Antes de publicar ejecuta el validador Python y el comparador tokenizer; acepta además `--native-validator` para exigir el CLI NASM.

Estado actualizado: el writer acepta embeddings tied y untied; para untied exige `lm_head.weight` y lo escribe en chunks Q8_0 independientes con `off_lm_head` en byte 112 (contrato provisional). Los artefactos tied mantienen `off_lm_head=0` y los bytes 112..127 a cero. CI cubre ambos casos con fixtures sintéticos y comparación del layout tied frente al exportador upstream. El guard NASM valida el LM-head independiente y el patch runtime selecciona el puntero correcto. CI [run 46426857579](https://github.com/robertosantosx2/LEONES/actions/runs/46426857579) pasó el harness nativo untied, el exportador transaccional y builds Linux/bare-metal `FAST_Q8=1/0`. El límite `--max-rss-gib` se comprueba entre fases/chunks, no es un límite impuesto por el kernel. El parser aún carga el JSON completo y mantiene la tabla BPE de 8 MiB en memoria. El payload de un checkpoint real Qwen3-4B ya se exportó y validó en MSI: ASMBIN v2 de 4.284.422.336 bytes, con manifiesto y hashes registrados en el informe técnico. No se ha exportado Qwen3-8B.


### Qwen3-4B: preflight remoto y siguiente paso MSI

Se añadió `tools/hf_safetensors_header_preflight.py`. En CI se inspeccionó la revisión fijada de [Qwen/Qwen3-4B](https://huggingface.co/Qwen/Qwen3-4B): 398 tensores BF16 en tres shards, shapes completos sin missing/mismatches, tied embeddings sin `lm_head.weight`, y tokenizer real con 151.387 merges y máximo desplazamiento BPE 12. Se descargaron únicamente config/index/tokenizer y 45.808 bytes de headers; **0 bytes de payload de pesos**. La revisión exacta, SHA-256 y tamaños constan en la sección 14 del [diseño incremental](docs/DISENO_EXPORTADOR_INCREMENTAL_ASMBIN.md).

Se ejecutó `tools/run_qwen3_4b_msi.sh` en el MSI con la revisión HF fijada. La descarga de los tres shards (~8,04 GB), la auditoría local y la exportación terminaron correctamente. Resultado registrado: `STATUS=PASS`, ASMBIN v2 de 4.284.422.336 bytes, SHA-256 `8d93d50192f834d592b3ac97ad333472d054b38aee9d609356eb57dd050bf7bc`, RSS máximo de 856.731.648 bytes y validación NASM satisfactoria. Se ha ejecutado un smoke test CPU de Qwen3-4B con generación de dos tokens y código de inferencia 0. No acredita todavía calidad semántica, paridad HF ni rendimiento sostenido; véase el informe técnico y el expediente de evidencia.

Última CI específica: [46205233467](https://github.com/robertosantosx2/LEONES/actions/runs/46205233467), ambos jobs PASS. Incluye preflight remoto por HTTP Range, paridad byte a byte del tokenizer y layout sintético contra upstream, validación NASM, 57 tests (2 skips esperados) y builds Linux/bare-metal.

<!-- qwen3-4b-technical-report-link -->
## Informe técnico consolidado

- [Informe técnico Qwen3-4B: arquitectura, herramientas, CI, validaciones MSI,
  hashes, resultados, límites y plan upstream](docs/INFORME_TECNICO_QWEN3_4B_2026-11-29.md)

El informe diferencia los resultados de Qwen3-0.6B ya ejecutados, la exportación
Qwen3-4B exportada y validada estructuralmente; dos ejecuciones reales de inferencia CPU completadas. La segunda valida el cierre end-to-end del runner corregido. La ampliación de validación sigue pendiente.

### Evidencia MSI — 2026-11-29

El expediente reproducible de exportación e inferencia CPU está en
[artifacts/msi-2026-11-29](artifacts/msi-2026-11-29/README.md).
Incluye logs, estados, manifiesto y `SHA256SUMS`; el modelo binario grande
permanece fuera de Git.


## Campaña Qwen3-8B AVX2 vs AVX-VNNI — 2026-12-02

La campaña A/B CPU-only terminó PASS: 2 warmups + 10 pares (20 ejecuciones), contexto 2048,
512 tokens × 2 turnos, cuatro hilos y afinidad CPU 4–7. El resumen agregado registra
AVX2 4.8779/4.3264 tok/s (prefill/decode) y VNNI 4.8242/4.2730 tok/s.
La diferencia emparejada de elapsed tiene IC 95% que cruza cero; el p-value no se calculó.
Se documentan también la paginación, los hashes y el inventario de logs/datos brutos.
**Los ficheros originales del MSI aún deben transferirse** para completar el archivo íntegro.

- [Expediente reproducible y manifiesto de artefactos](artifacts/msi-2026-12-02/qwen3-8b-avx2-vnni/README.md)
- [Runner utilizado](tools/run_qwen3_8b_avx2_vnni_ab_10x512_msi.sh)
- [LEONES PR #303](https://github.com/robertosantosx2/LEONES/pull/303) · [PR #304](https://github.com/robertosantosx2/LEONES/pull/304) · [CI #13](https://github.com/robertosantosx2/LEONES/actions/runs/46825594085)

## Qwen3-8B CPU-only status — 2026-11-30

- Official checkpoint pinned to revision `e8bbd8252970581ea5b08b6a5b3e668adaf3161a`; metadata audit covers 399/399 BF16 tensors across five shards, with no missing or mismatched shapes.
- The independent `lm_head.weight` is in shard 5; embeddings are in shard 1. The metadata-only HTTP Range preflight downloaded 0 bytes of weight payload.
- The provisional ASMBIN contract places the u64 `off_lm_head` at byte 112; tied files keep it zero and preserve bytes 120..127 as reserved zero. Upstream maintainer confirmation is still pending.
- The native NASM guard accepts a synthetic untied fixture and rejects zero, unaligned, noncanonical and out-of-file LM-head layouts. Actions [run 46426857579](https://github.com/robertosantosx2/LEONES/actions/runs/46426857579) passed the native harness, transactional exporter, BPE boundary, quantizer parity, model-init patch application and Linux/bare-metal builds for `FAST_Q8=1/0`.
- The detached MSI metadata-only runner completed `STATUS=PASS`, `EXIT_CODE=0`; it downloaded no model-weight payload. This is not a real export or inference test.
- PR [#299](https://github.com/robertosantosx2/LEONES/pull/299) remains draft; tracking issue [#298](https://github.com/robertosantosx2/LEONES/issues/298) remains open.

**Not yet demonstrated:** real Qwen3-8B export, tied 0.6B/4B byte-for-byte regression on real artifacts, CPU inference, reference-logit parity, memory/RSS behavior under real weights, or performance. Keep the profile `planned`; do not download full weight payloads until the byte-112 contract is confirmed upstream and the next MSI run is explicitly authorized. Execution scope remains CPU-only x86-64/Linux, without GPU, CUDA or accelerators.


## MSI regression and Qwen3-8B preparation

The current branch now includes a real-checkpoint tied regression runner and a pinned Qwen3-8B download/export runner:

- [MSI runbook](docs/QWEN3_8B_MSI_RUNBOOK_2026-11-30.md)
- [Tied real-checkpoint regression](tools/run_qwen3_tied_regression_msi.sh): re-exports the existing Qwen3-4B BF16 checkpoint and requires exact SHA-256 parity with the historical ASMBIN; also runs short CPU inference through the newly patched tied/untied runtime. It also checks pinned Qwen3-0.6B revision `c1899de289a04d12100db370d81485cdf75e47ca`, re-exports it when the source is available, and smoke-tests it if either its source or historical ASMBIN exists.
- [Pinned Qwen3-8B download/export](tools/run_qwen3_8b_download_export_msi.sh): downloads the exact five BF16 shards at the pinned Hugging Face revision, verifies all hashes and metadata, then exports with the streaming writer and native validator. It requires at least 32 GiB free disk and 4 GiB MemAvailable.
- [Guarded Qwen3-8B CPU smoke](tools/run_qwen3_8b_cpu_smoke_msi.sh): after export PASS, applies both runtime patches, builds Linux `FAST_Q8=0`, and runs context 128 / two tokens / four threads, with memory/swap preflight.

**Important:** the 8B downloader is deliberately blocked unless `ALLOW_PROVISIONAL_LM_HEAD_CONTRACT=1` is set. The byte-112 untied-head contract remains provisional pending upstream maintainer confirmation. Neither runner has been executed on the MSI as part of this commit; the first MSI action is the no-download tied regression.
