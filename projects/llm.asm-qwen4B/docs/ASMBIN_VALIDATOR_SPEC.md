# Especificación del validador ASMBIN v1/v2

**Estado:** contrato ASMBIN v1/v2 con LM-head tied/untied; validador Python y guard NASM integrados mediante patch; cobertura sintética untied validada en CI (run 46426857579, PASS)  
**Referencia:** `alesha-pro/llm.asm` commit `48feccbfd57cb669440f31ff64958d95bb8b848e`  
**Propósito:** validar estructura, dimensiones y rangos sobre una región ya mapeada, antes de interpretar tensores o inicializar la inferencia.

Esta especificación describe el layout escrito por `scripts/export_weights.py` y consumido por `shared/transformer.asm`. No es una especificación universal de otros formatos Q8_0.

---

## 1. Reglas generales

- Todas las cantidades enteras se almacenan little-endian.
- Las secciones principales y las matrices comienzan alineadas a 64 bytes.
- El encabezado tiene 128 bytes.
- Las matrices usan Q8_0 row-split.
- El tamaño de fila depende de K y de la versión de escalas.
- Las normas se almacenan como FP32.
- El archivo es mapeable directamente y los offsets del encabezado son relativos al inicio del archivo.

El validador NASM recibe una base ya mapeada y su tamaño real; no sustituye la validación del sistema de archivos ni evita el coste de mapear el archivo. Su responsabilidad es impedir que el loader interprete cabeceras, tokenizer o tensores hasta comprobar los rangos.

El contrato de llamada es SysV x86-64: `RDI=base`, `RSI=actual_size`; devuelve cero o un error negativo. Rechaza base nula y tamaños menores que la cabecera antes de leer campos. Debe usar lecturas acotadas y aritmética con comprobación de overflow. Nunca debe confiar en un offset antes de verificar que cabe dentro del tamaño real del archivo.

`tools/asmbin_validate_cli.c` proporciona un ejecutable Linux de solo lectura: abre, hace `mmap(PROT_READ)`, llama al guard y devuelve un estado de proceso diferenciando archivo válido, ASMBIN inválido y errores de I/O. CI compila/enlaza el CLI y prueba su ruta de rechazo con un archivo truncado; todavía falta ejecutarlo contra el artefacto real Qwen3-0.6B.

## 2. Encabezado de 128 bytes

| Offset | Tipo | Campo |
|---:|---|---|
| 0 | 4 bytes | magic `ASML` |
| 4 | u32 | version: 1 o 2 |
| 8 | u32 | dim |
| 12 | u32 | hidden_dim |
| 16 | u32 | n_layers |
| 20 | u32 | n_heads |
| 24 | u32 | n_kv_heads |
| 28 | u32 | head_dim |
| 32 | u32 | vocab_size |
| 36 | u32 | max_seq_len |
| 40 | f32 | rms_norm_eps |
| 44 | f32 | rope_theta |
| 48 | u32 | eos_1 |
| 52 | u32 | eos_2 |
| 56 | u32 | ht_mask |
| 60 | u32 | flags |
| 64 | u64 | off_tokenizer |
| 72 | u64 | off_embed |
| 80 | u64 | off_layers |
| 88 | u64 | layer_stride |
| 96 | u64 | off_final_norm |
| 104 | u64 | file_size |
| 112 | u64 | off_lm_head (0 si tied; offset independiente si untied) |
| 120 | 8 bytes | reserved, debe ser cero |

Flags conocidos:
- bit 0: tied embeddings.
- bit 1: QK-Norm.
- bit 2: escalas FP16.

Reglas:
- `file_size` debe coincidir con el tamaño real.
- `version=1` usa escalas FP32.
- `version=2` usa escalas FP16 y debe declarar el flag correspondiente.
- Bits no reconocidos deben rechazarse hasta definir su semántica.
- La cabecera debe estar completa antes de leer cualquiera de sus campos.
- Si `TIED_EMB` está activo, `off_lm_head` debe ser cero y la salida reutiliza embeddings.
- Si `TIED_EMB` está desactivado, `off_lm_head` debe ser distinto de cero, estar alineado a 64 bytes y señalar una matriz Q8 independiente `[vocab_size, dim]` situada inmediatamente después de la norma final alineada.
- Los bytes 120..127 permanecen reservados y deben ser cero.

