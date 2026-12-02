# Evidencia Qwen3-4B en MSI — 2026-11-29

Este expediente conserva evidencia ligera de descarga, exportación,
validación estructural e inferencia CPU de Qwen3-4B.

## Alcance

- Checkpoint: `Qwen/Qwen3-4B`.
- Revisión HF: `1cfa9a7208912126459214e8b04321603b3df60c`.
- Commit upstream de `llm.asm`: `48feccbfd57cb669440f31ff64958d95bb8b848e`.
- Formato: ASMBIN v2, Q8_0, escalas FP16.
- Modelo exportado: 4.284.422.336 bytes.
- SHA-256 del modelo: `8d93d50192f834d592b3ac97ad333472d054b38aee9d609356eb57dd050bf7bc`.
- SHA-256 del manifiesto: `7d48f3d22cd57968bc24784db7316c76445478d94111336595ad1bfb35612fba`.

## Inferencia CPU: primera ejecución

Smoke test con `FAST_Q8=0`, contexto 128, cuatro hilos y máximo de ocho
tokens. Cargó el ASMBIN y generó dos tokens: `45578,13`.

- Prefill: 2,37 tok/s (20 tokens).
- Decode: 3,26 tok/s (2 tokens).
- Tiempo total: 8,79 s.
- RSS máximo: 4.188.656 KiB.
- Código de inferencia: 0.
- Integridad SHA-256 del modelo después de inferir: correcta.

La inferencia terminó correctamente, pero el runner falló posteriormente
al ejecutar el `trap EXIT`: `state` era local a una función que ya había
retornado. El estado se recuperó desde el log y la verificación del modelo.
La prueba aislada del arreglo del finalizador pasó en los casos de éxito,
fallo y limpieza.

## Inferencia CPU: repetición con el finalizador corregido

Se repitió el flujo completo usando el runner corregido. El proceso terminó
y el finalizador escribió directamente el estado final, sin recuperación
manual.

- Estado: `STATUS=PASS`.
- Código de salida: `EXIT_CODE=0`.
- Commit de la rama registrado: `cfb1cd19694f8013a33fbd6ca781b0167a369473`.
- Configuración: `FAST_Q8=0`, contexto 128, cuatro hilos, máximo ocho tokens.
- Tokens generados: `45578,13` (dos tokens).
- Prefill: 9,46 tok/s (20 tokens).
- Decode: 4,52 tok/s (2 tokens).
- Tiempo de inferencia: 2,38 s.
- RSS máximo: 4.189.948 KiB.
- SHA-256 del modelo después de inferir: coincide con el original.
- Finalización: `ENDED_UTC=2026-11-29T15:06:10Z`.

La segunda ejecución acredita el funcionamiento end-to-end del runner
corregido en esta configuración concreta. Las diferencias de tiempos entre
ambas ejecuciones no constituyen un benchmark controlado.

## Límites de la validación

Los resultados acreditan carga del modelo y generación real de dos tokens
en CPU. No acreditan calidad semántica, paridad con Hugging Face,
rendimiento sostenido, ejecución GPU ni compatibilidad general del runtime.

## Archivos

- `qwen3-4b-msi-metadata.json`: metadatos de la campaña MSI.
- `qwen3-4b-msi-export.json`: resultado estructurado de exportación.
- `qwen3-4b-msi-export.log`: log de exportación.
- `qwen3-4b-msi-export.state`: estado de exportación.
- `qwen3-4b-q8_0.asmbin.manifest.json`: manifiesto del ASMBIN.
- `qwen3-4b-cpu-inference.log`: log de la primera inferencia.
- `qwen3-4b-cpu-inference.state`: estado recuperado de la primera inferencia.
- `qwen3-4b-cpu-inference-rerun.log`: log de la repetición corregida.
- `qwen3-4b-cpu-inference-rerun.state`: estado final de la repetición.
- `SHA256SUMS`: hashes de los nueve archivos de evidencia anteriores.

El README y el propio `SHA256SUMS` no están incluidos en ese listado.
El modelo binario de 4,28 GB y el log de descarga no se incluyen en Git.
El binario permanece en el almacenamiento local MSI y puede verificarse
con el SHA-256 indicado arriba.
