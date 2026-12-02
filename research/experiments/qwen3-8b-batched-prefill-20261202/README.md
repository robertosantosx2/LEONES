# Qwen3-8B Q8_0 — validación MSI del prefill batched de upstream #80

**Estado:** preparado en GitHub; pendiente de ejecución en el MSI.  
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
- No se calcula p-value. Se informa diferencia emparejada de tiempo de prefill e IC del 95%; no se declarará ganador si el intervalo incluye cero.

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
- Estado tras la corrección: pendiente de una nueva ejecución MSI con el runner actualizado.
