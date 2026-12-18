# Validación A/B AVX2 frente a AVX-VNNI en Qwen3-0.6B (MSI, 2026-11-30)

**Proyecto:** llm.asm  
**Repositorio de investigación:** robertosantosx2/LEONES  
**Rama:** `research/qwen3-0.6b-avx-vnni-msi-2026-11-30`  
**Fecha de ejecución:** 2026-11-30 (hora local CET)  
**Plataforma:** MSI Thin 15 B12UC, Intel Core i7-12650H  
**Estado:** primera campaña A/B completada; resultados preliminares, no concluyentes.

---

## 1. Objetivo

Medir el efecto de la ruta AVX-VNNI sobre la inferencia completa de Qwen3-0.6B Q8_0, comparándola con la ruta AVX2 bajo condiciones idénticas.

Esta campaña complementa la integración y las pruebas de Qwen3-4B documentadas en el [informe anterior](../llm.asm-qwen4B/docs/INFORME_AVX_VNNI_Q8_QWEN3_4B_2026-11-29.md). No se debe extrapolar el resultado de un tamaño de modelo al otro.

## 2. Plataforma y condiciones

| Parámetro | Valor |
|---|---|
| Equipo | MSI Thin 15 B12UC |
| CPU | Intel Core i7-12650H |
| ISA disponible | AVX2, AVX-VNNI, FMA |
| Sistema | Ubuntu 26.04.1 LTS |
| Ejecución | CPU-only |
| Afinidad | CPU 4-7 (`taskset -c 4-7`) |
| Hilos | 4 |
| Contexto | 1024 tokens |
| Prompt | idéntico en todas las ejecuciones |
| Tokens generados | 128 por ejecución medida |
| Semilla | 42 |
| Calentamiento | 16 tokens por variante, excluidos |
| Repeticiones | 5 rondas emparejadas |
| Orden | alternado por ronda |
| Prioridad | `nice -n 10`, `ionice -c 2 -n 7` |

Prompt utilizado:

> A small engineering team is building a local language model inference engine. The system loads quantized neural network weights into memory, processes an input prompt, and generates a response one token at a time. The engineers want to compare two CPU implementations under identical conditions. One implementation uses AVX2 instructions, while the other can use AVX-VNNI instructions when the processor supports them. They must keep the model, tokenizer, thread count, CPU affinity, context length, prompt, and generation settings unchanged. Explain the main factors that can affect the reliability of this performance experiment.

Secuencia de ejecución:
- Warmup VNNI (16 tokens), excluido.
- Warmup AVX2 (16 tokens), excluido.
- Rondas impares: VNNI y después AVX2.
- Rondas pares: AVX2 y después VNNI.

El benchmark terminó con `BENCHMARK_AB=PASS`; el archivo de salida registró código `0`. Las diez ejecuciones medidas terminaron con código `0`.

## 3. Modelo y artefactos

Modelo: `Qwen/Qwen3-0.6B`  
Revisión de Hugging Face: `c1899de289a04d12100db370d81485cdf75e47ca`

Formato local:
- ASMBIN v2.
- Q8_0.
- Escalas FP16.
- Tamaño: 643.469.504 bytes (613,66 MiB).

SHA-256 del modelo:

`14dc92c18dfd4182be6627558f716b9e7c5ebf9bc657b0ff700304e5a6502796`

Ejecutables medidos:

| Variante | Ruta de build | SHA-256 |
|---|---|---|
| AVX2 forzado | `build-avx2/asm-llm` | `74a952253d011f0a266e2c6220e9f326d988c4507ca6ecb80bcc69abcae41267` |
| AVX-VNNI con detección runtime | `build-vnni/asm-llm` | `b9ad7604a4d2d282bf596180e2bb163e3d17d458812f458ccd6db71632f796bf` |

La variante AVX2 se compiló con `Q8_FORCE_AVX2=1`, que deja el indicador de dispatch VNNI a cero. La variante VNNI conserva la detección de capacidades original. Ambas mantienen los kernels dentro de la misma revisión de código base; el override AVX2 es una instrumentación local exclusiva de este benchmark y no forma parte del parche propuesto para upstream.

El árbol de benchmark se creó separado del checkout de validación del PR #54. No se modificó el checkout de validación.