## 3. Restricciones dimensionales mínimas

Para el motor Qwen3 de esta referencia:

- Todas las dimensiones deben ser mayores que cero.
- `q_dim = n_heads * head_dim` (calculado con overflow comprobado).
- `kv_dim = n_kv_heads * head_dim` (calculado con overflow comprobado).
- `n_heads % n_kv_heads == 0`.
- `dim`, `hidden_dim` y `q_dim` deben ser múltiplos de 32, porque son dimensiones K de las matrices cuantizadas. `kv_dim` es una dimensión de filas/salida y no necesita esa restricción por el layout Q8_0.
- `max(dim, hidden_dim, q_dim) <= 16384`, por el buffer Q8 estático.
- `ht_mask == 524287` en esta implementación.
- `n_layers`, `n_heads`, `n_kv_heads`, `head_dim`, `vocab_size` y `max_seq_len` no pueden ser cero.
- Los valores de epsilon y RoPE deben ser finitos y positivos.
- Los tamaños derivados de KV-cache FP32, scores de atención y logits deben calcularse con comprobación de overflow antes de reservar el arena.
- El modelo debe declarar QK-Norm. Puede usar embeddings atados o un LM-head independiente según `TIED_EMB` y `off_lm_head`.

La relación `dim == q_dim` **no es una regla válida para toda la familia**. En Qwen3-4B, `dim=2560` mientras que `q_dim=32×128=4096`. El exportador representa esa diferencia explícitamente en las formas de q_proj y o_proj. El validador no debe imponer igualdad entre dim y q_dim.

La política de aceptación puede ser más estricta para el perfil Qwen3-4B:
`dim=2560, hidden_dim=9728, n_layers=36, n_heads=32, n_kv_heads=8, head_dim=128, vocab_size=151936`.

El validador genérico no debe aceptar automáticamente cualquier arquitectura que casualmente quepa en los buffers.

## 4. Tamaño de fila Q8_0

Para K múltiplo de 32:

- v1: `row_bytes = K + (K/32)*4 = 9K/8`.
- v2: `row_bytes = K + (K/32)*2 = 17K/16`.

Cada matriz `[rows, K]` ocupa `rows * row_bytes(K)`.

Antes de multiplicar, comprobar:
- K múltiplo de 32.
- K <= 16384.
- `rows <= UINT64_MAX / row_bytes`.

## 5. Sección tokenizer

El encabezado de tokenizer ocupa 64 bytes. Sus primeros cuatro campos son u64 relativos al comienzo de la sección:

| Offset | Campo |
|---:|---|
| 0 | off_byte_to_tok |
| 8 | off_tok_offsets |
| 16 | off_tok_bytes |
| 24 | off_merge_ht |

Layout esperado:

1. byte-to-token: 256 × u32 = 1024 bytes.
2. offsets: (vocab_size + 1) × u32.
3. bytes UTF-8 concatenados.
4. tabla BPE: 524288 × 16 = 8.388.608 bytes.

Los sub-offsets son relativos a `off_tokenizer`. Deben ser crecientes, estar dentro de la sección tokenizer y respetar alineación de 64 bytes donde corresponda.

Validaciones del tokenizer:
- Los 256 IDs byte-to-token son menores que vocab_size.
- offsets[0] == 0.
- Los offsets son monótonos no decrecientes.
- El último offset determina el tamaño de tok_bytes.
- La región de bytes no puede salir de la sección.
- Cada entrada de hash vacía se identifica por rank `0xFFFFFFFF`.
- En entradas ocupadas, ambos IDs de la clave y merged_id deben ser menores que vocab_size.
- El número de entradas ocupadas no puede superar 524288.
- La máscara debe coincidir con 524287.

La verificación semántica del vocabulario y los merges contra `tokenizer.json` es una prueba separada; no puede inferirse solo del layout binario.

## 6. Embeddings y capas

### 6.1 Embeddings

Comienzan en `off_embed` y tienen forma:

`[vocab_size, dim]`

Tamaño:

`vocab_size * row_bytes(dim)`

