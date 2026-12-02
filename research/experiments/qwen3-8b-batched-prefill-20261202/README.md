# Qwen3-8B Q8_0 — validación MSI del prefill batched de upstream #80

**Estado:** campaña MSI completada; resultados A/B registrados.  
**Objetivo:** medir el efecto de prefill por lotes de 32 tokens frente a prefill token a token, en el mismo binario y con el mismo modelo.

## 1. Identidad del código

- Upstream: https://github.com/alesha-pro/llm.asm
- PR: https://github.com/alesha-pro/llm.asm/pull/80
- Merge commit fijado: 3acd9ddcb2a930165bd14ff3a8e678315a519977
- Este commit incorpora #80 sobre la línea de Q4 ya integrada.
- CI del merge commit: https://github.com/alesha-pro/llm.asm/actions/runs/46927508594 — **success**.
- El binario se compila una sola vez con FAST_Q8=1; A/B cambia exclusivamente el flag runtime --no-batch.

## 2. Modelo y plataforma

- Modelo: Qwen3-8B Q8_0, formato .asmbin.
- Tamaño esperado: 8,713,535,680 bytes.
- SHA-256 esperado: 7ec60f1784797259fad13e13339f342a9fb84881cc9dd6ac4513b7777d0a5c5f.
- MSI Thin 15 B12UC, Intel Core i7-12650H, 16 GB RAM.
- CPU-only; GPU deshabilitada.
- 4 hilos, afinidad CPU 4–7.
- Contexto: 2048 tokens.
- Prompts idénticos a la campaña MSI Qwen3-8B del 2026-12-02: 130 y 84 tokens.
- Generación limitada a 1 token por turno para aislar el coste de prefill y no contaminar el tiempo con decode prolongado.

## 3. Variantes

| Variante | Configuración |
|---|---|
| batch32 | Comportamiento predeterminado de #80: prefill en chunks de hasta 32 tokens |
| tokenwise | Mismo binario y parámetros, añadiendo --no-batch |

La comparación mantiene constantes modelo, pesos, compilación, prompts, contexto, hilos y afinidad. Solo cambia el modo de prefill.

## 4. Diseño experimental

- 2 warmups, uno por variante, excluidos del análisis.
- 10 parejas medidas (20 ejecuciones).
- Orden alternado por pareja: batch32/tokenwise y tokenwise/batch32.
- Cada ejecución procesa los dos prompts en una sesión --chat.
- Se registran tokens de prompt, prefill ms/tok/s, tiempo total, RSS máximo, major/minor faults y swap-in/swap-out.
- El runner se ejecuta en segundo plano con nohup, setsid, nice 10 e ionice -c2 -n7.
- Se aborta si la memoria disponible cae por debajo de 2 GiB o el swap libre por debajo de 2 GiB.
- El runner verifica tamaño y SHA-256 del modelo antes y después de cada ejecución.
- No se calcula p-value. Se informa diferencia emparejada de tiempo de prefill e IC del 95%; la interpretación se deriva automáticamente del signo del intervalo. El tiempo total de proceso se conserva como diagnóstico, separado del tiempo de prefill.

## 5. Ejecución MSI

El modelo se espera en $HOME/models/qwen3-8b-q8_0.asmbin. Se puede indicar otra ruta mediante QWEN3_8B_ASMBIN=/ruta/modelo.asmbin.

    curl -fsSLo /tmp/run_qwen3_8b_batched_prefill_ab.sh \
      https://raw.githubusercontent.com/robertosantosx2/LEONES/research/qwen3-8b-batched-prefill-20261202/research/experiments/qwen3-8b-batched-prefill-20261202/run_qwen3_8b_batched_prefill_ab.sh
    bash /tmp/run_qwen3_8b_batched_prefill_ab.sh

Dependencias: git, make, nasm, binutils, python3, coreutils, util-linux y /usr/bin/time. No requiere sudo ni CUDA.

El runner crea ~/.local/state/qwen3-8b-batched-prefill-10pairs-ctx2048-<timestamp>/ con run.log, run.state, run.pid, results.tsv, summary.txt, el código fuente fijado, el binario, logs individuales y SHA256SUMS.