## 4. Resultados por ronda

### 4.1. Decode

Tiempos de decode medidos para 128 tokens:

| Ronda | Orden | AVX2 (ms) | AVX-VNNI (ms) | Mejor tiempo |
|---:|---|---:|---:|---|
| 1 | VNNI → AVX2 | 2.330,82 | 2.656,52 | AVX2 |
| 2 | AVX2 → VNNI | 2.448,76 | 2.233,38 | VNNI |
| 3 | VNNI → AVX2 | 2.250,40 | 2.239,64 | VNNI |
| 4 | AVX2 → VNNI | 2.242,28 | 2.383,95 | AVX2 |
| 5 | VNNI → AVX2 | 2.257,50 | 2.245,14 | VNNI |

| Métrica agregada | AVX2 | AVX-VNNI |
|---|---:|---:|
| Tokens generados | 640 | 640 |
| Tiempo acumulado | 11.529,76 ms | 11.758,63 ms |
| Rendimiento agregado | 55,51 tok/s | 54,43 tok/s |
| Tiempo medio por ejecución | 2.305,95 ms | 2.351,73 ms |

Tomando AVX2 como referencia, AVX-VNNI empleó aproximadamente un **1,99 % más de tiempo de decode** en esta campaña. Expresado como rendimiento agregado, AVX2 obtuvo aproximadamente un **1,98 % más de tokens/s**.

### 4.2. Prefill

El prompt produjo 126 tokens de prefill en cada ejecución:

| Ronda | AVX2 (ms) | AVX-VNNI (ms) |
|---:|---:|---:|
| 1 | 1.731,50 | 1.616,72 |
| 2 | 1.582,48 | 1.562,38 |
| 3 | 1.586,74 | 1.563,04 |
| 4 | 1.573,91 | 1.667,61 |
| 5 | 1.572,09 | 1.593,92 |
| **Total** | **8.046,72** | **8.003,67** |

| Métrica agregada | AVX2 | AVX-VNNI |
|---|---:|---:|
| Tokens de prefill | 630 | 630 |
| Tiempo acumulado | 8.046,72 ms | 8.003,67 ms |
| Rendimiento agregado | 78,29 tok/s | 78,71 tok/s |

La diferencia agregada de prefill favorece a AVX-VNNI aproximadamente un **0,54 %**. Es una diferencia pequeña y no debe interpretarse como una mejora demostrada.

### 4.3. Memoria y ejecución

- RSS máximo registrado en las ejecuciones medidas: **688.056 KiB** para ambas variantes.
- Swaps registrados por `/usr/bin/time -v`: **0**.
- Fallos mayores de página: **0** en las ejecuciones observadas.
- CPU utilizada: aproximadamente 396 % en las dos últimas ejecuciones.
- Todas las ejecuciones medidas terminaron con `Exit status: 0`.

Calentamientos excluidos:
- VNNI: prefill 80,92 tok/s; decode 58,54 tok/s.
- AVX2: prefill 80,45 tok/s; decode 57,85 tok/s.

Los calentamientos no se incluyen en las métricas agregadas.

## 5. Interpretación

1. **No se observa una mejora consistente de decode con AVX-VNNI** en esta primera campaña de Qwen3-0.6B. AVX2 queda ligeramente por delante en el agregado.
2. **Prefill prácticamente empatado**, con una diferencia inferior al 1 % a favor de VNNI.
3. **Memoria residente idéntica** en el máximo registrado.
4. La ronda 1 muestra una diferencia anómala: el decode VNNI tarda 2.656,52 ms, frente a 2.330,82 ms en AVX2. En la ronda 2, el resultado se invierte. Esta variabilidad impide atribuir diferencias pequeñas a la ISA con confianza.
5. El resultado de inferencia completa no invalida el microbenchmark aislado del kernel: ambos experimentos miden niveles distintos. La inferencia incluye otras operaciones, movimiento de datos, atención, embeddings, gestión de hilos y costes de runtime.

**Conclusión provisional:** con cinco rondas de 128 tokens, no hay evidencia de una aceleración de inferencia completa atribuible a AVX-VNNI en Qwen3-0.6B sobre este MSI. No se debe presentar la ruta VNNI como una mejora de extremo a extremo para este modelo a partir de estos datos.

