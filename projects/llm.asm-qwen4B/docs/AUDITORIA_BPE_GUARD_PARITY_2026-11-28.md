# Auditoría de paridad BPE entre exportador y guards

**Fecha:** 28 de noviembre de 2026  
**Rama:** `research/llm-asm-qwen4b-2026-11-26`  
**Referencia upstream:** `alesha-pro/llm.asm@48feccbfd57cb669440f31ff64958d95bb8b848e`  
**Alcance:** inspección del exportador fijado, validadores Python/NASM y comparador externo tokenizer.json ↔ ASMBIN. No se ha modificado upstream. La fase inicial fue estática/CI; posteriormente se ejecutó en MSI la comparación real Qwen3-0.6B descrita en la sección 7.

## 1. Cómo construye la tabla el exportador

`scripts/export_weights.py::build_tokenizer_blob` recorre `tokenizer.json["model"]["merges"]` mediante `enumerate`. El índice de la iteración se almacena como `rank`; por tanto, el exportador genera ranks consecutivos desde cero y preserva el orden original de merges.

Cada clave se codifica como `(left_id << 32) | right_id`. La tabla usa 524.288 slots, hash Fibonacci y sondeo lineal. El exportador calcula e imprime `max_probe`, pero no establece un límite máximo contractual de sondeos.

La corrección semántica de `left_id`, `right_id` y `merged_id` depende del vocabulario y de la lista original de merges. No puede demostrarse únicamente comprobando que los tres IDs estén dentro del vocabulario.

## 2. Comparación observada

| Invariante | Exportador | Python | NASM | Comparador externo |
|---|---|---|---|
| IDs de byte-to-token dentro de vocabulario | Construye desde vocabulario | Sí | Sí |
| IDs byte-to-token distintos | No añade comprobación explícita | Sí | Sí (comparación por pares) |
| IDs BPE dentro de vocabulario | Los obtiene del vocabulario | Sí | Sí |
| Rank dentro de rango | Genera por enumeración | Sí | Sí |
| Ranks únicos | Garantizado por enumeración normal | Sí | Sí (bitmap temporal) |
| Ranks contiguos desde cero | Garantizado por enumeración normal | Sí | Sí (bitmap + recuento) |
| Claves BPE duplicadas | La inserción por clave no se deduplica explícitamente | Sí | Detecta duplicados dentro de la cadena de sondeo |
| Cadena de sondeo sin huecos | Construye mediante sondeo lineal | Sí | Sí |
| Límite de sondeos | Sin límite explícito | 1.024 | 1.024 (alineado en este cambio) |
| Merge semánticamente coherente con tokenizer.json | Fuente original | No (aislado) | No (aislado) | Sí (comparación byte a byte) |

La tabla resume lo que implementa cada pieza, no una garantía de que un checkpoint arbitrario sea válido.

## 3. Hallazgos

### BPE-01 — límites de sondeo incompatibles

Python y NASM aplican ahora el mismo límite de 1.024 posiciones por cadena. El exportador upstream no impone ese límite, por lo que puede producir tablas que ambos guards rechacen. El límite es una política de aceptación de los guards, no una garantía del exportador ni del formato upstream.

El artefacto Qwen3-0.6B ya probado en MSI fue aceptado por ambos guards, pero eso no demuestra que todos los tokenizers de checkpoints futuros respeten el límite de 1.024.