**Tiempo estimado:** compilación 10–30 s; campaña aproximadamente 10–20 min, sujeto a carga, velocidad de prefill y paginación. Consultar el estado al cabo de 5 min; el runner es detached y de baja prioridad.

## 6. Criterio de interpretación

La métrica primaria es el throughput agregado de prefill: total de tokens de prompt dividido por el tiempo total de prefill.

La métrica emparejada compara el tiempo total de prefill de ambos prompts en cada pareja. Decode se limita a un token por turno y no se usa para proclamar mejoras de generación. La actividad de swap y los fallos de página se conservan como factores de confusión.

## 7. Alcance

Esta prueba valida específicamente Qwen3-8B Q8_0 en el MSI. No generaliza automáticamente a otros modelos, cuantizaciones, CPUs o contextos. La identidad del commit upstream y del modelo queda fijada para que los resultados sean reproducibles.

## 8. Incidencia de la primera ejecución (2026-12-02)

- La validación del modelo pasó: tamaño 8,713,535,680 bytes y SHA-256 esperado.
- El fetch del merge commit upstream #80 y la compilación `make inference FAST_Q8=1` terminaron correctamente.
- SHA-256 del primer binario compilado: `196b2940d7e5ba13248be36d34aadf4a3bcba926f40cb27dc464fbf7a97a0333`.
- La campaña abortó antes del primer warmup, sin ejecuciones de inferencia ni resultados A/B: `runner.sh: línea 97: round: variable sin asignar` (estado `FAIL`, exit code 1).
- Causa: en `run_one`, una única declaración `local` expandía `$round` y `$variant` para construir `dir` antes de que las variables locales estuvieran asignadas, incompatible con `set -u`.
- Corrección en el runner: declarar primero `round`, `variant`, `measured` y `dir`, asignar los tres argumentos y construir `dir` después.
- Commit de corrección: `a78acb577e65233cb612f0a39ab09445a451ee18`.
- La primera ejecución queda registrada como fallo de harness, no como fallo de upstream #80 ni como resultado de rendimiento. No se reutilizan sus datos para el análisis.
- Estado tras la corrección: campaña MSI completada con 10 parejas medidas y 2 warmups excluidos. Estado final: `PASS`, exit code 0; el estado inicial `RUNNING` se conserva en el archivo append-only y las últimas líneas registran el resultado final.
 
## 9. Resultados MSI (2026-12-02)
 
### Entorno y reproducibilidad
- Plataforma: MSI Thin 15 B12UC, Intel Core i7-12650H, 16 GB RAM.
- CPU-only; CUDA deshabilitada; 4 hilos fijados a CPUs 4–7; contexto 2048.
- Modelo Qwen3-8B Q8_0: 8,713,535,680 bytes; SHA-256 `7ec60f1784797259fad13e13339f342a9fb84881cc9dd6ac4513b7777d0a5c5f`.
- Código upstream: merge #80, commit `3acd9ddcb2a930165bd14ff3a8e678315a519977`.
- Binario compilado una vez con `FAST_Q8=1`; A/B cambia solo `--no-batch`.
- Campaña local: `~/.local/state/qwen3-8b-batched-prefill-10pairs-ctx2048-20261202-203650`.
- Inicio UTC: `2026-12-02T19:36:50Z`; fin UTC: `2026-12-02T21:49:00Z`.
 
### Resultados agregados
| Métrica | Batched32 | Token-wise |
|---|---:|---:|
| Throughput agregado prefill | **8.6960 tok/s** | 4.9674 tok/s |
| Mediana de prefill por ejecución | 24,625.610 ms | 41,806.370 ms |
| RSS máximo | 7,941,992 KiB | 7,936,076 KiB |
| Swap-in acumulado | 190,621 páginas | 408,325 páginas |
| Swap-out acumulado | 0 páginas | 44,416 páginas |
 
