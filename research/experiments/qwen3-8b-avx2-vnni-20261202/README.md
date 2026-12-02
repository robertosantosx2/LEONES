# Qwen3-8B Q8_0 — campaña A/B AVX2 frente a AVX-VNNI

**Fecha:** 2026-12-02
**Estado:** PASS — campaña completada, código de salida 0
**Tipo:** experimento de rendimiento CPU, comparación emparejada A/B
**Modelo:** Qwen3-8B Q8_0

## 1. Objetivo

Comparar los caminos AVX2 y AVX-VNNI de `llm.asm` en inferencia CPU
con Qwen3-8B Q8_0, manteniendo constantes el modelo, la configuración,
los prompts, los hilos y la afinidad de CPU.

La campaña permite evaluar el comportamiento observado en esta máquina.
No pretende demostrar que una ISA sea universalmente superior.

## 2. Plataforma

- Equipo: MSI Thin 15 B12UC.
- CPU: Intel Core i7-12650H (6 P-cores + 4 E-cores, 16 hilos).
- RAM instalada: 16 GB.
- GPU: NVIDIA RTX 3050 Laptop, 4 GB; no utilizada.
- Sistema: Ubuntu 26.04.1 LTS.
- Ejecución: CPU-only.
- Hilos: 4.
- Afinidad: CPU 4–7.
- `FAST_Q8=1`.

## 3. Modelo e identidad

- Modelo: Qwen3-8B Q8_0.
- Tamaño: 8,713,535,680 bytes.
- SHA-256: `7ec60f1784797259fad13e13339f342a9fb84881cc9dd6ac4513b7777d0a5c5f`.
- Contexto: 2048 tokens.
- Generación: 512 tokens por turno.
- Turnos por ejecución: 2.
- Prompts: 130 y 84 tokens, respectivamente.

## 4. Metodología

- 2 warmups, excluidos de las mediciones.
- 10 pares A/B.
- 20 ejecuciones medidas en total.
- Orden alternado por pareja para reducir sesgos de orden.
- Cada ejecución procesa los dos turnos definidos.
- Se conservaron los resultados individuales y los registros originales.
- No se eliminaron observaciones por su rendimiento.

## 5. Resultado agregado

| Métrica | AVX2 | AVX-VNNI |
|---|---:|---:|
| Prefill agregado | 4.8779 tok/s | 4.8242 tok/s |
| Decode agregado | 4.3264 tok/s | 4.2730 tok/s |
| RSS máximo | 8,254,700 KB | 8,254,700 KB |
| Swap-in pages | 306,549 | 249,451 |
| Swap-out pages | 563,156 | 99,532 |

Diferencia descriptiva VNNI frente a AVX2:

- Prefill: aproximadamente -1.10%.
- Decode: aproximadamente -1.23%.

Las velocidades agregadas se toman del `summary.txt` generado por el runner;
no son la media aritmética simple de las velocidades redondeadas por turno.

## 6. Comparación emparejada y estadística

- Diferencia media de tiempo transcurrido (VNNI − AVX2): +3.3580 s.
- IC del 95% de la diferencia emparejada: [-23.7525, +30.4685] s.
- Parejas cuyo tiempo favoreció VNNI: 4.
- Parejas cuyo tiempo favoreció AVX2: 6.
- P-value: NOT_COMPUTED.

El intervalo incluye cero. Por tanto, estos datos no permiten afirmar
una diferencia estadísticamente concluyente ni declarar un ganador.

## 7. Incidencias y factores de confusión

Se observó actividad importante de paginación durante la campaña:

- AVX2: 306,549 páginas swap-in y 563,156 swap-out.
- VNNI: 249,451 páginas swap-in y 99,532 swap-out.
- RSS máximo idéntico: 8,254,700 KB.

La presión de memoria y el comportamiento de swap pueden afectar al tiempo
transcurrido y a la estabilidad de las mediciones. Las diferencias pequeñas
de throughput no deben atribuirse causalmente a las instrucciones AVX2/VNNI
sin una campaña adicional con presión de memoria controlada.

