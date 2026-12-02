# Qwen3-8B — runbook MSI CPU-only (2026-11-30)

## Objetivo y límites

Este runbook separa tres operaciones: regresión tied con checkpoints reales anteriores, descarga/exportación untied de Qwen3-8B y, después, smoke de inferencia real. Todo se ejecuta en CPU x86-64/Linux. No usar GPU, CUDA ni VRAM.

**No se ha descargado ningún peso de Qwen3-8B.** La revisión oficial está fijada en `e8bbd8252970581ea5b08b6a5b3e668adaf3161a`; el payload BF16 suma 16,381,470,720 bytes. El artefacto ASMBIN estimado es de aproximadamente 8.1 GiB, todavía no medido.

El contrato `off_lm_head` en byte 112 sigue siendo provisional y no está confirmado por el mantenedor upstream. El script de descarga está bloqueado por defecto y exige `ALLOW_PROVISIONAL_LM_HEAD_CONTRACT=1` para reconocer explícitamente ese riesgo. No se recomienda franquearlo antes de recibir respuesta del mantenedor.

## 1. Regresión tied con modelos anteriores

Runner: [`run_qwen3_tied_regression_msi.sh`](../tools/run_qwen3_tied_regression_msi.sh).

- No descarga modelos ni reemplaza los artefactos históricos.
- Verifica hashes y tamaños de los tres shards Qwen3-4B ya presentes en `$HOME/models/qwen3-4b-bf16`.
- Reexporta Qwen3-4B con el writer de esta rama a un artefacto separado y exige paridad SHA-256 exacta con el ASMBIN histórico:
  - 4,284,422,336 bytes.
  - SHA-256 `8d93d50192f834d592b3ac97ad333472d054b38aee9d609356eb57dd050bf7bc`.
  - `off_lm_head=0` y bytes 112–127 a cero.
- Compila el runtime Linux CPU aplicando ambos patches y realiza inferencia tied Qwen3-4B de contexto 128 y dos tokens. Si la fuente o el ASMBIN Qwen3-0.6B pinned está presente, también ejecuta una inferencia tied de contexto 128 y dos tokens con el mismo runtime.
- Busca primero el checkpoint Qwen3-0.6B en `$HOME/llm-asm-pr54-bench-20261130/models/qwen3-0.6b-bf16` y en las rutas históricas conocidas. Si lo encuentra, exige la revisión `c1899de289a04d12100db370d81485cdf75e47ca` y verifica los SHA-256 de config, tokenizer y `model.safetensors` antes de reexportar; el ASMBIN debe ser 643,469,504 bytes y SHA-256 `14dc92c18dfd4182be6627558f716b9e7c5ebf9bc657b0ff700304e5a6502796`. Si solo está el ASMBIN histórico, comprueba su integridad, pero no cuenta como reexportación. Si no está ninguno, informa SKIP; no descarga Qwen3-0.6B.

Lanzamiento desde el MSI:

```bash
set -euo pipefail
BRANCH="research/llm-asm-qwen8b-2026-11-30"
SCRIPT="$HOME/run_qwen3_tied_regression_msi.sh"
gh api "repos/robertosantosx2/LEONES/contents/projects/llm.asm-qwen4B/tools/run_qwen3_tied_regression_msi.sh?ref=$BRANCH" --jq .content | base64 -d > "$SCRIPT"
chmod 700 "$SCRIPT"
"$SCRIPT"
```

El runner es detached, `nice` + `ionice` idle. Evidencia:
`$HOME/.local/state/qwen3-tied-regression-2026-11-30/`
- `run.state`
- `run.log`
- `summary.txt` / `summary.sha256`
- `artifacts/qwen3-4b-regression.asmbin` y manifiesto
- logs de reexportación e inferencia.

**Gate:** Qwen3-4B debe superar reexportación byte a byte y smoke tied. La regresión Qwen3-0.6B debe informarse separadamente; no declarar que pasó si no hay checkpoint local.

## 2. Descarga y exportación Qwen3-8B

Runner: [`run_qwen3_8b_download_export_msi.sh`](../tools/run_qwen3_8b_download_export_msi.sh).