- Mejora descriptiva de throughput batched32 frente a token-wise: **aproximadamente +75.06 %** (la última cifra depende de la precisión usada al redondear throughput y milisegundos; véase la auditoría independiente).
- Diferencia emparejada definida como (tiempo token-wise − tiempo batched32): media **18,472.194 ms**; IC 95 % **[15,526.593, 21,417.795] ms**.
- Las **10 de 10 parejas** favorecen batched32; ninguna favorece token-wise.
- El intervalo no contiene cero. La conclusión del análisis emparejado es que batched32 reduce el tiempo de prefill en esta configuración. No se calculó p-value.
- RSS máximo prácticamente equivalente; la actividad de swap fue mayor en token-wise. El swap es un factor de contexto y no se debe atribuir causalidad sin otra campaña controlada.
 
### Anomalía de tiempo total: ROUND-09 token-wise
- `elapsed_s=7078.07` (aprox. 1 h 57 min 58 s) en `/usr/bin/time`.
- Las métricas internas de prefill de esa ejecución son 30,599.20 ms (4.25 tok/s) y 16,515.56 ms (5.09 tok/s), dentro del rango observado para token-wise.
- La anomalía afecta al tiempo total de pared, no a los dos tiempos de prefill que alimentan throughput agregado y diferencias emparejadas.
- Se conserva el registro original; no se elimina ni se winsoriza. La causa exacta no puede determinarse solo con `results.tsv`; posibles pausas/suspensión del proceso o del sistema requieren evidencia adicional del host. No utilizar `elapsed_s` como sustituto del tiempo de prefill.
 
### Corrección del generador de resumen
- El resumen original imprimió `INTERPRETATION=CI_INCLUDES_ZERO...` pese a un IC positivo `[15526.593, 21417.795]`; era un error lógico del texto fijo, no del cálculo de límites.
- Se corrigió el runner para decidir la interpretación a partir de los límites: `PAIRED_95CI_EXCLUDES_ZERO_BATCH32_FASTER` si el límite inferior es positivo; `...TOKENWISE_FASTER` si el superior es negativo; y `...NO_CONCLUSIVE_DIFFERENCE` si incluye cero.
- El runner actualizado también informa el máximo `elapsed_s` por variante para hacer visibles anomalías de duración total.
- Los datos originales de la campaña no se han modificado. La corrección del runner afecta a ejecuciones futuras; el resumen de esta campaña se ha recalculado independientemente a partir de `results.tsv`.
 
### Límites de la conclusión
- Resultado válido para esta combinación concreta: Qwen3-8B Q8_0, llm.asm merge #80, MSI i7-12650H, CPU-only, 4 hilos, afinidad 4–7 y contexto 2048.
- No demuestra la misma mejora para otros modelos, formatos, CPUs, números de hilos o contextos.
- No es una comparación de decode: generación limitada a un token por prompt y la métrica principal es exclusivamente prefill.
- Para reproducir exactamente las estadísticas, conservar `results.tsv`, `summary.txt`, `run.log`, `runner.sh`, `binary.sha256`, `chat.input.sha256` y `SHA256SUMS` del directorio de campaña.

 
### Evidencia archivada en LEONES
 
- [Resultados brutos de las 20 ejecuciones (`results.tsv`)](evidence/msi-20261202/results.tsv)
- [Resumen numérico corregido](evidence/msi-20261202/summary.txt)
- [Estado inicial y final del proceso](evidence/msi-20261202/run.state.txt)
- [Extracto del log visible en la sesión](evidence/msi-20261202/run-log-extract.txt)
- [Inventario y límites de archivado de artefactos](evidence/msi-20261202/ARTIFACT-INVENTORY.md)
 
El TSV, el resumen, el estado y el extracto son transcripciones de la salida compartida en la sesión. El inventario distingue expresamente estos ficheros de los logs completos, salidas individuales, ejecutable y manifiesto SHA-256 que siguen conservados en el directorio original del MSI y que aún no se han subido byte por byte.

### Auditoría independiente de resultados

- [Recalculo independiente de las 20 mediciones, IC emparejado, discrepancia del resumen original y anomalía ROUND-09](evidence/msi-20261202/INDEPENDENT-AUDIT-2026-12-02.md)

### Revisión upstream de PRs

- [Revisión de novedades de llm.asm y comentarios publicados en #80 / #95](UPSTREAM-PR-REVIEW-2026-12-02.md)
