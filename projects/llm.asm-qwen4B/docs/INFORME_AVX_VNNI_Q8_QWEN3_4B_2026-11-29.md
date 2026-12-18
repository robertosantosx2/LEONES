# Integración experimental de AVX-VNNI en el kernel Q8 de Qwen3-4B

**Proyecto:** llm.asm  
**Repositorio de investigación:** robertosantosx2/LEONES  
**Rama:** research/llm-asm-qwen4b-2026-11-26  
**Fecha:** 2026-11-29  
**Plataforma de validación:** MSI Thin 15 B12UC  
**Estado:** investigación e integración experimental; pendiente de revisión y publicación.

---

## 1. Resumen ejecutivo

Este informe documenta la investigación, implementación y validación experimental de una ruta de multiplicación Q8 basada en AVX-VNNI para Qwen3-4B dentro del proyecto llm.asm.

El objetivo es acelerar el producto de matrices Q8_0 aprovechando la instrucción vectorial `VPDPBUSD`, manteniendo la ruta AVX2 existente como alternativa compatible para procesadores que no dispongan de AVX-VNNI.

El trabajo comprende:

- Análisis de la ruta Q8 existente y del comportamiento de FAST_Q8.
- Desarrollo de microbenchmarks AVX2 y AVX-VNNI.
- Evaluación de distintas estrategias de acumulación.
- Implementación de detección de capacidades AVX-VNNI en tiempo de ejecución.
- Integración experimental en los fuentes de multiplicación de matrices y gestión de hilos.
- Compilación de la variante FAST_Q8.
- Pruebas diferenciales entre las rutas AVX2 y AVX-VNNI.
- Comparación A/B de inferencia completa con Qwen3-4B en CPU.

Los microbenchmarks aislados muestran una ventaja de aproximadamente 1,33× para la variante VNNI. Sin embargo, la inferencia completa presenta una mejora mucho más moderada: en las dos rondas registradas, el tiempo agregado de decode mejoró un 2,31 %, mientras que el prefill fue un 1,51 % más lento.

Por tanto, los resultados no justifican afirmar que el modelo completo sea un 33 % más rápido. La mejora observada en inferencia es preliminar y requiere más repeticiones para determinar su estabilidad estadística.

## 2. Plataforma de validación

La validación se realizó en el siguiente equipo:

| Componente | Características |
|---|---|
| Equipo | MSI Thin 15 B12UC |
| Sistema operativo | Ubuntu 26.04.1 LTS |
| Procesador | Intel Core i7-12650H |
| CPU lógica | 16 procesadores lógicos |
| Memoria RAM | 16 GB |
| SIMD disponible | AVX2, AVX-VNNI y FMA |
| GPU instalada | NVIDIA RTX 3050 Laptop, 4 GB |
| Swap | 32 GB |
| Afinidad de benchmark | CPU 4-7 |
| Hilos de inferencia | 4 |

**Restricción experimental:** todas las pruebas de este informe son CPU-only. La GPU NVIDIA está presente físicamente, pero no participa en las compilaciones ni en las ejecuciones evaluadas. No se utilizan CUDA ni cuBLAS para obtener los resultados descritos.

La afinidad de CPU y el número de hilos se mantuvieron iguales en las comparaciones A/B documentadas.

## 3. Modelo y procedencia

Modelo: `Qwen/Qwen3-4B`.

Revisión de Hugging Face:

`1cfa9a7208912126459214e8b04321603b3df60e`

Archivo local:

`$HOME/models/qwen3-4b-q8_0.asmbin`

Características registradas:

| Propiedad | Valor |
|---|---:|
| Formato | ASMBIN v2 |
| Cuantización | Q8_0 |
| Escalas | FP16 |
| Capas | 36 |
| Vocabulario | 151936 |
| Merges | 151387 |
| Tamaño | 4.284.422.336 bytes |

SHA-256 del modelo:

`8d93d50192f834d592b3ac97ad333472d054b38aee9d609356eb57dd050bf7bc`

SHA-256 del manifiesto del modelo:

`7d48f3d22cd57968bc24784db7316c76445478d94111336595ad1bfb35612fba`

El archivo de pesos no se incorpora al repositorio Git debido a su tamaño. Se registran su procedencia, revisión y hash para permitir la identificación exacta del modelo empleado.

