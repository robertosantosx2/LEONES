# Diseño del exportador incremental Safetensors → ASMBIN

**Estado:** diseño previo a implementación; no exporta modelos todavía.  
**Upstream auditado:** `alesha-pro/llm.asm@48feccbfd57cb669440f31ff64958d95bb8b848e`.  
**Objetivo:** eliminar las asignaciones de memoria proporcionales al tamaño completo de cada tensor del exportador actual y admitir checkpoints Safetensors fragmentados.

## 1. Problema observado

El exportador upstream actual:
- abre exclusivamente `model.safetensors`; no resuelve `model.safetensors.index.json`;
- lee cada tensor completo con `read()`;
- convierte BF16 a FP32 mediante arrays intermedios;
- cuantiza matrices completas y concatena los pesos y escalas de todas las filas antes de escribir;
- construye el tokenizer completo en memoria.

En embeddings grandes, el pico puede multiplicar el tamaño del tensor y no se puede deducir con rigor a partir del tamaño final del ASMBIN. No se debe ejecutar este exportador sin medir primero RSS y disponer de margen.

## 2. Contratos de entrada

La implementación nueva debe consumir:
1. `config.json` fijado por SHA-256.
2. `model.safetensors` o `model.safetensors.index.json` con todos sus shards.
3. `tokenizer.json` fijado por SHA-256.
4. Inventario producido por `safetensors_metadata_audit.py`.

No debe descargar archivos ni resolver revisiones mutables. El caller proporciona un directorio ya disponible. Los ficheros de entrada son de solo lectura y nunca se modifican.

Antes de escribir:
- validar todos los headers, rangos, dtypes, shapes e índice;
- verificar que las formas requeridas coinciden con el perfil Qwen3 soportado;
- rechazar pesos no tied, tensores ausentes, capas no estándar, dtypes no soportados o K fuera de `Q8_MAX_K`;
- estimar bytes de salida y espacio libre requerido con margen explícito.

## 3. Acceso acotado a Safetensors

- Parsear los headers una vez y construir un mapa tensor → shard, offset, dtype y shape.
- Abrir shards en modo solo lectura y usar `mmap.ACCESS_READ` o lecturas por rango.
- Convertir solo un bloque de filas por iteración; no crear un ndarray FP32 del tensor completo.
- No mantener simultáneamente vistas/temporales de tensores de capas diferentes.
- Cerrar mappings y descriptores al terminar cada fase; no conservar referencias a vistas después de cerrar el mapping.

El índice debe ser exacto: cada tensor aparece una vez y su shard coincide con `weight_map`.

## 4. Cuantización Q8_0 por bloques

Para una matriz [M,K], procesar un número configurable de filas por chunk:
1. Leer las filas desde el shard.
2. Convertir solo ese chunk a FP32; BF16 se convierte preservando el bit pattern actual del exportador.
3. Reorganizar en bloques de 32 elementos por fila.
4. Calcular `amax`, escala `amax/127` y cuantizar con redondeo ties-to-even equivalente a `numpy.rint`.
5. Para ASMBIN v2, redondear primero la escala a FP16 y usar esa escala FP16 expandida a FP32 para calcular los int8, igual que el exportador actual.
6. Escribir inmediatamente el chunk empaquetado como [K bytes int8][K/32 escalas] por fila.
7. Liberar los temporales antes del siguiente chunk.

La prueba de paridad debe comparar byte a byte la salida de esta cuantización con `quantize_matrix_q8_0_row_split` del exportador upstream para fixtures BF16/F16/F32, filas parciales y valores de borde (cero, máximos, negativos, empates de redondeo y escalas subnormales FP16).

## 5. Escritura ASMBIN

Mantener exactamente el layout upstream:
- cabecera de 128 bytes reservada al principio;
- tokenizer v1/v2 en su posición canónica;
- embeddings Q8_0;
- capas con cuatro vectores RMSNorm FP32 y siete matrices Q8_0 en el orden existente;
- norma final FP32;
- alineación de 64 bytes y strides iguales entre capas.

La escritura es secuencial. Los offsets y tamaños se calculan con aritmética comprobada antes de escribir cada región. No introducir cambios de formato en este paso.

## 6. Tokenizer