**Cobertura añadida:** fixture Python y NASM con 130 entradas que comparten el mismo slot inicial; la última necesita 129 sondeos desplazados y se acepta. En el commit `36708d5` se añadió una prueba de frontera escalada: Python acepta con cap=129 y rechaza con cap=128; NASM se compila con `BPE_MAX_PROBE=128` y el harness verifica el rechazo esperado (exit 107), mientras la compilación normal conserva el cap de producción 1.024. CI [run 46191129470](https://github.com/robertosantosx2/LEONES/actions/runs/46191129470) pasa: pruebas Python, harness NASM, prueba nativa de rechazo, CLI y compilaciones upstream `FAST_Q8=1/0`. El comparador externo también rechaza una tabla cuyo `merged_id` no coincide con el resultado del merge fuente.

**Cobertura exacta completada:** se añadió un fixture determinista de 1.026 claves con el mismo slot inicial. Python acepta el archivo de 1.025 entradas (última entrada a 1.024 desplazamientos) y rechaza el de 1.026 entradas (última a 1.025). El CLI NASM reproduce exactamente ambos resultados: `ASMBIN_VALID` para 1.024 y `ASMBIN_INVALID code=-7` para 1.025. CI [run 46191984272](https://github.com/robertosantosx2/LEONES/actions/runs/46191984272) pasa ambos jobs. Sigue pendiente medir `max_probe` en otros tokenizers oficiales soportados. Si un tokenizer supera 1.024, el checker debe detectarlo antes de publicar el ASMBIN; no se debe elevar el límite sin medir el coste de peor caso.

### BPE-02 — ranks globales en NASM

Implementado en la rama: NASM reserva 64 KiB de scratch temporal en su propia pila (524.288 bits), marca cada rank ocupado, rechaza duplicados y comprueba que los primeros `N` ranks están presentes para `N` entradas. La tabla ASMBIN permanece en solo lectura. El coste temporal adicional es lineal en los slots más la comprobación lineal de continuidad; el scratch se libera en todas las salidas de la función.

El harness nativo incluye casos negativos para ranks duplicados y huecos. Validado en CI [run 46188062988](https://github.com/robertosantosx2/LEONES/actions/runs/46188062988): 27 tests Python, harness NASM y CLI.

### BPE-03 — byte-to-token no inyectivo en NASM

Implementado en la rama: NASM comprueba que los 256 IDs estén dentro del vocabulario y sean distintos mediante comparación con los IDs anteriores (máximo 32.640 comparaciones). El harness nativo incluye un caso negativo que duplica un ID.

Validado en CI [run 46188062988](https://github.com/robertosantosx2/LEONES/actions/runs/46188062988): 27 tests Python, harness NASM y CLI.

### BPE-04 — verificación semántica externa

Añadido `tools/asmbin_tokenizer_check.py`, separado de los guards. Reconstruye desde `tokenizer.json` los 256 byte-to-token IDs, los offsets y bytes concatenados de cada token, y los 524.288 slots de la tabla BPE (incluidos IDs, ranks y posiciones hash). Exige igualdad byte a byte con las secciones correspondientes del ASMBIN y registra SHA-256 de ambos ficheros. El SHA-256 del ASMBIN se calcula por bloques para no cargar el archivo completo en RAM.

Las pruebas sintéticas cubren una exportación coincidente y un `merged_id` deliberadamente alterado que el guard estructural acepta pero el comparador semántico rechaza. Esto demuestra el propósito complementario del comparador, no una validación de un checkpoint oficial real.

## 4. Pruebas añadidas

En `tests/test_asmbin_validate.py` se han añadido casos para:

- Rechazar IDs byte-to-token duplicados.
- Rechazar ranks BPE duplicados.
- Rechazar ranks con huecos, aunque cada rank individual esté dentro de rango.
- Aceptar una cadena válida de 130 colisiones (129 sondeos desplazados) en Python y NASM.
- Aceptar la equivalencia sintética tokenizer.json ↔ ASMBIN y rechazar un `merged_id` incorrecto.

## 5. Criterio de salida antes de integrar en model_init

1. Medir `max_probe` en tokenizers oficiales y validar la política común de 1.024 sondeos; el comparador rechaza explícitamente fuentes que superen ese límite.
2. Las cadenas exactas de 1.024/1.025 desplazamientos están cubiertas en Python y en el CLI NASM; la prueba escalada 129/128 permanece como regresión adicional del off-by-one.
3. Las invariantes de byte IDs y ranks tienen fixtures Python/NASM; la equivalencia completa de tokenizer tiene pruebas sintéticas Python.
4. Ejecutar el comparador contra tokenizers oficiales reales y archivar los SHA-256 de fuente y ASMBIN.
5. Mantener el guard fuera de `model_init` hasta cerrar estos puntos y la auditoría de rangos del loader.

## 6. Estado

- Python y NASM comprueban IDs byte-to-token distintos, ranks únicos/contiguos, claves duplicadas y cadenas de sondeo sin huecos. La fixture de 130 colisiones supera el antiguo umbral de 128.
- `asmbin_tokenizer_check.py` reconstruye y compara byte a byte byte-to-token, offsets, bytes de tokens y tabla BPE; guarda los hashes SHA-256 de ambos artefactos.
- CI anterior [run 46188062988](https://github.com/robertosantosx2/LEONES/actions/runs/46188062988) pasa con 27 pruebas Python, harness NASM, CLI y builds upstream `FAST_Q8=1/0`. La CI actual [run 46191129470](https://github.com/robertosantosx2/LEONES/actions/runs/46191129470) también pasa e incluye la prueba escalada de rechazo nativo con cap=128.
- La paridad semántica real Qwen3-0.6B está comprobada. No se generaliza esa evidencia a otros checkpoints: sigue pendiente medir `max_probe` en otros tokenizers oficiales.
- No se ha modificado el exportador upstream.
- No se ha solicitado ninguna prueba adicional en el MSI.


## 7. Validación semántica real en MSI — Qwen3-0.6B (28-11-2026)

Se ejecutó `tools/asmbin_tokenizer_check.py` sobre el par real:

- ASMBIN: `qwen3-0.6b-q8_0.asmbin`
- Tokenizer fuente: `qwen3-0.6b-bf16/tokenizer.json`
- ASMBIN SHA-256: `14dc92c18dfd4182be6627558f716b9e7c5ebf9bc657b0ff700304e5a6502796`
- tokenizer.json SHA-256: `aeb13307a71acd8fe81861d94ad54ab689df773318809eed3cbe794b4492dae4`
- Resultado: `valid: true`
- Vocabulario: 151.936; merges: 151.387.
- Máximo observado: 12 probes desplazados.

El checker reconstruyó byte-to-token, offsets, bytes concatenados de tokens y la tabla BPE Fibonacci desde el JSON fuente y obtuvo igualdad byte a byte con las secciones correspondientes del ASMBIN. El guard NASM/CLI también devolvió `ASMBIN_VALID version=2 bytes=643469504`.

Los hashes impresos antes y después en la terminal fueron idénticos para ambos ficheros. La primera prueba MSI separada también verificó mediante comparación programática el SHA-256 del ASMBIN antes/después de ejecutar el guard NASM. En el segundo script combinado, la comprobación automática final volvió a calcular ambos hashes después de las operaciones; por tanto, la igualdad antes/después del tokenizer se conserva como evidencia visual de salida, no como una aserción de ese script.

Esta evidencia confirma el par oficial concreto Qwen3-0.6B y sitúa su cadena máxima observada muy por debajo del límite 1.024. No demuestra el máximo de otros tokenizers oficiales ni los casos exactos de frontera 1.024. Esas comprobaciones siguen pendientes antes de ampliar el soporte o integrar el guard en `model_init`.


## 8. CI de frontera escalada — commit 36708d5 (28-11-2026)

La CI [46191129470](https://github.com/robertosantosx2/LEONES/actions/runs/46191129470) finalizó con conclusión `success` en ambos jobs. El job nativo confirma explícitamente `Expected harness rejection status: 107; actual: 107` al ensamblar el guard con `BPE_MAX_PROBE=128` contra la cadena de 129 desplazamientos. La compilación normal usa el límite de producción 1.024 y acepta el fixture de 129 desplazamientos. El job Python compila también `asmbin_tokenizer_check.py` y pasa toda la suite.

Esta prueba es deliberadamente una comprobación escalada del comportamiento de frontera, no una prueba exacta del límite 1.024. El límite de producción queda probado indirectamente por el caso aceptado de 129; la aceptación de 1.024 y el rechazo de 1.025 desplazamientos siguen abiertos. No presentar esta fase como cierre total de BPE-01.


## 9. Cierre exacto del límite 1.024 — CI 46191984272

El fixture se genera desde 1.026 pares de IDs distintos que comparten el home slot Fibonacci 288.614 en una tabla de 524.288 entradas. El vocabulario sintético es 32.768 y los ranks se asignan consecutivamente desde cero.

- `bpe_1024_displaced.asmbin`: 1.025 entradas en el cluster; la última necesita 1.024 desplazamientos. El CLI NASM devuelve `ASMBIN_VALID version=2 bytes=9643328`.
- `bpe_1025_displaced.asmbin`: 1.026 entradas; la última necesita 1.025 desplazamientos. El CLI NASM devuelve `ASMBIN_INVALID code=-7 bytes=9643328`.
- La suite Python construye y comprueba los mismos dos artefactos: acepta el primero y lanza `ValidationError: BPE probe chain exceeds safety limit` para el segundo.
- CI [46191984272](https://github.com/robertosantosx2/LEONES/actions/runs/46191984272) terminó con conclusión `success` en ambos jobs; también pasan BARE_METAL assembly/BSS, harness, CLI y builds upstream `FAST_Q8=1/0`.

El límite de producción 1.024 queda cubierto en ambos guards. La medición de tokenizers adicionales y la política para checkpoints que excedan ese límite siguen siendo trabajo futuro.


---

## 10. Estado consolidado tras integración y runtime MSI — 28-11-2026

Esta actualización prevalece sobre los apartados anteriores que situaban la integración en `model_init` o la frontera 1.024/1.025 como pendientes.

- La frontera exacta está cerrada: 1.024 desplazamientos aceptados y 1.025 rechazados por Python y CLI NASM, CI [46191984272](https://github.com/robertosantosx2/LEONES/actions/runs/46191984272).
- La corrección del scratch BPE en BSS, lock atómico y canarios/lock ocupado está cubierta por CI [46192214580](https://github.com/robertosantosx2/LEONES/actions/runs/46192214580).
- El patch de integración `model_init` aplica y compila/enlaza Linux y BARE_METAL con `FAST_Q8=1/0`, CI [46192893106](https://github.com/robertosantosx2/LEONES/actions/runs/46192893106).
- La ruta Linux integrada se ejecutó en MSI con Qwen3-0.6B real: modelo válido exit 0 y generación correcta; ASMBIN truncado exit 2; rank duplicado exit 2; worker `PASS`.
- El par tokenizer/ASMBIN Qwen3-0.6B ya tiene comparación semántica byte a byte real documentada en §7, con 151.387 merges y máximo observado de 12 probes desplazados.

Sigue pendiente medir `max_probe` en otros tokenizers oficiales; el límite 1.024 es una política del guard y el exportador upstream no la impone. También siguen pendientes la paridad numérica de Qwen3-4B y la validación exhaustiva de tensores. El guard no es un sustituto de esas comprobaciones.

La validación MSI demuestra la ruta Linux concreta y los dos rechazos ensayados; no demuestra arranque BARE_METAL/QEMU. No se ha modificado el exportador upstream.