## 4. Estado de partida: FAST_Q8

La ruta FAST_Q8 existente ya emplea activaciones cuantizadas Q8_0 y operaciones AVX2.

Entre las instrucciones utilizadas por la ruta AVX2 se encuentran:

- `VPMADDUBSW`
- `VPMADDWD`
- `VPABSB`
- `VPSIGNB`
- `VCVTDQ2PS`
- FMA

La ruta original no utiliza `VPDPBUSD`.

Es importante distinguir los dos modos:

- `FAST_Q8=0`: pesos Q8 y activaciones FP32.
- `FAST_Q8=1`: pesos Q8 y activaciones Q8.

La investigación AVX-VNNI se realiza sobre FAST_Q8=1. No debe confundirse la mejora de FAST_Q8 respecto al modo FP32 con la mejora adicional que pueda aportar VNNI sobre la implementación Q8 AVX2.

La ruta AVX2 se conserva como alternativa y referencia de comparación.

## 5. Microbenchmark AVX2 frente a AVX-VNNI

Se evaluaron dos diseños de kernel.

### 5.1. Primera versión

La primera implementación utilizaba un único acumulador. El resultado fue desfavorable:

`VNNI / AVX2 = 0,7403×`

La variante VNNI resultó más lenta que AVX2 en esa configuración. Por ello, esta estrategia se descartó.

### 5.2. Segunda versión

La segunda versión introdujo:

- Cuatro acumuladores independientes.
- Desenrollado de cuatro bloques.
- Reducción de dependencias entre instrucciones de acumulación.
- Comparación bajo afinidad CPU4.
- Pruebas con valores aleatorios y valores enteros extremos.

Resultados de las dos ejecuciones:

| Ejecución | AVX2 mediana | VNNI mediana | Ventaja VNNI |
|---|---:|---:|---:|
| Primera | 62,38 ns | 46,64 ns | 1,3374× |
| Repetición | 61,98 ns | 46,78 ns | 1,3250× |

Las pruebas terminaron con `RESULT=PASS`.

Hashes de los principales artefactos:

| Artefacto | SHA-256 |
|---|---|
| kernels-v2.asm | `bdd40af8d486fd5ba0af9665180fba88b89dcd67e6d483f77077277aa95d52a03` |
| bench-v2.c | `9a5d6ce220e99a9e760772e41affb9673c3ae1da0d1553bead9e903752a9696b` |
| kernels-v2.o | `428a7e213dad4f333e9a50e2e32c66ec9768de5d414a620c27a8e15c4e588587` |
| bench-v2 | `4b6f6c8d74f6d98d26b8af19ab83e587333b7d2d1f42a48dc08df869632a17ea` |
| results-v2-cpu4.log | `29ba2f7c3cd1580eedcf771a719faacedd347391878126e074a969d197ad72fc` |
| results-v2-repeat-cpu4.log | `9039f39d2a72d2f066f504c12e5204c50984428da16ef9855b6f24cce84154ac` |

Estos resultados corresponden al microbenchmark aislado. No representan una medición de aceleración de la inferencia completa.

## 6. Semántica de VPDPBUSD y tratamiento de signos

`VPDPBUSD` calcula productos entre bytes sin signo y bytes con signo, acumula los productos en enteros de 32 bits y procesa cuatro productos por acumulador.

Las activaciones Q8 pueden contener valores negativos. Para adaptar la operación a la semántica de VNNI se emplea:

1. `VPABSB` para obtener el valor absoluto de las activaciones.
2. `VPSIGNB` para aplicar el signo original de cada activación a los pesos.
3. `VPDPBUSD` para realizar el producto punto con acumulación entera.
4. Conversión de los acumuladores enteros a FP32.
5. Aplicación de escalas y acumulación FP32 mediante FMA.

Las activaciones se mantienen dentro del intervalo [-127, 127].

El máximo valor absoluto de un grupo de cuatro productos es:

`4 × 127 × 127 = 64516`

Este valor está muy por debajo del límite de un entero con signo de 32 bits.

En la ruta AVX2, el máximo de cada suma de dos productos para `VPMADDUBSW` es 32258, inferior al límite positivo de 32767 del acumulador intermedio saturado. Esto evita saturación para el dominio de valores descrito.

## 7. Detección de AVX-VNNI

