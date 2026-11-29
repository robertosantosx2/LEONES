# Evidencia Qwen3-4B en MSI — 2026-11-29

Este expediente conserva evidencia ligera de la descarga, exportación,
validación estructural e inferencia CPU de Qwen3-4B.

## Alcance

- Checkpoint: `Qwen/Qwen3-4B`.
- Revisión HF: `1cfa9a7208912126459214e8b04321603b3df60c`.
- Commit upstream de `llm.asm`: `48feccbfd57cb669440f31ff64958d95bb8b848e`.
- Formato: ASMBIN v2, Q8_0, escalas FP16.
- Modelo exportado: 4.284.422.336 bytes.
- SHA-256 del modelo: `8d93d50192f834d592b3ac97ad333472d054b38aee9d609356eb57dd050bf7bc`.
- SHA-256 del manifiesto: `7d48f3d22cd57968bc24784db7316c76445478d94111336595ad1bfb35612fba`.

## Inferencia CPU

Smoke test realizado con `FAST_Q8=0`, contexto 128, cuatro hilos y
máximo de ocho tokens. El proceso cargó el ASMBIN y generó dos tokens:
`45578,13`. El proceso de inferencia terminó con código 0.

- Prefill: 2,37 tok/s (20 tokens).
- Decode: 3,26 tok/s (2 tokens).
- Tiempo total: 8,79 s.
- RSS máximo: 4.188.656 KiB.
- SHA-256 del modelo después de inferir: coincide con el original.

El resultado acredita carga y generación en esta configuración concreta.
No acredita calidad semántica, paridad con Hugging Face, rendimiento
sostenido, ejecución GPU ni compatibilidad general del runtime.

## Incidencia del finalizador

La inferencia terminó correctamente, pero el runner original tuvo un error
de shell al ejecutar el trap de salida: la variable `state` era local a una
función que ya había retornado. El estado se recuperó posteriormente a partir
del log completo y de la verificación de integridad del modelo.

El arreglo local mantiene las variables necesarias en el ámbito del shell
worker. La prueba aislada del finalizador pasó tanto en el caso de éxito como
en el caso de fallo (código 7), incluyendo limpieza. La sintaxis del runner
también fue comprobada con `bash -n`.

La recuperación del estado no equivale a una segunda ejecución del modelo
con el runner corregido. No se atribuye al estado recuperado un `PR_HEAD`:
ese dato no quedó registrado.

## Archivos

- `qwen3-4b-msi-metadata.json`: metadatos de la campaña MSI.
- `qwen3-4b-msi-export.json`: resultado estructurado de exportación.
- `qwen3-4b-msi-export.log`: log de exportación.
- `qwen3-4b-msi-export.state`: estado de exportación.
- `qwen3-4b-q8_0.asmbin.manifest.json`: manifiesto del ASMBIN.
- `qwen3-4b-cpu-inference.log`: log de inferencia CPU.
- `qwen3-4b-cpu-inference.state`: estado recuperado de inferencia.
- `SHA256SUMS`: hashes de todos los archivos anteriores.

El modelo binario de 4,28 GB y el log de descarga no se incluyen en Git.
El binario permanece en el almacenamiento local MSI y puede verificarse
con el SHA-256 indicado arriba.