En la primera versión, reutilizar la semántica exacta de `build_tokenizer_blob`, pero evitar copias innecesarias:
- validar el JSON y la correspondencia vocabulario/IDs;
- reconstruir byte-to-token, offsets, bytes y tabla BPE;
- medir y limitar memoria del tokenizer;
- exigir `max_probe <= 1024` antes de publicar;
- ejecutar `asmbin_tokenizer_check.py` contra el JSON original tras exportar.

La medición de otros tokenizers oficiales queda como tarea independiente; no elevar el límite por conveniencia.

## 7. Publicación transaccional

- Crear un temporal exclusivo en el mismo filesystem que el destino.
- Escribir cabecera provisional y todas las secciones.
- Hacer flush + fsync.
- Completar la cabecera con offsets/tamaños definitivos.
- Validar el temporal con el validador Python y CLI NASM.
- Comparar tokenizer semánticamente con el JSON fuente.
- Calcular SHA-256 por bloques y guardar manifiesto con hashes de entradas/salida, revisión, perfil, parámetros, tiempo y RSS pico.
- Hacer fsync del directorio y `os.replace` atómico solo tras todos los gates.
- Ante cualquier error, conservar el destino anterior y borrar el temporal; nunca dejar un parcial con nombre final.

La reanudación tras interrupción queda fuera de la primera versión; el comportamiento inicial será abortar limpiamente y permitir reiniciar.

## 8. Presupuesto de memoria y observabilidad

El parámetro `--chunk-rows` determina el máximo de filas convertidas por iteración. El presupuesto debe incluir:
- chunk fuente y conversión FP32;
- arrays de amax/escalas;
- pesos int8 y escalas empaquetadas;
- buffers de escritura y tokenizer;
- runtime Python/NumPy y margen de seguridad.

Registrar RSS máximo real, memoria disponible antes/después, swap, bytes leídos/escritos, duración por tensor y espacio libre. No inferir RSS a partir de VMS ni del tamaño de archivo.

La herramienta debe admitir un límite `--max-rss-gib` y abortar antes de iniciar el siguiente chunk si se supera. El límite no sustituye al margen de seguridad del sistema.

## 9. Pruebas y criterios de aceptación

1. Paridad byte a byte con el cuantizador upstream para fixtures pequeños.
2. Salida ASMBIN idéntica entre lectura monolítica y sharded.
3. Rechazo de shard ausente, índice inconsistente, dtype/shape no soportado, overflow, rango inválido y tensor ausente.
4. Abortos simulados durante tokenizer, embeddings y capas: no publicar el archivo final ni modificar uno previo.
5. Validación Python + NASM del artefacto producido.
6. Comparación semántica tokenizer JSON ↔ ASMBIN.
7. Prueba de memoria con chunks de tamaño acotado; documentar RSS máximo observado.
8. Regresión de Qwen3-0.6B preservada antes de cualquier modelo grande.

**No se solicita todavía el MSI ni se descarga Qwen3-4B.** Primero se implementan fixtures, paridad de cuantización, publicación atómica y límites de memoria. El primer checkpoint real se elige y fija solo después de que esos tests pasen.


## 10. Primer componente implementado: cuantizador por chunks

Se añadió `tools/q8_stream_quantize.py`, que cuantiza un bloque acotado de filas y devuelve el layout Q8_0 row-split. No lee Safetensors ni escribe ASMBIN; el llamador debe limitar explícitamente el número de filas.

La prueba `tests/test_streaming_quantizer_parity.py` importa el exportador upstream fijado y compara:
- cuantización FP16 y FP32 byte a byte;
- concatenación de chunks de seis filas frente a cuantización del tensor fixture completo;
- rechazo de dimensiones y K fuera de contrato.

