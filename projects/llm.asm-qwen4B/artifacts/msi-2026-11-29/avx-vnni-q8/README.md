# Evidencias AVX2 / AVX-VNNI — Qwen3-4B

Fecha: 2026-11-29
Plataforma: MSI Thin 15 B12UC, Intel Core i7-12650H, Ubuntu 26.04.1 LTS.
Alcance: validación CPU-only. No se utilizó CUDA ni GPU.

## Contenido

- `platform.txt`: plataforma y capacidades detectadas.
- `microbench-v2/`: microbenchmark AVX2 frente a AVX-VNNI y repetición.
- `integration/`: fuentes integrados, copias previas y parches.
- `differential/`: prueba diferencial del kernel integrado.
- `ab/`: resultados de las dos rondas A/B de inferencia.

## Resultados principales

- Microbenchmark V2: ventaja VNNI de aproximadamente 1,325–1,337x.
- Kernel integrado: 22/22 casos diferenciales exactos, diferencia máxima 0.
- Inferencia completa: mejora preliminar del 2,31 % en decode y 1,31 % en tiempo total.
- Prefill: VNNI fue un 1,51 % más lento en las mediciones agregadas.

La mejora en inferencia es modesta y preliminar. Dos rondas no bastan
para establecer significación estadística ni recomendar una integración
definitiva.

## Informe

El análisis completo está en:

`projects/llm.asm-qwen4B/docs/INFORME_AVX_VNNI_Q8_QWEN3_4B_2026-11-29.md`

`INFORME_SHA256.txt` registra su hash SHA-256.

## Integridad

`SHA256SUMS` contiene los hashes de los archivos de este expediente,
incluidos este README y `INFORME_SHA256.txt`. Se excluye únicamente
el propio manifiesto.

Verificación:

```bash
sha256sum -c SHA256SUMS