El final de embeddings debe quedar antes o en `off_layers`, con padding de alineación según el exportador.

### 6.2 Una capa Transformer

Cada capa comienza alineada a 64 bytes. El orden es:

1. input_layernorm: dim × FP32.
2. q_norm: head_dim × FP32.
3. k_norm: head_dim × FP32.
4. post_attention_layernorm: dim × FP32.
5. q_proj: [q_dim, dim].
6. k_proj: [kv_dim, dim].
7. v_proj: [kv_dim, dim].
8. o_proj: [dim, q_dim].
9. gate_proj: [hidden_dim, dim].
10. up_proj: [hidden_dim, dim].
11. down_proj: [dim, hidden_dim].

Antes de cada matriz se aplica padding a 64 bytes. Después de la última matriz, el final de capa también se alinea a 64 bytes.

El stride se calcula recorriendo ese layout exacto. El valor calculado debe coincidir con `layer_stride` del encabezado.

La sección completa de capas ocupa:

`n_layers * layer_stride`

Debe caber entre `off_layers` y `off_final_norm`.

### 6.3 Norma final

La norma final comienza en `off_final_norm` y contiene:

`dim * 4 bytes`

Su final alineado es el inicio del LM-head independiente cuando el modelo es untied; para tied, coincide con `file_size`.

### 6.4 LM-head independiente (untied)

Cuando `TIED_EMB` está desactivado, `off_lm_head` señala una matriz Q8 `[vocab_size, dim]`. El offset debe coincidir exactamente con el final alineado de la norma final. El tamaño es `vocab_size * row_bytes(dim)` y el final alineado de esa matriz debe coincidir exactamente con `file_size`. Para tied, `off_lm_head=0` y no existe esta sección adicional.

## 7. Validación de offsets sin overflow

No validar usando únicamente `offset + length <= file_size`, porque la suma puede desbordar.

Usar esta secuencia conceptual:

1. Comprobar `offset <= file_size`.
2. Calcular `remaining = file_size - offset`.
3. Comprobar `length <= remaining`.
4. Solo entonces construir el puntero o leer la región.

Para multiplicaciones:
- comprobar el límite antes de multiplicar.
- usar enteros sin signo de 64 bits con detección de overflow.
- rechazar offsets no alineados.
- rechazar regiones que se solapen o inviertan el orden requerido.

## 8. Pruebas unitarias requeridas

Fixtures pequeños y sintéticos, sin checkpoint real:

1. Encabezado truncado (0, 4, 127 bytes).
2. Magic inválido.
3. Versión desconocida.
4. Flags incompatibles con versión.
5. file_size distinto del tamaño real.
6. Dimensiones cero.
7. n_heads no divisible por n_kv_heads.
8. dim distinto de n_heads × head_dim.
9. K no múltiplo de 32.
10. K superior a Q8_MAX_K.
11. Overflow en rows × row_bytes.
12. Offset fuera del archivo.
13. Secciones solapadas.
14. layer_stride inferior al calculado.
15. Tokenizer sub-offset fuera de su sección.
16. Offsets de tokens no monótonos.
17. Token ID fuera del vocabulario.
18. Tabla BPE con máscara incorrecta.
19. Entrada hash con merged_id inválido.
20. Archivo válido v1.
21. Archivo válido v2.
22. Perfil dimensional sintético Qwen3-0.6B.
23. Perfil dimensional sintético Qwen3-4B.
24. Fixture untied válida con LM-head independiente.
25. Offset LM-head cero, desalineado y no canónico.
26. Extensión LM-head fuera del tamaño real del archivo.

Los fixtures deben ser pequeños: no se debe generar un modelo real de varios gigabytes para probar el parser.

## 9. Integración con el loader NASM

El validador Python es útil para diagnósticos y CI, pero no sustituye las defensas del loader.

La implementación NASM deberá:
- verificar tamaño mínimo antes de leer la cabecera;
- comparar HDR_FILE_SIZE con fstat;
- validar dimensiones y relaciones antes de calcular buffers;
- validar los rangos de todas las secciones;
- detectar overflow en cálculos de tamaños;
- rechazar offsets fuera del mmap;
- validar la máscara de tokenizer y el límite Q8;
- devolver error controlado sin ejecutar el forward pass.

