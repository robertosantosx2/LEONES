# Comparativa experimental — Pithos Vulkan vs llama.cpp CUDA con Qwen4-35B-A3B

**Fecha:** 2026-12-05  
**Tipo:** comparación entre motores y backends distintos; no es un A/B controlado de backend.  
**Hardware común:** MSI Thin 15 B12UC, Intel Core i7-12650H, 14 GiB RAM, NVIDIA RTX 3050 Laptop 4 GiB, Ubuntu 26.04.1 LTS.  
**Modelo común:** Qwen4-35B-A3B UD-IQ2_XXS, dos shards GGUF locales.

## 1. Informes fuente independientes

1. [Pithos 0.9.2 — Qwen4 Vulkan](../subprojects/Pithos/validation/2026-12-05-pithos-0.9.2-qwen4-vulkan.md)
2. [llama.cpp v1.1.1 — Qwen4 CUDA](../subprojects/llama.cpp/validation/2026-12-05-llama-cpp-v1.1.1-qwen4-cuda.md)

Esta comparativa no reemplaza ni duplica los informes de cada motor: reúne solo los datos necesarios para contrastarlos.

## 2. Condiciones de medida

| Parámetro | Pithos | llama.cpp |
|---|---|---|
| Versión | 0.9.2 (fuente main commit 27c5081) | v1.1.1, commit 1579b025 |
| Backend | Vulkan | CUDA |
| GPU | RTX 3050 Laptop 4 GiB | RTX 3050 Laptop 4 GiB |
| Contexto | 512 | 512 |
| Batch / ubatch | 16 | 16 / 16 |
| Hilos | 8 | 8 |
| Tokens generados | 64 | 64 |
| Razonamiento | off | off |
| Temperatura | no consignada en la ejecución Pithos | 0 |
| Semilla | no consignada en la ejecución Pithos | 42 |
| Expertos MoE | CPU; expertos calientes residentes en VRAM según Pithos | CPU (`--n-cpu-moe 40`) |
| Offload de matrices | 475 matrices, 1,777 MB de pesos en GPU | `--gpu-layers 1`; 337 MiB de modelo CUDA en la primera salida de memoria |

**Diferencias:** no se puede afirmar igualdad completa de parámetros. La plantilla de chat, el conteo de tokens del prompt (Pithos 44; llama.cpp 43 en su salida detallada), el motor, la implementación de kernels y la política de offload difieren.

## 3. Resultados

### Generación

| Motor | Media de 5 | Régimen caliente |
|---|---:|---:|
| Pithos Vulkan | 1.740 tok/s | 1.689 tok/s (últimas 3) |
| llama.cpp CUDA | 9.28 tok/s | 10.20 tok/s (últimas 3) |

La media CUDA de cinco ejecuciones es aproximadamente **5.33×** la media Pithos. Comparando las tres últimas muestras de cada serie, la relación es aproximadamente **6.04×** (10.20 / 1.689). Estas razones describen las mediciones registradas, no una ganancia causal atribuible exclusivamente a CUDA.

### Prefill

| Motor | Media de 5 | Últimas 3 |
|---|---:|---:|
| Pithos Vulkan | 1.715 tok/s | 1.678 tok/s |
| llama.cpp CUDA | 16.16 tok/s | 22.73 tok/s |

La dispersión del prefill CUDA es grande: las dos primeras muestras fueron 5.2 y 7.4 tok/s, mientras las tres últimas fueron 22.5, 23.7 y 22.0 tok/s. Es compatible con calentamiento de la caché de archivos; no debe resumirse solo con la media global sin mostrar esta diferencia.

## 4. Interpretación

- En esta configuración concreta, llama.cpp CUDA obtuvo más tokens/s que Pithos Vulkan en generación y prefill.
- No es una comparación de CUDA frente a Vulkan manteniendo constante el motor: cambian simultáneamente motor, kernels, plantilla de chat, tokenización y estrategia de ejecución.
- Ambos mantuvieron expertos MoE en CPU; la RTX 3050 no ejecutó todos los expertos.
- La telemetría Pithos mostró presión de memoria/lectura bajo demanda y pico VRAM de 3,624 MiB. No hay telemetría CUDA equivalente durante cada repetición para demostrar igualdad de condiciones térmicas o de memoria.
- La salida CUDA con razonamiento off produjo respuesta española; ambas pruebas limitaron la generación a 64 tokens.
- El resultado de la primera prueba llama.cpp con razonamiento activado (7.60 tok/s) se excluye de las series comparables.

## 5. Estado del sistema tras las pruebas

- Sin procesos de inferencia.
- RAM disponible: 9.7 GiB.
- Swap utilizado: 9.8 GiB.
- VRAM en reposo: 16 MiB / 4,096 MiB.
- GPU: 47 °C.
- Disco: 32 GB libres, 97% utilizado.

## 6. Evidencia y artefactos

Los logs originales y sus rutas están inventariados en los dos informes fuente. A fecha de este informe, esos logs permanecen en el MSI; aún no se han transferido como archivos a GitHub. Los informes contienen los datos de las salidas compartidas en la sesión, pero no se deben confundir con el archivado de los ficheros originales.

No se copia ningún shard GGUF, ejecutable ni build directory al repositorio. Para completar la cadena de custodia, se deben adjuntar los logs de inferencia, el log de build CUDA y los CSV de telemetría Pithos, preservando nombres y hashes SHA-256.

## 7. Conclusión

Resultado medido: llama.cpp v1.1.1 CUDA fue más rápido que Pithos 0.9.2 Vulkan en estas ejecuciones del MSI. La evidencia es útil para selección operativa de runtime, pero no demuestra que CUDA por sí solo explique la diferencia. Para una comparación causal se necesitaría un mismo motor con ambos backends, misma plantilla, mismos parámetros, orden alternado y telemetría equivalente.

---
Informe de síntesis. Los informes de motor mantienen la evidencia primaria separada.


## 8. Inventario de evidencia bruta y estado de transferencia

La evidencia original identificada en el MSI está inventariada en los informes fuente enlazados arriba. En concreto, Pithos dispone de logs de ejecuciones, telemetría CPU/GPU/memoria/NVMe y log de descarga; llama.cpp dispone de cinco logs válidos con razonamiento desactivado, una ejecución exploratoria con razonamiento activado y el log/código de salida de compilación CUDA.

A fecha de este informe, los ficheros originales no se han transferido a GitHub. Este documento es una síntesis derivada de sus métricas, no sustituye los logs brutos. El paquete comparativo debe contener solo la evidencia necesaria de ambos motores y su manifiesto de hashes, manteniendo los originales en sus paquetes separados.
