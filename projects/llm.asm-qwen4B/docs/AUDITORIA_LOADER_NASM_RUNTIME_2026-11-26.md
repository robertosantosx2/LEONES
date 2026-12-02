# Auditoría del loader NASM y runtime bare-metal

**Proyecto:** llm.asm-qwen4B  
**Upstream:** `alesha-pro/llm.asm`  
**Commit auditado:** `48feccbfd57cb669440f31ff64958d95bb8b848e`  
**Fecha:** 26 de noviembre de 2026  
**Método:** inspección estática de código fuente remoto fijado; sin compilación ni ejecución.

## 1. Archivos y rutas revisados

- `shared/transformer.asm`: `model_init`, resolución de punteros, cálculo y asignación del arena.
- `shared/constants.inc`: encabezado ASMBIN, offsets y estructura del contexto.
- `01-qwen3-inference/main.asm`: adquisición del tamaño real mediante `fstat` y llamada a `model_init`.
- `02-baremetal-os/kernel.asm`: lectura de los límites del módulo Multiboot y llamada al loader.
- `02-baremetal-os/runtime.asm`: `mem_init` y `sys_mmap_anon`.
- `02-baremetal-os/os_constants.inc`: offsets de Multiboot 1.

## 2. Hallazgo crítico: el tamaño del archivo no se valida dentro de model_init

La ruta Linux obtiene el tamaño mediante `fstat` y lo conserva en `r14`; la ruta bare-metal recibe el tamaño del módulo en `rsi`. Sin embargo, después de establecer `r15` como base y `r14` como tamaño, `model_init` comienza leyendo magic/version del encabezado y continúa leyendo campos sin una comprobación visible de que:

- `r14 >= 128` antes de leer el encabezado completo.
- `HDR_FILE_SIZE == r14`.
- El tamaño declarado no exceda el tamaño real.
- Los offsets y regiones de cada sección estén dentro de `[r15, r15+r14)`.

La ruta Linux mapea el archivo completo, pero mmap no valida semánticamente las lecturas posteriores: acceder a páginas más allá del final del archivo puede provocar SIGBUS. En bare-metal, una lectura fuera del módulo puede acceder a memoria física ajena al artefacto.

**Consecuencia:** el tamaño obtenido por el sistema operativo o el bootloader no constituye por sí mismo una validación del formato. La defensa debe residir en `model_init`, antes de cualquier lectura dependiente de offsets.

## 3. Hallazgo crítico: resolución de punteros sin validación previa

El loader lee `HDR_OFF_TOKENIZER`, suma la base y lee inmediatamente los sub-offsets `TOKH_OFF_B2T`, `TOKH_OFF_OFFSETS`, `TOKH_OFF_BYTES` y `TOKH_OFF_HT`. Hace lo mismo para embeddings, capas y norma final.

No se observan comprobaciones previas de rango para esas lecturas ni para las regiones a las que apuntan. La suma base + offset tampoco está protegida por una comprobación de overflow y límite.

El loader debe validar con aritmética de resta, evitando comprobar una suma que ya pudiera desbordar:

1. `offset <= file_size`.
2. `length <= file_size - offset`.
3. Solo después formar el puntero base + offset.

El encabezado tiene 128 bytes. Los subheaders y tablas deben comprobarse antes de leer sus campos, no después de haber construido punteros.

## 4. Hallazgo crítico: dimensiones y tamaños derivados sin validación suficiente

El loader copia dimensiones de 32 bits a registros de 64 bits y calcula:

- `q_dim = n_heads * head_dim`.
- `kv_dim = n_kv_heads * head_dim`.
- Tamaños de buffers de activación.
- Scores de atención.
- KV-cache proporcional a capas × contexto × kv_dim × sizeof(float).
- Tamaño total del arena.

La revisión no encontró una fase de validación completa previa a estos cálculos que garantice dimensiones positivas, relaciones válidas, límites del kernel Q8 y ausencia de overflow en cada producto/suma.

Requisitos mínimos antes de reservar memoria o resolver datos del modelo:

- Dimensiones y contexto positivos.
- `n_heads % n_kv_heads == 0`, con ambos valores no nulos.
- `head_dim` compatible con RoPE.
- Dimensiones K de matrices múltiplos de 32 y no superiores a `Q8_MAX_K`.
- `n_layers`, vocabulario y contexto acotados por límites explícitos.
- Multiplicaciones y acumulaciones verificadas antes de aceptar cada tamaño.
- Rechazo de valores que no puedan representarse en el tamaño de arena o en el espacio de direcciones admitido.

No imponer `dim == q_dim`: Qwen3-4B tiene dim 2560 y q_dim 4096.

## 5. Coherencia del layout de capas

El loader lee `HDR_LAYER_STRIDE` y `HDR_OFF_LAYERS`, pero no se observa una verificación previa que demuestre que:

- El stride declarado sea al menos el tamaño calculado de una capa.
- `n_layers * layer_stride` quepa dentro del archivo sin overflow.
- La región de capas no solape tokenizer, embeddings o norma final.
- El orden y tamaños de matrices/normas coincidan con el layout de la versión.

La defensa debe validar el tamaño mínimo requerido por capa, el producto por número de capas y la región completa, manteniendo compatibilidad exacta con el layout canónico del exportador.

## 6. Runtime bare-metal: parser de mapa Multiboot insuficientemente acotado

En `02-baremetal-os/runtime.asm:mem_init`, la ruta de mmap:

- Lee `MBI_MMAP_ADDR` y `MBI_MMAP_LENGTH` y calcula el final del buffer.
- Lee campos de cada entrada, incluido el tipo en `[rbx+20]`.
- Avanza con `entry_size + 4`.

En el código revisado no aparecen comprobaciones suficientes de que cada entrada tenga al menos los campos consumidos, que el tamaño de entrada quepa en los bytes restantes, que el puntero avance sin overflow y que el recorrido termine exactamente dentro del buffer declarado. Una entrada truncada o malformada podría causar lecturas fuera del mapa o un bucle/avance incorrecto.

También se acumulan longitudes y se forman finales de regiones mediante sumas sin comprobaciones explícitas de overflow. El parser debe validar la estructura completa del mapa antes de usar una región como RAM utilizable.

## 7. Runtime bare-metal: límites del allocator

En `sys_mmap_anon`, el allocator alinea el puntero actual y el tamaño sumando 63, calcula el final mediante suma y lo compara con `g_heap_end`. No se observan comprobaciones de overflow para esas operaciones ni rechazo explícito de tamaño cero.

El endurecimiento debe comprobar:
- Heap inicializado y coherencia `heap_base <= heap_cur <= heap_end`.
- Alineación sin overflow.
- Tamaño alineado sin overflow.
- Capacidad mediante resta (`aligned_size <= heap_end - aligned_start`) antes de formar el final.
- Estado consistente ante fallo, sin modificar `g_heap_cur`.

Este endurecimiento es importante para que un tamaño de arena derivado de un encabezado inválido no pueda corromper el allocator.

## 8. Orden de validación recomendado

La implementación nativa debe seguir un orden estricto y no tocar datos dependientes de offsets antes de validar sus rangos:

1. Validar tamaño mínimo del archivo/módulo y cabecera completa.
2. Validar magic, versión, flags conocidos y coherencia versión/flags.
3. Validar tamaño declarado frente al tamaño real.
4. Validar dimensiones y relaciones, con límites compatibles con el kernel.
5. Validar offsets de secciones, orden, alineación y ausencia de solapamientos.
6. Calcular tamaños esperados con comprobación de overflow.
7. Validar stride y región completa de capas.
8. Validar header/subregiones/tokenizer y tablas BPE.
9. Solo entonces resolver punteros y calcular/reservar el arena.
10. Mantener errores de carga diferenciados y asegurar que el fallo no deje un contexto parcialmente inicializado.

El validador Python independiente sigue siendo una defensa y herramienta de diagnóstico, pero no sustituye estas comprobaciones dentro del binario NASM.

## 9. Plan de implementación y pruebas

