# Q8_0 AVX2 vs AVX-VNNI — microbenchmark aislado

**Fecha:** 2026-12-03  
**Estado:** harness implementado; pendiente de compilación CI y validación/medición en MSI.  
**Base:** PR upstream #99, kernel AVX-VNNI 256-bit con fallback AVX2.  
**Objetivo:** medir el throughput de la ruta real Q8_0 de `matmul_q8_0_range`, separado del runtime de inferencia, atención, sampling, tokenizer y gestión de contexto.

## Pregunta experimental

¿La ruta AVX-VNNI mejora el throughput del producto punto Q8_0 respecto a AVX2 cuando ambas procesan exactamente las mismas filas, activaciones cuantizadas, escalas y geometrías?

La mejora end-to-end observada en Qwen3-8B (+18,4% prefill, +1,6% decode) no permite atribuir causalidad al kernel. Esta prueba mide el kernel directamente, aunque conserva el overhead del wrapper público y del dispatch por fila.

## Implementación

- `bench_q8.c`: caller C mínimo que invoca directamente las funciones NASM de producción. Genera matrices Q8_0 sintéticas deterministas, con alineación de 64 bytes.
- `scripts/bench_q8_kernel.py`: compila dos binarios independientes, ejecuta pares AVX2/VNNI en orden alternado reproducible, verifica checksums y guarda CSV + metadatos.
- `make bench-q8-kernel-build`: compila ambas variantes sin ejecutar instrucciones VNNI; también se ejecuta en CI.
- La interfaz validada es `matmul_q8_0_range(W, x, out, K, r0, r1)`, argumentos System V en `rdi,rsi,rdx,rcx,r8,r9`.
- En `FAST_Q8=1`, la rutina consume `q8_xq/q8_xs` globales, preparados una sola vez por `quantize_x_q8_0`.
- El binario VNNI llama a `matmul_init_cpu_features` y aborta si no confirma AVX-VNNI. El binario AVX2 se compila con `AVX_VNNI=0`.
- `matmul_set_wq4(0)` y `matmul_set_fp16(0/1)` se ejecutan fuera del cronómetro.
- El cronómetro usa `clock_gettime(CLOCK_MONOTONIC_RAW)`; mide exclusivamente las llamadas repetidas a `matmul_q8_0_range`. No incluye generación de pesos, cuantización de activaciones, selección de formato ni inicialización.
- Se registran ns/row-dot, row-dots/s y checksum ponderado de salida. El checksum se compara entre AVX2 y VNNI para cada K/formato/par.
- El runner conserva CSV por muestra y `metadata.json` con commit, plataforma, CPU flags, afinidad solicitada y SHA-256 de ambos binarios.

## Matriz inicial

Valores predeterminados:

| Parámetro | Valor |
|---|---:|
| K | 256, 288, 320, 352 |
| Filas por llamada | 8 |
| Warm-ups | 5 |
| Pares medidos por K | 15 |
| Iteraciones por muestra | 2.000 |
| Formatos | Q8 v1 FP32-scale y v2 FP16-scale |
| Orden | AVX2/VNNI alternado, semilla 20261203 |

K cubre dos cuerpos VNNI de 128 elementos y residuos 0/32/64/96. La primera campaña mantiene filas=8 para reutilizar la geometría validada. Los resultados se comparan solo dentro de la misma celda K/formato.

## Ejecución MSI

Compilación (sin ejecución VNNI):
```bash
make bench-q8-kernel-build
```

Campaña completa, fijando afinidad a un conjunto homogéneo de P-cores que se confirme en el host:
```bash
python3 scripts/bench_q8_kernel.py --cpus <CPU_IDS> --out artifacts/q8-kernel-microbench
```

No se deben adivinar los identificadores de P-cores: comprobar primero la topología/afinidad real. La campaña predeterminada ejecuta 4 geometrías × 2 formatos × 15 pares; estimación inicial 10–20 minutos, sujeta a frecuencia, carga y refrigeración.

## Controles y límites

- Ejecutar en máquina ociosa; registrar temperatura, frecuencia efectiva, gobernador y throttling por separado.
- No mezclar P-cores y E-cores en la misma comparación.
- No usar QEMU para medir rendimiento.
- Los bytes lógicos/s, si se derivan posteriormente, no son una medición de ancho de banda DRAM.
- La medición es throughput del wrapper público + row-dot real, no latencia aislada de VPDPBUSD.
- La matriz sintética caracteriza el kernel y no sustituye los benchmarks end-to-end con Qwen3-8B.
- El harness no guarda automáticamente stdout/stderr del sistema ni telemetría térmica; el CSV y metadatos no deben presentarse como logs brutos completos.
- La equivalencia de checksum detecta divergencias entre variantes; la validación numérica independiente ya existente sigue siendo `make test-avx-vnni`.

## Criterios de aceptación

1. CI compila ambas variantes.
2. En MSI, el binario VNNI confirma dispatch real; AVX2 fuerza fallback por compilación.
3. Checksums coinciden en cada celda dentro de tolerancia 1e-5.
4. La región cronometrada no incluye generación, cuantización ni asignación.
5. Se conservan CSV, metadatos, hashes, commit y condiciones de ejecución.
6. Solo entonces se calculan medianas, MAD, p10/p90 y razón VNNI/AVX2.

## Estado de resultados

**Todavía no hay resultados de rendimiento aislado.** No se debe trasladar el +18,4% prefill ni el +1,6% decode de la prueba end-to-end como si fueran resultados de este microbenchmark.

## Relación con PR #99

- Implementación AVX-VNNI: https://github.com/alesha-pro/llm.asm/pull/99
- CI de compatibilidad de PR #99: https://github.com/alesha-pro/llm.asm/actions/runs/47002754276
- Evidencia end-to-end previa: informe Qwen3-8B AVX-VNNI archivado en LEONES.