La selección de la ruta VNNI debe depender de las capacidades reales del procesador y del estado vectorial habilitado por el sistema operativo.

El detector experimental comprueba:

- Que la hoja CPUID máxima permite consultar la hoja 7.
- OSXSAVE y AVX.
- El estado XCR0 necesario para XMM e YMM.
- La disponibilidad de AVX-VNNI mediante CPUID.7.1:EAX[4].

La rutina preserva RBX y almacena el resultado en `g_has_avx_vnni`.

La inicialización del pool de hilos invoca la detección en `tp_init`, después de `.clr_done` y antes de iniciar los trabajadores, bajo la configuración FAST_Q8.

La prueba específica del detector produjo:

- `DETECTION_RETURN=1`
- `AVX_VNNI_DETECTION=PASS`

También se verificó la codificación VEX de `VPDPBUSD` mediante los bytes:

`c4 e2 55 50 f7`

La prueba de ejecución del opcode terminó con:

`AVX_VNNI_RUNTIME=PASS`

Se incluyeron comprobaciones con 10.000 casos aleatorios y extremos.


## 8. Integración experimental

### 8.1. Origen y conservación de los fuentes

La integración se desarrolló sobre una copia de trabajo aislada del código upstream.

Se verificó que el snapshot de fuentes utilizado para la integración coincidía con el árbol original auditado: 38 archivos comparados.

Identificadores de referencia:

- Snapshot upstream: `48feccbfd57cb669440f31ff64958d95bb8b848e`.
- Workspace de integración: `$HOME/qwen3-4b-vnni-integration-20261129/upstream`.
- Copia de referencia original: `$HOME/qwen3-4b-fastq8-binary-audit-20261129/upstream`.

La copia de referencia no se modificó.

### 8.2. Archivos modificados

Se modificaron experimentalmente dos fuentes:

| Archivo | Función |
|---|---|
| `shared/matmul.asm` | Kernel Q8, ruta AVX-VNNI y detector |
| `shared/threads.asm` | Inicialización y selección de la capacidad detectada |

Se conservaron copias previas a la integración:

| Copia de seguridad | SHA-256 |
|---|---|
| `matmul.asm.pre-vnni-detection` | `8262b8c50711a0eb98d357f3e9e35009e6b7db03d8bf7d2fd7e34af2e9992d80` |
| `threads.asm.pre-vnni-detection` | `3de94fa23d440b348e512af143e338f8579ac959eb16f56461abeeffeac00528` |

Hashes de los fuentes integrados:

| Archivo | SHA-256 |
|---|---|
| `shared/matmul.asm` | `b64c6adc32c23ae2993b74ccbf7b3ef7f0a3467706de28174cae46ed913f4535` |
| `shared/threads.asm` | `5fd6095ee8a520858e5062df2f4cbf781320a148893f5cb07f4a8f8ef593abc5` |

Los parches y las copias anteriores se conservan en el expediente de evidencias.

### 8.3. Organización del kernel

La ruta VNNI utiliza cuatro acumuladores enteros independientes para reducir las dependencias de acumulación.

Los registros de trabajo documentados en el diseño son:

| Registros | Uso |
|---|---|
| `ymm0`-`ymm3` | Acumuladores FP32 |
| `ymm4` | Activaciones con signo |
| `ymm5` | Valor absoluto de las activaciones |
| `ymm6` | Pesos |
| `ymm7`, `ymm13`-`ymm15` | Acumuladores enteros temporales |
| `ymm12` | Escalas |
| `ymm8` | Temporal |

El bucle principal procesa cuatro bloques por iteración. Los acumuladores enteros se convierten a FP32 y se incorporan a los acumuladores de salida mediante las escalas correspondientes y FMA.

La implementación restaura el valor constante asociado a `ymm15` antes de procesar las colas. Los casos de cola conservan la ruta AVX2.

La ruta AVX2 original permanece disponible. La selección de la implementación VNNI depende del indicador detectado en tiempo de ejecución.

### 8.4. Detector y compatibilidad de compilación

El detector almacena su resultado en `g_has_avx_vnni`.

La inicialización del pool de hilos ejecuta la detección antes de iniciar los trabajadores, bajo `FAST_Q8`.

Se verificaron los siguientes puntos:

- El detector preserva RBX.
- La ruta de detección comprueba las condiciones CPUID y XCR0 necesarias.
- La llamada se incorpora a la inicialización de hilos.
- La compilación de `FAST_Q8=0` de `matmul.asm` y `threads.asm` también funciona sin depender del detector VNNI.
- La compilación de inferencia con `FAST_Q8=1` finaliza correctamente.

La prueba de compilación `FAST_Q8=0` es importante: evita introducir una dependencia obligatoria del detector en la configuración que no utiliza el kernel Q8 rápido.

### 8.5. Binarios y objetos

La compilación integrada produjo los siguientes artefactos:

| Artefacto | SHA-256 |
|---|---|
| `matmul.o` | `9dc68ff719c52df1409208ee8ca394ce216ce7fec906543f0e742f4a5de3cac3` |
| `threads.o` | `12c10792b9f4eb0365c264e46d2eb6980ab45d46e3cb30c2a27d521a5794aea0` |
| `asm-llm` | `bc271f3a79331009242c7e68b84a0b75b8182a3378da9f82cd5fc14f419f3ab1` |

El ejecutable registrado tiene 17.656 bytes y es ELF64 estático y stripped.

La inspección de objetos, símbolos y referencias confirmó la presencia del detector y de la llamada desde el código de inicialización. El ejecutable final está stripped, por lo que la inspección de símbolos se realizó sobre los objetos antes de su eliminación.

## 9. Prueba diferencial del kernel integrado

Se construyó un harness C para comparar la salida de las rutas AVX2 y AVX-VNNI.

Para exponer el indicador de selección al harness se utilizó una copia temporal de `matmul.asm` con el símbolo `g_has_avx_vnni` adicionalmente exportado. Esta instrumentación pertenece exclusivamente a la prueba: no se incorporó al fuente de producción.

La prueba cubrió:

- Dimensión M = 5.
- Dimensiones K = 32, 64, 96, 128, 160, 192, 224, 256, 288, 512 y 1024.
- Escalas FP32 y FP16.
- Ejecución forzada de la ruta AVX2.
- Ejecución forzada de la ruta VNNI.
- Comparación byte a byte de los resultados.

Resultado registrado:

| Métrica | Resultado |
|---|---:|
| Casos ejecutados | 22 |
| Casos con igualdad exacta | 22 |
| Diferencia absoluta máxima | 0 |
| AVX-VNNI detectado | 1 |
| Resultado | PASS |

El log terminó con:

`AVX_VNNI_DETECTED=1`

`RESULT=PASS`

Hashes de los artefactos de prueba:

| Artefacto | SHA-256 |
|---|---|
| `matmul-test.asm` | `6aea191c12b4fae05ad05cd673f8c0c348f7f8942320506b2d9dc93f4e9a4097` |
| `matmul-test.o` | `3a99572e9ad43a346ee848ca4341bc460a2dd1461ba7c3a7aa8ee5940eed237a` |
| `test.c` | `9f3878d1868188f27bb0286a24b0633d40633c8132c77138cda8d6c1855bab45` |
| `differential-test` | `1936f1789d3d379bfdfa00c3398659776471ebbab5118fa8bd170831db303818` |
| `results.log` | `9efd4ffeae652f661444a86c726c5387b4bec49e69ed490c92594a6f662b8250` |

Esta prueba demuestra igualdad exacta para los casos y dimensiones cubiertos. No equivale a una demostración formal para todas las dimensiones, entradas, escalas y configuraciones posibles.

## 10. Comparación A/B de inferencia Qwen3-4B

### 10.1. Diseño experimental

Se compararon dos ejecutables:

| Variante | SHA-256 |
|---|---|
| AVX2 | `c344d83f526849f4fee5cc399449ce381c554f2e707d2bd1780d6bfc4bff8398` |
| AVX-VNNI | `bc271f3a79331009242c7e68b84a0b75b8182a3378da9f82cd5fc14f419f3ab1` |

Las dos variantes utilizaron:

- El mismo modelo Qwen3-4B Q8_0.
- El mismo conjunto de prompts.
- Cuatro hilos.
- Afinidad CPU4-7.
- Contexto 2048.
- 256 tokens solicitados por turno.
- Dos turnos por ronda.
- Ejecución CPU-only.

Cada ronda invirtió el orden de ejecución para reducir el posible sesgo por orden:

- Ronda 1: AVX2 y después VNNI.
- Ronda 2: VNNI y después AVX2.

Los dos turnos emplearon 130 y 84 tokens de prompt, respectivamente, y generaron 256 tokens cada uno.

### 10.2. Ronda 1

| Métrica | AVX2 | VNNI |
|---|---:|---:|
| Tiempo total | 84,12 s | 84,57 s |
| RSS máximo | 4.396.252 KB | 4.396.252 KB |
| Prefill turno 1 | 10,11 tok/s | 9,96 tok/s |
| Decode turno 1 | 8,38 tok/s | 8,41 tok/s |
| Prefill turno 2 | 9,75 tok/s | 8,81 tok/s |
| Decode turno 2 | 8,09 tok/s | 8,25 tok/s |
| Código de salida de inferencia | 0 | 0 |

Los hashes del modelo antes y después de las ejecuciones coincidieron con el hash esperado.

**Incidencia del runner:** el primer runner marcó el estado VNNI como FAIL debido a un problema de interpretación de los marcadores de tokens. Se recuperó el estado de ejecución, pero el campo `BINARY_SHA` del estado recuperado quedó vacío. Por ese motivo no se considera que la validación automatizada de ese runner haya sido PASS.

La ejecución de inferencia VNNI sí terminó con código 0 y los logs registraron las métricas indicadas. Por rigor, se distingue el éxito de la ejecución del fallo de validación del runner.

### 10.3. Ronda 2

En esta ronda se invirtió el orden: primero VNNI y después AVX2.

| Métrica | VNNI | AVX2 |
|---|---:|---:|
| Tiempo total | 83,10 s | 85,77 s |
| RSS máximo | 4.396.316 KB | 4.396.316 KB |
| Prefill turno 1 | 9,06 tok/s | 9,10 tok/s |
| Decode turno 1 | 9,02 tok/s | 8,82 tok/s |
| Prefill turno 2 | 9,55 tok/s | 9,04 tok/s |
| Decode turno 2 | 8,23 tok/s | 7,85 tok/s |
| Código de salida de inferencia | 0 | 0 |
| Estado del runner | PASS | PASS |

En ambos casos se validaron los marcadores de prompt y generación, los dos turnos y la integridad del hash del modelo antes y después.

### 10.4. Agregado de las dos rondas

| Métrica agregada | AVX2 | VNNI |
|---|---:|---:|
| Tiempo total | 169,89 s | 167,67 s |
| Tiempo total de prefill | 45.056,43 ms | 45.738,02 ms |
| Tiempo total de decode | 123.346,24 ms | 120.490,93 ms |
| RSS máximo observado | 4.396.316 KB | 4.396.316 KB |

Variaciones calculadas tomando AVX2 como referencia:

- Tiempo total: VNNI mejora aproximadamente un 1,31 %.
- Tiempo de decode: VNNI mejora aproximadamente un 2,31 %.
- Tiempo de prefill: VNNI resulta aproximadamente un 1,51 % más lento.
- Memoria residente máxima: prácticamente idéntica en las mediciones registradas.

### 10.5. Interpretación

Los datos apuntan a una mejora pequeña en decode, no a una aceleración global del 33 %.

La diferencia entre el microbenchmark aislado y la inferencia completa es esperable: el tiempo total del modelo incluye operaciones distintas del kernel Q8, movimiento de datos, gestión de hilos, atención, embeddings y otros costes.

Dos rondas son insuficientes para establecer significación estadística. Los resultados deben considerarse preliminares y no una garantía de mejora para todas las cargas, tamaños de contexto o procesadores.

## 11. Expediente de evidencias

El expediente se encuentra en:

`projects/llm.asm-qwen4B/artifacts/msi-2026-11-29/avx-vnni-q8/`

La primera recopilación terminó con `STATUS=PASS`.

El expediente inicial contiene 38 archivos y ocupa aproximadamente 288 KiB. Incluye:

- Identificación de binarios y hashes.
- Logs de las dos rondas A/B.
- Entradas y salidas de chat.
- Estados de ejecución.
- Tiempos medidos.
- Fuentes y resultados del microbenchmark.
- Fuentes y resultados de la prueba diferencial.
- Fuentes integrados y copias previas.
- Parches de integración.
- Información de plataforma.
- Manifiesto SHA-256.