### Fase A — especificación y límites
- Definir constantes máximas y relaciones válidas compartidas entre pruebas y loader.
- Documentar cada fórmula de tamaño del layout v1/v2.
- Diseñar helpers NASM para comprobaciones de rango y overflow, respetando ABI y registros preservados.

### Fase B — loader Linux
- Añadir validación antes de cualquier lectura fuera de los 128 bytes garantizados.
- Validar el archivo real obtenido por `fstat`.
- Rechazar artefactos truncados, offsets inválidos, regiones solapadas y dimensiones no soportadas.
- Compilar ambos modos `FAST_Q8=0` y `FAST_Q8=1`.

### Fase C — runtime bare-metal
- Validar límites del módulo antes de leer el encabezado.
- Endurecer parser del mmap Multiboot.
- Endurecer aritmética del bump allocator.
- Separar los cambios del loader del rediseño futuro de direccionamiento para modelos grandes.

### Fase D — regresión
- Fixtures válidos v1/v2 y archivos truncados de 0, 4, 127 y 128 bytes.
- Magic/version/flags inválidos.
- Tamaño declarado inferior/superior al real.
- Offsets al final del archivo, fuera del archivo, solapados y con overflow.
- Dimensiones cero, divisibilidad GQA inválida, K fuera de límites.
- Stride inferior al mínimo y capas que exceden el archivo.
- Mapas Multiboot con entradas truncadas, tamaños menores al mínimo, longitudes inconsistentes y sumas desbordadas.
- Arena cero, alineación desbordada, heap inconsistente y asignación justo en el límite.
- Regresión válida con Qwen3-0.6B antes de probar Qwen3-4B.

## 10. Estado y límites de esta auditoría

- Es una inspección estática del commit upstream fijado.
- No se han modificado los archivos NASM upstream ni el clon de referencia.
- No se ha compilado ni ejecutado un loader modificado.
- No se ha descargado ni exportado ningún modelo adicional.
- No se ha pedido intervención del MSI.
- Los hallazgos describen ausencia de defensas observables en el código revisado; no afirman que un checkpoint válido actual falle necesariamente.

**Conclusión:** existe ahora un guard ASMBIN NASM aislado con cobertura sintética amplia y CI verde, pero todavía no está conectado a `model_init`. El siguiente cambio debe ser una integración controlada solo después de cerrar las lagunas documentadas y añadir pruebas de `model_init` en Linux y BARE_METAL. El runtime bare-metal requiere una segunda línea de endurecimiento independiente. No debe iniciarse todavía la exportación de Qwen3-4B.


## 11. Validador NASM aislado y cobertura actual (actualizado 28-11-2026)

Implementación independiente en:

- `projects/llm.asm-qwen4B/tools/asmbin_validate.asm`
- `projects/llm.asm-qwen4B/tests/test_asmbin_validate.asm`
- `projects/llm.asm-qwen4B/tools/asmbin_validate_cli.c`