No se ha calculado un p-value en el informe original del runner. No debe
interpretarse el IC de tiempo como una prueba de significación de las métricas
de throughput.

## 8. Interpretación

En esta campaña concreta, AVX2 obtuvo un throughput agregado ligeramente
superior al de VNNI:

- +1.10% en prefill respecto a VNNI.
- +1.23% en decode respecto a VNNI.

La diferencia es pequeña y el intervalo de confianza del tiempo emparejado
incluye cero. La paginación fue considerable y desigual entre caminos.

**Conclusión:** no hay evidencia suficiente para promover AVX-VNNI como
predeterminado ni para afirmar una ventaja robusta de AVX2. Se conserva
AVX2 como referencia de esta campaña; VNNI queda como alternativa sin
ventaja demostrada en estas condiciones.

## 9. Identidad del software y trazabilidad

- Repositorio upstream: https://github.com/alesha-pro/llm.asm
- Commit upstream probado: `48feccbfd57cb669440f31ff64958d95bb8b848e`
- Repositorio de evidencia: https://github.com/robertosantosx2/LEONES
- Commit LEONES con corrección del runner: `c5cff715971b713114de1f5e7b4b7448a3f786f8`
- PR LEONES #303: https://github.com/robertosantosx2/LEONES/pull/303
- PR LEONES #304: https://github.com/robertosantosx2/LEONES/pull/304
- CI de regresión del runner, run #13:
  https://github.com/robertosantosx2/LEONES/actions/runs/46825594085

Runner utilizado:
- SHA-256: `93adc51a648ff8fff55adcebecc830c96f6ceba7c24545b4706ec49c25051f84`
- Fuente:
  https://raw.githubusercontent.com/robertosantosx2/LEONES/research/llm-asm-qwen8b-2026-11-30/projects/llm.asm-qwen4B/tools/run_qwen3_8b_avx2_vnni_ab_10x512_msi.sh

## 10. Artefactos originales

El directorio `raw/` contiene la extracción íntegra del paquete original
de la campaña, incluyendo los logs, estado, TSV, resumen y demás ficheros
que estaban en el JOB local.

Se conserva además el TAR original:

`qwen3-8b-avx2-vnni-20261202-raw.tar.gz`

SHA-256 del TAR original:

`3427290fd5d1971b7b1f1903daea4d4d350a6e1b10c7ec50b11c9ae9b2b9d271`

SHA-256 de los ficheros extraídos: `raw/SHA256SUMS`.

Hashes comunicados para los artefactos principales:

| Artefacto | SHA-256 |
|---|---|
| summary.txt | `75b27adb1ffbecc601be2f913f5983c41d1b379f1059d38875194acfec43e0fd` |
| results.tsv | `964af441bc5b4ca722300d0b056ab4d0af60078dfadcc665b82ba07680b652c5` |
| paired.tsv | `76e0f3e844c5f69f2ab2eedd02874f88ffd73f4987c166b5a4a50ba05aa3e9b8` |
| SHA256SUMS del JOB | `a01a0306e7ea7287c3ffea86b29d0fd6eb40536f3efce1723a12381f5875db0a8` |

Los hashes anteriores identifican los artefactos de la campaña según los
registros aportados. `raw/SHA256SUMS` permite verificar los ficheros
contenidos en el paquete efectivamente archivado.

## 11. Reproducibilidad y límites

Esta documentación distingue entre:
1. resultados agregados comunicados por el runner;
2. ficheros originales preservados en `raw/`;
3. interpretación técnica de los resultados.

No se reconstruyen valores individuales que no estén presentes en los
ficheros archivados. Para análisis posteriores deben utilizarse los TSV
originales, no transcripciones manuales ni cifras redondeadas de este resumen.

La campaña es específica del MSI Thin 15 B12UC, del modelo identificado
por SHA-256 y de los commits y parámetros consignados aquí.