El manifiesto inicial fue verificado con `sha256sum -c SHA256SUMS`, con todos los archivos comprobados correctamente.

El informe y los archivos auxiliares de documentación se incorporarán al mismo expediente de forma controlada. El manifiesto deberá regenerarse al terminar la documentación para que incluya los nuevos archivos.

## 12. Incidencias y decisiones técnicas

### 12.1. Primera estrategia VNNI descartada

La implementación con un único acumulador produjo 0,7403× respecto a AVX2. Se descartó y se desarrolló una segunda versión con cuatro acumuladores independientes.

### 12.2. Parser del primer runner

El parser del primer runner interpretó incorrectamente los marcadores de tokens de la ejecución VNNI de la primera ronda. No se debe convertir ese estado en un PASS retrospectivo: la ejecución terminó correctamente, pero el runner no validó todos sus campos.

La segunda ronda obtuvo PASS en ambas variantes.

### 12.3. Diferencia entre pruebas aisladas e inferencia

El microbenchmark mostró una ventaja importante en una operación específica. La inferencia completa mostró una mejora mucho menor en decode y una ligera regresión en prefill.

Ambos resultados son compatibles y miden niveles distintos del sistema.

### 12.4. Conservación de la ruta AVX2

La ruta AVX2 se mantiene como fallback. No se debe eliminar ni sustituir por una ruta que requiera AVX-VNNI incondicionalmente.

## 13. Limitaciones y trabajo pendiente

Este trabajo es una integración experimental. Antes de considerarlo listo para integrar de forma definitiva deben abordarse, al menos, los siguientes puntos:

1. Ejecutar más rondas A/B, alternando el orden y manteniendo las condiciones de carga controladas.
2. Calcular dispersión, mediana e intervalos de confianza para las mediciones de inferencia.
3. Ampliar las pruebas diferenciales a más dimensiones, alineaciones, tamaños de cola y patrones de entrada.
4. Verificar la selección AVX2 en un procesador o entorno que no exponga AVX-VNNI.
5. Revisar la inicialización del detector y el comportamiento concurrente del pool de hilos.
6. Evaluar otras cargas y contextos para comprobar si la mejora de decode se mantiene.
7. Revisar el parche completo respecto al estado upstream y ejecutar las pruebas generales del proyecto.
8. Someter los cambios a revisión antes de cualquier integración definitiva.

La validación realizada no demuestra todavía la ausencia de errores en todos los escenarios de ejecución ni la mejora en todos los procesadores compatibles.

## 14. Conclusión

La investigación ha demostrado que es posible construir una ruta AVX-VNNI para el kernel Q8 y detectar la capacidad en tiempo de ejecución, manteniendo una alternativa AVX2.

La segunda estrategia de microbenchmark obtuvo una ventaja reproducible en las dos mediciones registradas, de aproximadamente 1,33×. La prueba diferencial del kernel integrado obtuvo igualdad exacta en los 22 casos evaluados.

En inferencia Qwen3-4B CPU-only, las dos rondas mostraron una mejora agregada preliminar del 2,31 % en decode y del 1,31 % en tiempo total, con un prefill un 1,51 % más lento.

La conclusión adecuada es que existe una mejora prometedora, pero modesta, en la carga completa medida. Se necesitan más repeticiones y pruebas adicionales antes de recomendar la integración definitiva.

La ruta AVX2 permanece como fallback y el modelo original no se modifica.

---

## 15. Referencias y ubicación de los resultados

- Proyecto de investigación: `robertosantosx2/LEONES`.
- Rama de trabajo: `research/llm-asm-qwen4b-2026-11-26`.
- Pull request relacionado: [LEONES #291](https://github.com/robertosantosx2/LEONES/pull/291).
- Snapshot upstream empleado: `48feccbfd57cb669440f31ff64958d95bb8b848e`.
- Modelo: `Qwen/Qwen3-4B`, revisión `1cfa9a7208912126459214e8b04321603b3df60e`.
- Expediente local de evidencias: `projects/llm.asm-qwen4B/artifacts/msi-2026-11-29/avx-vnni-q8/`.

Los hashes incluidos en este documento identifican los artefactos registrados durante el experimento. La verificación final del expediente debe realizarse contra el manifiesto SHA-256 actualizado que acompañará a la entrega.