ABI actual del guard: `int64 asmbin_validate(const void *base, uint64 actual_size)`, SysV x86-64 (`RDI=base`, `RSI=actual_size)). Devuelve cero o un error negativo; rechaza base nula y cabeceras truncadas. El harness comprueba preservación de registros callee-saved y equilibrio de pila.

Cobertura estructural:
- Magic, versiones v1/v2, flags conocidos y coherencia de escalas FP32/FP16.
- Tamaño declarado frente al real, reserved bytes y escalares FP32 positivos/finito.
- Dimensiones, GQA, EOS, límites Q8 y relaciones dimensionales.
- Alineación de 64 bytes, orden/extensiones de secciones, stride exacto de capa y final alineado del archivo.
- Layout canónico del tokenizer, offsets monótonos, límites byte-to-token y tabla BPE.
- IDs BPE dentro del vocabulario, ranuras vacías canónicas, slot Fibonacci, cadenas de sondeo sin huecos ni claves duplicadas.
- IDs byte-to-token distintos y ranks globales únicos/contiguos mediante bitmap temporal de 64 KiB.

El límite de sondeo común Python/NASM es 1.024. La cadena sintética actual tiene 130 claves con el mismo slot inicial y 129 desplazamientos; se acepta con el cap de producción. La CI añade una prueba escalada: con cap 128, el mismo fixture debe rechazarse y el harness devuelve el código esperado 107. Esto comprueba la semántica de frontera, pero no sustituye un fixture exacto de 1.024 aceptados y 1.025 rechazados.

El comparador `asmbin_tokenizer_check.py` verifica igualdad byte a byte entre las secciones tokenizer del ASMBIN y el `tokenizer.json` fuente, y registra SHA-256 por bloques. En MSI se ejecutó sobre Qwen3-0.6B real: 151.387 merges, vocabulario 151.936, `max_displaced_probes=12`, resultado `valid=true`. ASMBIN SHA-256 `14dc92c18dfd4182be6627558f716b9e7c5ebf9bc657b0ff700304e5a6502796`; tokenizer SHA-256 `aeb13307a71acd8fe81861d94ad54ab689df773318809eed3cbe794b4492dae4`. El guard NASM/CLI también aceptó el ASMBIN real sin modificarlo.

CI:
- [Run 46191129470](https://github.com/robertosantosx2/LEONES/actions/runs/46191129470): ambos jobs PASS; compila validador/comparador, ejecuta tests Python, harness NASM normal, prueba nativa de rechazo con cap 128, CLI de solo lectura y builds upstream `FAST_Q8=1/0`.
- El límite de pila se corrigió en el commit `865aef61b8c0940b19e2053b4088c6e2f012dc98`: el bitmap pasó a BSS con lock atómico fail-fast. La CI ampliada [run 46191581947](https://github.com/robertosantosx2/LEONES/actions/runs/46191581947) pasa e incluye ensamblado del guard con `-DBARE_METAL` y comprobación de al menos 65.540 bytes de BSS.

Limitaciones:
- No se ha medido todavía `max_probe` en otros tokenizers oficiales ni probado la frontera exacta 1.024/1.025.
- El guard aislado no sustituye la auditoría de rangos de cada tensor ni las precondiciones del loader.
- La comparación semántica con tokenizer.json es una herramienta externa, no parte del guard NASM.
- El guard no está integrado en `model_init`. Además, su bitmap de 65.568 bytes en stack no cabe en la pila BSP bare-metal de 65.536 bytes; ver §13. No integrar hasta rediseñar el scratch.

## 12. Punto de integración recomendado en model_init

En el commit upstream auditado, las dos rutas convergen con:

- `R15`: base del ASMBIN ya mapeado (Linux) o base del módulo Multiboot (BARE_METAL).
- `R14`: tamaño real del mapping/módulo.

El punto seguro es **inmediatamente después de la convergencia de ambas rutas y antes de la primera lectura de `[R15 + HDR_MAGIC]`**, antes de llamar a `matmul_set_fp16`, copiar dimensiones al contexto o resolver cualquier puntero. La llamada prevista es:

```nasm
    mov     rdi, r15
    mov     rsi, r14
    call    asmbin_validate
    test    rax, rax
    js      .err_asmbin
```

Requisitos para una futura integración:

1. Añadir el objeto NASM al build de Linux y BARE_METAL y resolver el símbolo sin duplicar la implementación.
2. Preservar el código de error del validador al liberar recursos. En Linux, desmapear `[R15,R15+R14)`; en BARE_METAL, usar la ruta de limpieza del módulo/arena (el `sys_munmap` upstream es no-op en el bump arena).
3. Confirmar que el validador preserva los registros callee-saved usados por `model_init`, en particular `R12` (`max_seq_override`).
4. Añadir pruebas de integración con fixtures válidos e inválidos a través de `model_init`, incluyendo que un fallo no deje `g_ctx` parcialmente inicializado ni cambie el modo FP16 global.
5. Mantener el guard antes de cualquier efecto global o resolución de punteros.

**Estado actualizado:** las invariantes globales de ranks y la frontera exacta 1.024/1.025 ya están cubiertas por Python/NASM; la equivalencia semántica tokenizer.json ↔ ASMBIN está comprobada con fixtures y con el par real Qwen3-0.6B en MSI. Aun así, el guard sigue siendo una barrera estructural parcial, no sustituye la auditoría completa de todos los tensores ni la gestión de errores/estado del loader. Antes de integrar hay que probar el lock/scratch, canarios, limpieza Linux/BARE_METAL y fallos de `model_init`. La regresión real MSI del modelo 0.6B ya está disponible; se repetirá tras la integración.


## 13. Scratch BPE: corrección del riesgo de pila bare-metal (28-11-2026)

La auditoría detectó que la primera implementación reservaba `65.568` bytes en la pila dentro de `asmbin_validate_tokenizer`, mientras que el upstream fijado define `BSP_STACK_SIZE=65.536` en `02-baremetal-os/os_constants.inc`. Esa versión no podía integrarse de forma segura en `model_init` para bare-metal.

**Corrección implementada en `865aef61b8c0940b19e2053b4088c6e2f012dc98`:**

- El bitmap de 65.536 bytes se trasladó a una sección `.bss` alineada a 64 bytes.
- El lock de scratch también reside en BSS y se adquiere mediante `lock bts`.
- Una validación concurrente que encuentre el scratch ocupado devuelve error de forma inmediata; no pisa el bitmap de la primera validación.
- Todas las salidas normales y de error de `asmbin_validate_tokenizer` liberan el lock.
- El frame de pila del helper vuelve a limitarse a los registros preservados; ya no reserva 65 KiB.
- El BSS se inicializa a cero por el arranque ELF/Linux y por la rutina de limpieza BSS del boot bare-metal.

**Validación:** CI [run 46191581947](https://github.com/robertosantosx2/LEONES/actions/runs/46191581947) finalizó con éxito en ambos jobs. La ampliación [run 46192214580](https://github.com/robertosantosx2/LEONES/actions/runs/46192214580) añade canarios antes/después del bitmap y prueba el lock ocupado: el guard falla rápido sin limpiar el lock ajeno ni tocar canarios; tras liberar el lock, una nueva validación válida vuelve a pasar. Ambos jobs pasan. El workflow ensambla el guard con `-DBARE_METAL` y verifica el BSS, y compila upstream Linux `FAST_Q8=1/0`.

**Límites restantes:** esto demuestra ensamblado del guard en modo BARE_METAL y tamaño del scratch, no una integración o ejecución completa del kernel bare-metal. Antes de conectar el guard a `model_init` todavía se requiere:

1. La integración de código y build Linux/BARE_METAL está ahora preparada mediante el patch aislado descrito en §14.
2. Mantener la prueba de canarios y lock en CI; ampliar cobertura para comprobar liberación tras todas las rutas de error relevantes.
3. Verificar en ejecución la limpieza Linux y el comportamiento BARE_METAL; asegurar que un fallo no deja `g_ctx` parcialmente inicializado ni altera el modo FP16 global.
4. Ejecutar regresión real con Qwen3-0.6B después de aplicar el patch en un snapshot MSI y antes de abordar Qwen3-4B.

El riesgo de desbordamiento de la pila BSP por el bitmap se considera corregido en el guard aislado. La frontera BPE exacta 1.024/1.025 también está cerrada en CI; antes de integrar quedan pruebas de lock/canarios, cleanup y estado parcial de `model_init`, más la medición de `max_probe` en otros tokenizers oficiales.


## 14. Patch aislado de integración en model_init — CI 46192893106

Patch versionado en `projects/llm.asm-qwen4B/patches/upstream-model-init-guard.patch`. No modifica el clone upstream de referencia ni el commit fijado `48feccbfd57cb669440f31ff64958d95bb8b848e`. La CI clona ese commit en un directorio desechable, copia el guard a `shared/asmbin_validate.asm`, aplica `git apply --check` y luego aplica el patch.

El patch:
- Añade `asmbin_validate.o` a los objetos compartidos Linux y a `OS_OBJS`, con regla de ensamblado BARE_METAL.
- Llama a `asmbin_validate(base,size)` inmediatamente después de obtener el mapping/módulo y antes de leer `HDR_MAGIC`, `HDR_VERSION`, cambiar el modo global FP16, escribir el contexto o resolver punteros.
- En fallo, conserva el código de error del guard, libera el mapping mediante `sys_munmap` y retorna sin inicializar arena ni modificar el contexto del modelo.

**Resultado de CI:** [run 46192893106](https://github.com/robertosantosx2/LEONES/actions/runs/46192893106) finalizó `success`. La aplicación del patch y todos los pasos posteriores pasan:
- Harness NASM, BSS/canarios/lock y CLI.
- Fixtures exactos de 1.024 aceptados y 1.025 rechazados.
- Build Linux `make inference FAST_Q8=1` y `FAST_Q8=0`, enlazando `asmbin_validate.o`.
- Build kernel bare-metal `make os FAST_Q8=1` y `FAST_Q8=0`, enlazando `build/os/asmbin_validate.o`.

**Alcance exacto:** esto demuestra que el patch aplica y que las dos variantes Linux y las dos variantes bare-metal compilan y enlazan. No demuestra todavía carga de modelo, inferencia, comportamiento de error en ejecución ni arranque real/QEMU del kernel. El siguiente paso requiere MSI. Se preparó `tools/run_asmbin_guard_msi.sh`, validado sintácticamente en CI [run 46193213107](https://github.com/robertosantosx2/LEONES/actions/runs/46193213107). El script aplica el mismo patch en un snapshot temporal del upstream fijado, carga y genera con el ASMBIN Qwen3-0.6B real, prueba el rechazo de un ASMBIN truncado y de un rank BPE duplicado, y verifica hashes originales antes/después. El clone de referencia debe permanecer intacto.


---

## 15. Resultado final de la puerta runtime Linux en MSI — 28-11-2026

Esta sección actualiza los apartados históricos que indicaban que la integración en `model_init` y la prueba real en MSI estaban pendientes.

El patch `patches/upstream-model-init-guard.patch` fue aplicado por el script MSI sobre un snapshot temporal del upstream fijado `48feccbfd57cb669440f31ff64958d95bb8b848e`. El clone de referencia no se modificó.

**Evidencia MSI del commit de script `809a3dfbf0857df69f8df982d4334ac4492cc206`:**
- Build Linux `FAST_Q8=1`: correcto.
- Qwen3-0.6B real: `ASMBIN guard accepted.`, exit 0.
- ASMBIN truncado: mensaje de rechazo esperado, exit 2.
- Rank BPE duplicado: detectado en slot 1 (rank 2672), mensaje de rechazo esperado, exit 2.
- Worker: `PASS`.
- Rendimiento de esa ejecución: prefill 84.44 tok/s; decode 53.19 tok/s, cuatro hilos.
- SHA-256 ASMBIN: `14dc92c18dfd4182be6627558f716b9e7c5ebf9bc657b0ff700304e5a6502796`.
- SHA-256 tokenizer: `aeb13307a71acd8fe81861d94ad54ab689df773318809eed3cbe794b4492dae4`.
- Los dos hashes coinciden con las expectativas incorporadas al script; el worker finalizó con estado `PASS`.

La CI asociada al commit terminó con éxito en seis workflows: ASMBIN validator, V1 regression, LEONES V1 Complete Gate, runtime-v11-regression, RC4 release gate y Research Projects Observatory.

**Qué queda demostrado:** build Linux parcheado, carga/generación del modelo real y rechazo de los dos artefactos corruptos específicos probados.

**Qué no queda demostrado:** arranque o ejecución BARE_METAL/QEMU; paridad numérica frente a Hugging Face; validación exhaustiva de todos los tensores; ni prueba instrumentada de cada estado parcial interno de `g_ctx`. Los builds BARE_METAL siguen siendo evidencia de compilación/enlace, no de arranque.

El guard mantiene el bitmap BPE en BSS con lock fail-fast; las pruebas CI de canarios/lock y la frontera exacta 1.024/1.025 continúan siendo válidas. La medición de `max_probe` en otros tokenizers oficiales sigue pendiente.

**Siguiente fase:** trabajo GitHub-first para exportación incremental, estimación de memoria y verificación de metadatos Safetensors del checkpoint 4B. No solicitar MSI ni descargar el checkpoint hasta que esos gates estén diseñados y cubiertos con fixtures.