CI [46196779827](https://github.com/robertosantosx2/LEONES/actions/runs/46196779827): las tres pruebas de paridad con el exportador upstream pasan. Esto valida el primer bloque matemático, no el lector Safetensors por rangos, el escritor incremental ni la memoria pico total.


## 11. Segundo componente implementado: lector Safetensors por filas

Se añadió `tools/safetensors_stream_reader.py`. Primero ejecuta la auditoría completa de metadatos/índice; después abre shards en modo solo lectura y crea mappings `ACCESS_READ` bajo demanda. Expone:
- `iter_rows(name, chunk_rows)` para matrices 2D BF16/F16/F32, entregando bloques FP32 acotados;
- conversión BF16 por chunk preservando el bit pattern;
- `read_vector_f32(name)` para vectores de normas pequeños;
- soporte de `model.safetensors` y de múltiples shards con `weight_map`.

CI [46197165319](https://github.com/robertosantosx2/LEONES/actions/runs/46197165319) pasa tres pruebas del lector: decodificación por chunks BF16/F16/F32, lectura sharded + vector y rechazo de iteración sobre tensores que no son matrices. La misma CI mantiene las tres pruebas de paridad del cuantizador y los builds/harness existentes.

**Contrato de vida útil:** los arrays F32 entregados por `iter_rows` son vistas del mmap; el consumidor debe terminar de usarlos y liberar referencias antes de cerrar el reader. Los bloques BF16/F16 se convierten a arrays FP32 propios. El escritor ASMBIN, la publicación atómica y la medición RSS siguen pendientes.


## 12. Primer escritor secuencial: tokenizer ASMBIN

Se añadió `tools/asmbin_stream_tokenizer.py`. La función `write_tokenizer_section` escribe la sección canónica directamente sobre un flujo binario ya posicionado en un offset múltiplo de 64:
- reserva y completa el encabezado interno de 64 bytes;
- emite `byte_to_tok`, offsets little-endian, bytes de cada token y la tabla BPE Fibonacci de 524.288 entradas;
- no crea el blob concatenado de bytes de tokens ni una copia completa de la sección;
- impone el límite de 1.024 desplazamientos, deja al menos un slot hash vacío y rechaza claves BPE duplicadas;
- informa tamaño de sección, bytes de tokens, merges y máximo desplazamiento observado.

**Límite de memoria explícito:** esta primera pieza todavía carga el JSON completo con `json.load`, conserva el mapa de vocabulario y la lista de bytes individuales por token, y construye en RAM la tabla BPE fija (8 MiB). Por tanto, es escritura secuencial de salida, no un parser JSON incremental ni una garantía de RSS acotado. La medición y el límite RSS del proceso completo siguen pendientes.

La prueba `tests/test_asmbin_stream_tokenizer.py` compara byte a byte los cuatro subbloques emitidos con el constructor independiente `asmbin_tokenizer_check.build_expected`, además de probar rechazo de offsets iniciales desalineados, byte tokens ausentes y colisiones BPE que superan un límite de desplazamiento configurado. La CI [46203078464](https://github.com/robertosantosx2/LEONES/actions/runs/46203078464) termina con ambos jobs PASS: 53 tests sintéticos (2 skips esperados), tres pruebas de paridad del cuantizador upstream, tres pruebas del lector Safetensors, harness/CLI NASM y builds Linux/BARE_METAL `FAST_Q8=1/0`.

**No es todavía el exportador ASMBIN completo:** embeddings, matrices de capas, normas, transacción temporal/atómica, manifiesto y RSS deben integrarse después sobre este primitivo.


## 13. Escritor secuencial ASMBIN integrado

Se implementó `tools/asmbin_stream_writer.py` como primera versión funcional del exportador para Qwen3 denso. Conecta el reader Safetensors, el cuantizador Q8 por chunks y el escritor de tokenizer. El orden de salida es:
1. cabecera ASMBIN reservada de 128 bytes;
2. sección tokenizer canónica;
3. embeddings Q8;
4. capas en orden, con cuatro vectores RMSNorm FP32 y las siete matrices Q8 alineadas a 64 bytes;
5. RMSNorm final y tamaño total alineado;
6. cabecera final completada al principio del temporal.

Antes de escribir comprueba arquitectura/configuración Qwen3, shapes e inventario exacto de tensores, compatibilidad Q8, tied embeddings y rango de contexto. Si `lm_head.weight` existe, compara por chunks con embeddings y exige igualdad exacta en FP32. Rechaza dtypes distintos de BF16/F16/F32, pesos no ligados y dimensiones fuera del contrato actual.

La escritura usa un temporal exclusivo en el mismo directorio del destino. Completa el fichero, hace `flush/fsync`, valida el temporal con el validador Python, compara tokenizer JSON ↔ ASMBIN y, si se proporciona `--native-validator`, exige también exit 0 del CLI NASM. Después calcula SHA-256 por bloques para config, tokenizer, índice Safetensors cuando existe, shards y ASMBIN; escribe un manifiesto lateral; publica el ASMBIN con `os.replace` y sincroniza el directorio. Un fallo previo a la publicación elimina el temporal y conserva el artefacto final anterior.

El reader añade `release_tensor(name)`: el escritor cierra cada mmap de shard al terminar el tensor, evitando acumular vistas residentes al recorrer checkpoints sharded. Si una excepción conserva temporalmente una vista F32 en su traceback, la liberación se difiere sin enmascarar el error original; el descriptor del shard se cierra y la vista gobierna la vida restante del mmap.

**Control de memoria:** `--max-rss-gib` (por defecto 8 GiB) compara el high-water RSS del proceso con el límite antes de chunks y al terminar fases de exportación/validación. No es un límite impuesto por el kernel ni una garantía absoluta entre dos comprobaciones. El tokenizer JSON aún se carga completo con `json.load`, y la tabla BPE de 8 MiB se construye en RAM. La lectura de tensores sí es por chunks y las mappings se liberan por tensor.

### Pruebas y estado de validación

El fixture Qwen3 sintético cubre exportación v2 FP16, validación Python, comparación exacta del tokenizer, manifiesto, validación NASM real mediante CLI y preservación del destino ante abortos inyectados durante tokenizer, embeddings y matrices de capa. También cubre límite RSS y rechazo de embeddings ligados distintos. El reader prueba lectura monolítica/sharded, vectores, cierre normal y liberación diferida de mmap con vistas F32 vivas.

La CI [46204087223](https://github.com/robertosantosx2/LEONES/actions/runs/46204087223) termina con ambos jobs PASS:
- suite sintética: 54 tests, 2 skips esperados;
- cuantizador: 3 pruebas de paridad byte a byte frente al exportador upstream fijado;
- reader: 5 pruebas de chunks, shards y ciclo de vida mmap;
- writer: 8 pruebas, incluyendo exportación ASMBIN v1/v2, validadores Python/NASM, tied embeddings, rechazo de NaN/Inf, límite RSS y abortos simulados durante tokenizer, embeddings y capas;
- paridad completa: tokenizer blob, embeddings, cuatro normas, siete matrices y final norm del checkpoint sintético coinciden byte a byte con el exportador upstream fijado;
- harness NASM, CLI, frontera BPE y builds Linux/BARE_METAL `FAST_Q8=1/0`.

### Límites antes de Qwen3-4B real

Esta CI usa un checkpoint sintético pequeño en F32. No demuestra todavía paridad de bytes de todas las matrices Q8 frente a un exportador upstream completo sobre un checkpoint oficial, ni logits, inferencia o consumo RSS real con Qwen3-4B. El writer no se debe usar aún para exportar un checkpoint grande. Próximas puertas:
1. auditar un checkpoint oficial Qwen3-4B sin descargarlo en MSI si la metadata puede obtenerse en GitHub/Hugging Face;
2. comparar el layout completo y cuantización tensor por tensor contra el exportador upstream fijado;
3. validar shards, tied embeddings y nombres reales de tensores del checkpoint;
4. hacer una exportación controlada y medida solo cuando las puertas anteriores estén verdes;
5. ejecutar Python + NASM y revisar manifiesto, hashes, RSS pico y preservación del destino.

Comando de referencia (requiere checkpoint ya disponible y CLI NASM compilado):

```bash
python3 projects/llm.asm-qwen4B/tools/asmbin_stream_writer.py /ruta/checkpoint \
  --out /ruta/salida/model.asmbin \
  --max-seq-len 4096 --chunk-rows 64 --max-rss-gib 8 \
  --native-validator /ruta/asmbin_validate_cli
```

No descarga pesos, no modifica el checkpoint de entrada y rechaza destinos dentro del directorio del checkpoint. No modifica el clone upstream de referencia.


## 14. Preflight remoto real del Qwen3-4B oficial

Se implementó tools/hf_safetensors_header_preflight.py y se ejecutó en GitHub Actions contra [Qwen/Qwen3-4B](https://huggingface.co/Qwen/Qwen3-4B), usando su [config.json](https://huggingface.co/Qwen/Qwen3-4B/blob/main/config.json) y [model.safetensors.index.json](https://huggingface.co/Qwen/Qwen3-4B/blob/main/model.safetensors.index.json) con HTTP Range. El script obtiene config/index/tokenizer y solo el prefijo de 8 bytes + JSON header de cada shard; crea archivos sparse temporales y reutiliza inspect_model. Si el servidor no honra Range con HTTP 206 y Content-Range, aborta antes de leer el cuerpo para evitar descargar accidentalmente un shard entero.

Resultado de CI [46204668886](https://github.com/robertosantosx2/LEONES/actions/runs/46204668886):

- Repo/revisión: Qwen/Qwen3-4B@1cfa9a7208912126459214e8b04321603b3df60c.
- Config SHA-256: 8ba006f74fecfaaeb392872a60f4a480e7ec9860153d2e1b769ec81f9a147f8a.
- Index SHA-256: 6dc0981b8829fead746441f68f38f24c5ca4a3a66351f652c26c6df0efc43ab2.
- Tokenizer SHA-256: aeb13307a71acd8fe81861d94ad54ab689df773318809eed3cbe794b4492dae4.
- Inventario: **398 tensores**, todos BF16; 174 en shard 1, 219 en shard 2 y 5 en shard 3.
- Auditoría: shape_audit.checked=true, cero missing, cero mismatches; lm_head.weight ausente, coherente con tie_word_embeddings=true.
- Shards:
  - model-00001-of-00003.safetensors: 3.957.900.840 bytes; header 20.008 bytes.
  - model-00002-of-00003.safetensors: 3.987.450.520 bytes; header 25.240 bytes.
  - model-00003-of-00003.safetensors: 99.630.640 bytes; header 560 bytes.
- Payload declarado/validado por headers: 8.044.936.192 bytes. Tamaño de los tres ficheros: 8.044.982.000 bytes; la diferencia de 45.808 bytes coincide con los tres headers.
- Tokenizer real: 151.387 merges, 976.309 bytes de token strings, sección ASMBIN 9.973.824 bytes, máximo desplazamiento BPE **12**.
- Transferencia de pesos: **0 bytes**. Se descargaron 45.808 bytes de headers, 33.545 bytes de config+index y 11.422.654 bytes de tokenizer.

La configuración oficial confirma hidden_size=2560, intermediate_size=9728, 36 capas, 32 cabezas, 8 KV heads y head_dim=128. Los K Q8 son 2560/4096/9728, con row strides 2720/4352/10336; todos son múltiplos de 32 y están por debajo de 16384. La estimación v2 del archivo completo es un límite inferior de **4.283.446.016 bytes (~3,99 GiB)**, excluyendo los bytes de token strings.

### Puerta MSI preparada

Se añadió tools/run_qwen3_4b_msi.sh. **No se ha ejecutado ni se han descargado pesos en el MSI.** Cuando se ejecute en el worktree limpio de la rama esperada, el script:

1. comprueba rama/limpieza, commit upstream fijado, hf, NASM/GCC, al menos 16 GiB libres y 6 GiB MemAvailable;
2. descarga en primer plano, con progreso, los tres shards y archivos auxiliares de la revisión SHA fijada;
3. verifica SHA de config/index/tokenizer, tamaños de shards y SHA de los headers contra el preflight remoto;
4. vuelve a auditar localmente los 398 tensores y compila el validador NASM;
5. lanza el exportador en segundo plano con nice -n 10, ionice -c 2 -n 7, chunks de 64 filas y límite RSS de 4 GiB;
6. deja PID, log, state, manifiesto y SHA-256 para revisión.

El script no elimina archivos y no sobrescribe un ASMBIN existente salvo que se establezca explícitamente ALLOW_OVERWRITE=1. Requiere el CLI hf y el clone upstream local en $HOME/leones-work/llm.asm-qwen4B-reference (o LLM_ASM_UPSTREAM_DIR).

**Conclusión:** la metadata real, los tres headers, el tokenizer y la paridad sintética completa del escritor están validados en GitHub. La siguiente prueba ya requiere el MSI y los 8,04 GB de pesos BF16; después habrá que revisar RSS, manifiesto, ASMBIN final y, en una fase separada, inferencia real.