## 6. Limitaciones

- Solo se ha evaluado un equipo y una configuración de CPU.
- Cinco rondas por variante son insuficientes para una conclusión estadística robusta.
- El contexto se fijó en 1024 y la generación en 128 tokens.
- No se han calculado intervalos de confianza ni se ha realizado una prueba estadística formal.
- La primera ronda presenta una diferencia de decode grande que puede estar relacionada con variación de frecuencia, temperatura, carga del sistema u otros factores externos.
- El override de AVX2 es una modificación local de benchmark; debe mantenerse separado de los cambios destinados a upstream.

## 7. Siguiente fase propuesta

La siguiente campaña deberá ampliar la duración de cada medición y el número de pares:

- 10 rondas emparejadas.
- 512 tokens generados por ejecución.
- Mismo modelo, hash, prompt, semilla, contexto, afinidad y cuatro hilos.
- Orden alternado por ronda.
- Un calentamiento por variante, excluido.
- Registrar tiempos completos, tok/s, RSS, tiempo de pared, temperatura/frecuencia si se pueden recoger sin interferir significativamente y códigos de salida.
- Calcular media, mediana, desviación estándar, coeficiente de variación y diferencias emparejadas por ronda.
- No declarar ganador si la diferencia queda dentro de la variabilidad observada.

Esta siguiente fase requiere una nueva ejecución local en el MSI. El presente documento registra únicamente la campaña completada el 30 de noviembre de 2026; no afirma que la segunda campaña se haya ejecutado.

## 8. Relación con el trabajo upstream