La integración actual se aplica mediante `patches/upstream-model-init-guard.patch`: añade el objeto NASM al build y llama al guard después del mmap, antes de lecturas dependientes de cabecera, cambios globales de modo FP16 o resolución de punteros. En error libera el mmap y devuelve el código negativo. El patch debe seguir aplicándose al snapshot upstream fijado.

---

## 10. Criterio de aceptación

El validador se considera listo cuando:
- todas las pruebas negativas son rechazadas;
- fixtures válidos v1 y v2 son aceptados;
- el perfil Qwen3-0.6B y el perfil Qwen3-4B calculan strides y tamaños coherentes;
- no existen lecturas fuera de límites en el parser;
- los resultados son reproducibles y no dependen de cargar el modelo entero en memoria.

La compatibilidad real con Qwen3-4B seguirá pendiente hasta exportar el checkpoint oficial y verificarlo en el MSI.


---

## 11. Aclaraciones de layout confirmadas contra el exportador fijado

La implementación del validador se contrasta con \`scripts/export_weights.py\` en el commit upstream fijado, no solo con descripciones generales de Q8_0.

- Las filas Q8_0 se almacenan consecutivamente como \`K bytes + escalas\`; **no** se añade padding de 64 bytes entre filas. La alineación de 64 bytes se aplica a los inicios de secciones, matrices y capas.
- El tamaño de la sección tokenizer no aparece como campo independiente en la cabecera. Se obtiene del intervalo \`[off_tokenizer, off_embed)\`; sus sub-offsets y el tamaño fijo de la tabla BPE permiten reconstruir y validar su longitud exacta.
- El exportador escribe un layout canónico: \`off_embed\` sigue al tokenizer alineado; \`off_layers\` sigue a embeddings alineados; cada matriz empieza con \`pad64\`; cada capa termina alineada; \`off_final_norm\` sigue a \`n_layers × layer_stride\`; el archivo termina alineado después de la norma final.
- Los cuatro vectores de normas de cada capa se escriben consecutivamente antes de la primera matriz. El padding se aplica antes de cada matriz, no entre esos cuatro vectores.
- Los IDs de EOS deben pertenecer al vocabulario; los campos reservados de cabecera y tokenizer deben ser cero.
- Para este motor se exige QK-Norm y la máscara BPE fija de 19 bits. Los bits de flags desconocidos se rechazan.

## 12. Implementación inicial y ejecución

Implementación independiente:
\`projects/llm.asm-qwen4B/tools/asmbin_validate.py\`

Pruebas sintéticas:
\`projects/llm.asm-qwen4B/tests/test_asmbin_validate.py\`

Ejecutar desde la raíz del checkout:

\`\`\`bash
python3 -m py_compile \\
  projects/llm.asm-qwen4B/tools/asmbin_validate.py \\
  projects/llm.asm-qwen4B/tests/test_asmbin_validate.py

python3 -m unittest discover \\
  -s projects/llm.asm-qwen4B/tests \\
  -p 'test_*.py' -v

python3 projects/llm.asm-qwen4B/tools/asmbin_validate.py \\
  ruta/al/modelo.asmbin --json
\`\`\`

El CLI abre el artefacto con mmap de solo lectura y no materializa los pesos en RAM. Devuelve código 0 para un archivo válido y código 2 para un archivo inválido o inaccesible.

La primera batería contiene fixtures sintéticos mínimos para v1 y v2, cabeceras truncadas, magic/version/flags, tamaño declarado, dimensiones, límites Q8, offsets, stride, token IDs, offsets de tokens y tabla BPE. Los perfiles dimensionales 0.6B y 4B se prueban sin crear artefactos de varios GiB.

**Límite de esta fase:** el validador Python no sustituye las comprobaciones del loader NASM. Tampoco demuestra paridad numérica, tokenización semántica frente a Hugging Face ni compatibilidad real de un checkpoint.


El validador admite ambos layouts: tied (`TIED_EMB=1`, `off_lm_head=0`) y untied (`TIED_EMB=0`, `off_lm_head` canónico). La cobertura nativa de LM-head untied se añadió al harness y pasó en CI: [run 46426857579](https://github.com/robertosantosx2/LEONES/actions/runs/46426857579), incluido el harness nativo y los builds Linux/bare-metal con `FAST_Q8=1/0`. La multiplicación de `2 × n_layers × max_seq_len × kv_dim × 4` (KV-cache K+V FP32), `n_heads × max_seq_len × 4` (scores) y `vocab_size × 4` (logits) se comprueba contra uint64.


## Validador NASM de primera etapa

El módulo `tools/asmbin_validate.asm` expone `asmbin_validate(base, actual_size)` y devuelve cero o un código negativo. El patch `upstream-model-init-guard.patch` lo integra en `model_init` antes de interpretar el contenido mapeado. El guard valida estructura, tokenizer/BPE, límites de secciones, tied/untied LM-head y final exacto del archivo; no reemplaza la validación semántica del tokenizer ni la comprobación tensor a tensor.

El harness `tests/test_asmbin_validate.asm` construye un artefacto sintético mínimo y acepta fixtures canónicos v1 y v2 con tamaños y offsets específicos de cada versión. También prueba magic/version/flags, truncamiento, tamaño declarado, offsets de embeddings, alineación de secciones y stride, continuidad entre capas y norma final, sub-offset tokenizer mínimo, máscara BPE, EOS, límite Q8 de q_dim, max_seq_len, bytes reservados y divisibilidad GQA.

CI confirmada: run [45981103975](https://github.com/robertosantosx2/LEONES/actions/runs/45981103975). Los 20 tests Python pasan; el harness NASM se ensambla, enlaza y ejecuta con exit code 0; upstream compila con `FAST_Q8=1` y `FAST_Q8=0`. También pasan los gates de regresión V1, runtime-v1.1, RC4 y el gate completo del repositorio.

El contrato NASM es SysV x86-64: `RDI=base`, `RSI=actual_size`; devuelve cero o un error negativo, rechaza base nula antes de leer la cabecera y preserva registros callee-saved y stack. Los escalares FP32 `rms_norm_eps` y `rope_theta` deben ser positivos y finitos.

El guard NASM comprueba alineación de 64 bytes para secciones principales, inicio tokenizer en 128, final exacto de embeddings alineado, continuidad exacta de capas y tamaño total alineado tras RMSNorm. Recalcula `layer_stride` desde los cuatro vectores de normas y las siete matrices Q8 en el orden del exportador, usando row-bytes distintos para v1/v2, y rechaza un stride declarado distinto.

En tokenizer valida los sub-offsets canónicos (`byte_to_tok=64`, `token_offsets=1088`), bytes reservados cero, límites de las 256 entradas byte-to-token, tamaño y monotonicidad de `token_offsets`, el límite derivado del último token y el rango completo de la tabla de 524288 entradas (8 MiB), incluida la longitud exacta de la sección. Recorre la tabla BPE y valida que los IDs izquierdo/derecho y merged, y los ranks ocupados, estén dentro del vocabulario; las entradas vacías deben tener key e ID cero y existir al menos una ranura vacía. También recalcula el slot Fibonacci y comprueba que cada entrada ocupada sea alcanzable mediante sondeo lineal sin huecos ni claves duplicadas en la cadena.

**Política de coste:** la cadena de sondeo se limita por `BPE_MAX_PROBE` (1024 por defecto). El guard comprueba unicidad y continuidad global de ranks mediante bitmap acotado; no comprueba la relación semántica entre merges, piezas y tokenizer original.

El harness usa fixtures sintéticos canónicos v1/v2, un cluster de colisión válido y casos negativos para punteros nulos, ABI, escalares FP32, stride incorrecto, sub-offsets, byte IDs, offsets no monótonos, BPE IDs/ranks, claves duplicadas, cadenas rotas y secciones fuera del archivo. La batería ampliada añade LM-head untied válido, offset cero, offset desalineado, offset alineado no canónico y extensión fuera del tamaño real del archivo.

Sigue siendo una validación estructural, no una prueba semántica ni numérica: no comprueba el contenido de cada tensor frente al checkpoint, la equivalencia del tokenizer frente a Hugging Face ni la paridad de logits. La unicidad y continuidad global de ranks sí se comprueban mediante bitmap acotado.