La descarga es foreground con progreso de Hugging Face; la exportación se inicia detached en baja prioridad. Verifica:
- SHA-256 de config, índice y tokenizer.
- Tamaño y SHA-256 completos de los cinco shards, además de SHA-256 de cada cabecera Safetensors.
- 399 tensores BF16, shapes completos y `tie_word_embeddings=false`.
- Validador NASM nativo antes de publicar el resultado.
- Writer streaming Q8_0, chunk_rows=32, límite cooperativo de RSS de 4 GiB.
- Manifiesto, tamaño y SHA-256 del ASMBIN con LM-head independiente.

Preflight obligatorio:
- al menos 32 GiB libres tanto en el filesystem de pesos como en el de salida;
- al menos 4 GiB de `MemAvailable`;
- `hf`, NASM, GCC, Git y Python disponibles;
- salida no existente (no sobrescribe);
- aceptación explícita del contrato provisional.

Lanzamiento **solo después de revisar la regresión tied y decidir aceptar el contrato provisional**:

```bash
set -euo pipefail
BRANCH="research/llm-asm-qwen8b-2026-11-30"
SCRIPT="$HOME/run_qwen3_8b_download_export_msi.sh"
gh api "repos/robertosantosx2/LEONES/contents/projects/llm.asm-qwen4B/tools/run_qwen3_8b_download_export_msi.sh?ref=$BRANCH" --jq .content | base64 -d > "$SCRIPT"
chmod 700 "$SCRIPT"
ALLOW_PROVISIONAL_LM_HEAD_CONTRACT=1 "$SCRIPT"
```

Rutas por defecto:
- BF16: `$HOME/models/qwen3-8b-bf16`
- ASMBIN: `$HOME/models/qwen3-8b-q8_0.asmbin`
- Estado/logs: `$HOME/.local/state/qwen3-8b-download-export-2026-11-30/`

El script no ejecuta inferencia. Tras exportar, inspeccionar `run.state`, `export.log`, manifiesto y hashes antes de preparar el smoke CPU.

## 3. Primer smoke de inferencia CPU

Runner: [`run_qwen3_8b_cpu_smoke_msi.sh`](../tools/run_qwen3_8b_cpu_smoke_msi.sh).

Se ejecuta únicamente después de que la exportación haya terminado PASS y se haya revisado el manifiesto. Verifica el SHA del modelo y que `off_lm_head`/tamaño LM-head sean no nulos, aplica ambos patches al upstream fijado, compila `FAST_Q8=0` y ejecuta contexto 128, dos tokens, cuatro hilos, CPU-only. Antes de lanzarlo exige al menos 5 GiB MemAvailable y 8 GiB de swap libre; timeout 900 s. Registra RSS, major faults, duración, tokens y exit code. También exige la variable de aceptación explícita del contrato provisional.

Lanzamiento después de exportación PASS:

```bash
set -euo pipefail
BRANCH="research/llm-asm-qwen8b-2026-11-30"
SCRIPT="$HOME/run_qwen3_8b_cpu_smoke_msi.sh"
gh api "repos/robertosantosx2/LEONES/contents/projects/llm.asm-qwen4B/tools/run_qwen3_8b_cpu_smoke_msi.sh?ref=$BRANCH" --jq .content | base64 -d > "$SCRIPT"
chmod 700 "$SCRIPT"
ALLOW_PROVISIONAL_LM_HEAD_CONTRACT=1 "$SCRIPT"
```

Estado y logs bajo `$HOME/.local/state/qwen3-8b-cpu-smoke-2026-11-30-<hora>/`. El runner no mide rendimiento comparativo; es solo un primer smoke de corrección.

## 4. Evidencia y límites de la fase

- La validación MSI metadata-only anterior pasó con 0 bytes de payload.
- CI nativa untied: [run 46426857579](https://github.com/robertosantosx2/LEONES/actions/runs/46426857579).
- La regresión real tied todavía no está ejecutada en MSI.
- La exportación Qwen3-8B y la inferencia real no están demostradas.
- El smoke posterior deberá ser contexto 128, generación mínima, CPU-only, con memoria disponible y swap revisados antes de lanzarlo.
- No medir rendimiento hasta demostrar carga, validación estructural y logits/generación coherentes.