- PR de integración AVX-VNNI: [robertosantosx2/llm.asm #54](https://github.com/robertosantosx2/llm.asm/pull/54).
- Informe previo Qwen3-4B: [informe de integración y A/B](https://github.com/robertosantosx2/LEONES/blob/research/llm-asm-qwen4b-2026-11-26/projects/llm.asm-qwen4B/docs/INFORME_AVX_VNNI_Q8_QWEN3_4B_2026-11-29.md).
- Revisión del código upstream utilizada para el benchmark: `388d0cb5379eab5eed6b04374903dcbc637c4cc0`.

---

**Estado final de esta campaña:** `PASS` en ejecución y recopilación de métricas; resultado de rendimiento **inconcluso** respecto a una ventaja de AVX-VNNI en inferencia completa.


## 9. Segunda campaña A/B: 10 rondas × 512 tokens (2026-11-30)

La segunda campaña amplía la generación de 128 a 512 tokens por ejecución y duplica las rondas emparejadas. Se ejecutó sobre los mismos binarios y modelo, verificados por SHA-256 antes de comenzar.

### 9.1. Condiciones y validación

| Parámetro | Valor |
|---|---|
| Rondas | 10 emparejadas |
| Tokens generados | 512 por ejecución |
| Warmup | 16 tokens por variante, excluidos |
| Orden | alternado: VNNI→AVX2 en impares; AVX2→VNNI en pares |
| Hilos / afinidad | 4 / CPU 4-7 |
| Contexto / semilla | 1024 / 42 |
| Prioridad | `nice -n 10`, `ionice -c 3` (idle) |
| Ejecuciones medidas | 20, todas con código 0 |
| Resultado del runner | `BENCHMARK_10X512=PASS`, `benchmark.exit=0` |

Los tres artefactos coincidieron con los hashes registrados en la sección 3: AVX2 `74a95225…e41267`, VNNI `b9ad7604…f796bf` y modelo `14dc92c1…502796`. No hubo fallos mayores de página ni swaps en ninguna ejecución medida. El RSS máximo observado fue 774.200 KiB.

### 9.2. Tiempos por ronda

Tiempos de pared de las fases reportadas por el motor; cada ejecución procesó 126 tokens de prefill y generó 512 tokens.

| Ronda | Orden | AVX2 prefill (ms) | VNNI prefill (ms) | AVX2 decode (ms) | VNNI decode (ms) |
|---:|---|---:|---:|---:|---:|
| 1 | VNNI→AVX2 | 1.568,32 | 1.617,05 | 9.913,25 | 10.481,05 |
| 2 | AVX2→VNNI | 1.569,82 | 1.562,66 | 9.944,54 | 9.894,89 |
| 3 | VNNI→AVX2 | 1.572,70 | 1.564,50 | 9.957,40 | 9.880,71 |
| 4 | AVX2→VNNI | 1.573,97 | 1.618,44 | 9.991,06 | 10.244,78 |
| 5 | VNNI→AVX2 | 1.879,72 | 1.864,21 | 10.139,51 | 11.957,38 |
| 6 | AVX2→VNNI | 1.587,92 | 1.577,64 | 10.039,78 | 9.980,40 |
| 7 | VNNI→AVX2 | 1.612,98 | 1.577,40 | 10.339,93 | 9.978,96 |
| 8 | AVX2→VNNI | 1.586,63 | 2.009,72 | 10.166,58 | 10.444,96 |
| 9 | VNNI→AVX2 | 1.953,99 | 1.580,87 | 10.758,47 | 11.755,76 |
| 10 | AVX2→VNNI | 1.592,26 | 1.577,92 | 10.384,20 | 10.152,62 |

### 9.3. Estadística agregada

Tok/s agregados calculados como total de tokens dividido por la suma de tiempos de fase; mediana de tok/s calculada a partir de la mediana de los tiempos por ejecución.

| Métrica | AVX2 | AVX-VNNI |
|---|---:|---:|
| Decode medio | 50,38 tok/s | 48,87 tok/s |
| Decode mediano | 50,75 tok/s | 50,20 tok/s |
| Decode: desviación estándar del tiempo | 265,10 ms | 758,36 ms |
| Decode: CV del tiempo | 2,61 % | 7,24 % |
| Prefill medio | 76,37 tok/s | 76,13 tok/s |
| Prefill mediano | 79,38 tok/s | 79,78 tok/s |
| Prefill: desviación estándar del tiempo | 142,44 ms | 153,67 ms |
| Prefill: CV del tiempo | 8,63 % | 9,28 % |

En decode, AVX2 acumuló 101.634,72 ms y VNNI 104.771,51 ms para 5.120 tokens cada uno. VNNI necesitó un **3,09 % más de tiempo medio** (313,68 ms por ejecución); AVX2 obtuvo un rendimiento agregado **3,09 % superior**. La diferencia emparejada VNNI−AVX2 fue positiva en 5 rondas y negativa en 5.

En prefill, AVX2 acumuló 16.498,31 ms y VNNI 16.550,41 ms para 1.260 tokens cada uno. La diferencia media fue de solo **5,21 ms (0,32 %)** a favor de AVX2 en tiempo; el resultado es prácticamente un empate.

### 9.4. Prueba emparejada e interpretación

Se aplicó una prueba t emparejada bilateral sobre los tiempos por ronda (n=10):

| Fase | Diferencia media VNNI−AVX2 | IC 95 % de la diferencia | p |
|---|---:|---:|---:|
| Decode | +313,68 ms (+3,09 %) | −161,75 a +789,11 ms | 0,170 |
| Prefill | +5,21 ms (+0,32 %) | −130,57 a +140,99 ms | 0,933 |

Ambos intervalos incluyen cero; no se demuestra una diferencia estadísticamente significativa. La dispersión de decode es mayor en VNNI, afectada por resultados lentos en las rondas 5 y 9. También aparecen desviaciones puntuales de prefill en las rondas 5, 8 y 9. No se excluyeron datos ni se atribuye una causa concreta: no se registraron temperatura ni frecuencia durante esta campaña.

**Conclusión de la segunda campaña:** tampoco se demuestra una aceleración de inferencia completa atribuible a AVX-VNNI en Qwen3-0.6B. El promedio de decode favorece a AVX2, pero la variabilidad y el intervalo de confianza impiden proclamar un ganador estadístico. Prefill está esencialmente empatado. La ventaja de aproximadamente 1,33× del microbenchmark aislado de cuatro acumuladores sigue siendo un resultado de microbenchmark, no una mejora end-to-end.

La campaña queda validada como ejecución y recopilación de datos (`PASS`), no como prueba de superioridad de una ISA. El resultado se limita a este MSI, estos binarios, este modelo y esta configuración.

