# Inkling 2 Mini GSQ-RCO en Strata — expediente de desarrollo, CUDA SM86 y validación MSI

**Corte documental:** 2026-11-28 (Europe/Madrid).  
**Estado del experimento:** inferencia CUDA funcional y generación semántica confirmadas en el MSI; heurística automática CPU para arena pageable validada; PR de implementación #2 abierto y listo para revisión, sin fusionar.  
**Estado del archivo:** expediente de ingeniería y evidencia de terminal comunicada durante la sesión. Los logs brutos permanecen en el MSI salvo que se indique lo contrario; este documento no afirma que se hayan subido al repositorio.  
**Plataforma de referencia:** MSI Thin 15 B12UC · Intel Core i7-12650H · 14 GiB RAM · swap 32 GiB · NVIDIA RTX 3050 Laptop 4 GiB (GA107M, sm_86) · Ubuntu 26.04.1 LTS · driver 580.178.04 · CUDA Toolkit 13.4.92.

> **Identidad del artefacto:** el objetivo es el GGUF original **Inkling-2-Mini-GSQ-RCO-IQ2_S.gguf**. No debe confundirse con Inkling-2-Mini SQ-10 en formato `.strata`, ni con el checkpoint Hugging Face NVFP4/MXFP8. La cuantización, el fichero y su hash se mantienen como invariantes de este experimento.

## 1. Resumen ejecutivo

El objetivo era ejecutar el GGUF original GSQ-RCO de Inkling 2 Mini en Strata sobre la RTX 3050 Laptop de 4 GiB, preservando el fichero original y demostrando que la ruta CUDA no solo compila o carga, sino que genera texto semánticamente correcto.

El trabajo se dividió en dos líneas complementarias:

1. **Corrección de compatibilidad GGUF en CPU (PR #1):** los descriptores de cold-store no deben interpretar offsets GGUF/safetensors como offsets del formato nativo `.strata`. Se corrigió el fallback de lectura de expertos.
2. **Ruta CUDA híbrida y política de expertos fríos (PR #2):** se incorporó una opción opt-in de CUDA Unified Memory para el trunk y diagnósticos/selección de la ruta de expertos fríos. Las mediciones reales demostraron que, con un arena host de 11.86 GB no fijado (pageable), la copia GPU exacta con bounce buffer era más lenta que el cómputo CPU. Se añadió una heurística conservadora: arena pageable + selección automática => CPU; `STRATA_INK_EXACT=1` fuerza la ruta GPU exacta.

La validación más importante es una generación real de 26 tokens con un prompt conversacional de 38 tokens, salida correcta en español y todos los 200.058 logits del vocabulario finitos en cada paso diagnosticado. Exit code 0.

### Resultado principal medido

| Prueba (ctx=256, prompt=8, gen=8, workers=8, KV FP16) | Prefill | Decode agregado | Tiempo decode | Estado |
|---|---:|---:|---:|---|
| GPU exacta, arena pageable/bounce | 0.4 ppts | 0.3 tok/s | 29.24 s | Exit 0 |
| CPU cold, arena pageable/bounce | 0.8 ppts | 1.1 tok/s | 7.51 s | Exit 0 |
| Automática, arena pageable/bounce | 0.7 ppts | 0.9 tok/s | 9.31 s | Exit 0 |

En el A/B más reciente, CPU cold dio aproximadamente **2.3× el prefill** y **3.7× el decode** de la ruta GPU exacta. La prueba automática confirmó que la nueva heurística eligió CPU sin definir `STRATA_INK_EXACT`. Estas cifras son específicas de esta configuración y de un arena pageable; no prueban que CPU sea más rápido con arena pinned.

## 2. Identidad, integridad y metadatos del GGUF

### 2.1 Artefacto original

| Campo | Valor |
|---|---|
| Ruta en MSI | `$HOME/models/inkling-2-mini-gsq-rco/Inkling-2-Mini-GSQ-RCO-IQ2_S.gguf` |
| Nombre | `Inkling-2-Mini-GSQ-RCO-IQ2_S.gguf` |
| Tamaño exacto | `8,975,863,424` bytes |
| SHA-256 | `3a94bfe6e8f2741a438c0356fdc6a96ced55d453c3215e7b10a7bedcc470bd26` |
| Formato | GGUF v3 |
| Arquitectura | `inkling2_loop` |
| File type metadata | 28 |
| Contexto declarado | 1,048,576 |
| Capas | 24 bloques; 48 visitas |
| Hidden size | 2,304 |
| Vocabulario | 200,058 tokens |
| Expertos | 128; top-8 usados |
| Expert FFN | 1,152 |
| Expert weights scale | 8.0 |
| Drafter | ninguno |

El hash anterior se comprobó durante las validaciones del MSI y se volvió a registrar en las pruebas del PR #2. Cualquier repetición debe volver a calcularlo antes de ejecutar; el GGUF debe tratarse como solo lectura.

### 2.2 Inventario de tensores

El GGUF contiene 704 tensores. Distribución observada:

| Tipo | Tensores |
|---|---:|
| F32 | 478 |
| IQ4_XS | 59 |
| BF16 | 57 |
| Q4_K | 27 |
| Q5_K | 21 |
| Q2_0 | 15 |
| Q6_K | 11 |
| IQ4_NL | 9 |
| IQ1_S | 7 |
| IQ2_XS | 6 |
| IQ2_XXS | 5 |
| Q8_0 | 3 |
| IQ2_S | 3 |
| IQ1_M | 3 |
| **Total** | **704** |

El comando `--info` informa `build=GGUF-IQ1_S`. Esa cadena corresponde al tipo del primer tensor experto concatenado que expone el loader; **no significa que el modelo entero sea IQ1_S** y no contradice por sí sola el nombre IQ2_S del artefacto. El inventario de tensores confirma una mezcla de tipos.

No aparece un tensor `per_layer_token_embd.weight` (PLE). Esto queda registrado como observación estructural, no como causa demostrada de ningún fallo: no se ha establecido que su ausencia impida cargar o ejecutar este GGUF.

### 2.3 Separación estricta de artefactos

No mezclar este expediente con:

- `$HOME/Strata-data/models/inkling-2-mini/Inkling-2-Mini-SQ-10.strata`: checkpoint SQ-10 distinto, formato nativo `.strata`, validado en una campaña previa.
- `mrfakename/Inkling-2-Mini-abliterated`: checkpoint HF con configuración `Inkling2LoopForConditionalGeneration`, `model_type=inkling2_loop`, cuantización ModelOpt/NVFP4; no es el GGUF GSQ-RCO.
- Otros modelos Inkling, checkpoints abliterated o cuantizaciones IQ2 diferentes.

La campaña SQ-10 previa está documentada en [Strata + Inkling-2-Mini SQ-10 — validación local en MSI (2026-11-23)](../../benchmarks/strata-inkling-sq10-2026-11-23.md). Ese informe no constituye evidencia de ejecución del GGUF GSQ-RCO.

## 3. Plataforma y presupuesto de memoria

| Recurso | Configuración |
|---|---|
| Equipo | MSI Thin 15 B12UC |
| CPU | Intel Core i7-12650H, 16 hilos lógicos |
| RAM | 14 GiB físicos aprox. |
| Swap | 32 GiB, `/swap32.img`, swappiness 20 |
| GPU | NVIDIA RTX 3050 Laptop, 4 GiB, GA107M |
| Compute capability | sm_86 |
| Driver | 580.178.04 |
| CUDA Toolkit | 13.4.92 |
| CUDA runtime reportado por nvidia-smi | 13.0 |
| NVCC | 13.4.92 |
| Toolchain | `/usr/local/cuda-13.4` |
| cuBLAS/cuBLASLt | presentes |

El modelo completo excede ampliamente la VRAM. La estrategia de ejecución validada no intenta colocar todos los expertos en GPU: usa un trunk CUDA Unified Memory y mantiene expertos fríos en host, seleccionando la ruta de cálculo según la naturaleza del arena host.

## 4. Cronología técnica y decisiones

### 4.1 Diagnóstico inicial: loader y GGUF

Se inspeccionó la ruta de carga nativa y la lectura de expertos. El problema central del primer cambio no era una cuantización incorrecta: el cold-store reutilizaba descriptores/offsets nativos `.strata` al tratar modelos GGUF y safetensors. Los offsets de un contenedor no pueden interpretarse como offsets del otro.

Decisión: conservar la ruta optimizada de offsets para `.strata` nativo, pero usar `model_->read_expert_body()` como fallback para GGUF/safetensors. El GGUF original permanece intacto.

### 4.2 PR #1 — corrección CPU GGUF ColdStore

- Repositorio de implementación: [robertosantosx2/Strata](https://github.com/robertosantosx2/Strata).
- PR: [#1 — CPU GGUF ColdStore source-aware](https://github.com/robertosantosx2/Strata/pull/1).
- Rama: `fix/inkling2-cpu-gguf-coldstore-source-aware`.
- HEAD registrado: `5dde3a62a6a9a3b37b43f8383e95196e4b4867bb`.
- Estado registrado: abierto y mergeable; no consta fusionado en este expediente.

Cambio funcional:
- Descriptores/offsets de cold-store nativo solo se usan para `.strata`.
- Para GGUF/safetensors, el cuerpo del experto se obtiene mediante `model_->read_expert_body()`.
- Se añadió `INK_LOGITS_DIAG=1` para diagnosticar logits finitos.
- Se incorporaron tests del parser y fixtures sintéticos para header, zstd y sección 4/cold-store.

Validación documentada:
- Auditoría del staging: 29 entradas; no se detectaron rutas inseguras; `SHA256SUMS` correcto.
- CPU selfcheck correcto.
- Generación de 64 tokens en CPU con logits finitos.
- Fixture sintético valida parser/header/zstd/section4/cold-store, pero no equivale a validar integridad hash del artefacto de producción ni a una inferencia CUDA.

### 4.3 PR #2 — CUDA Managed Trunk y política de cold experts

- PR: [#2 — CUDA managed trunk / MSI RTX 3050](https://github.com/robertosantosx2/Strata/pull/2).
- Rama: `feat/inkling2-cuda-managed-trunk-3050`.
- Base: rama del PR #1, `fix/inkling2-cpu-gguf-coldstore-source-aware`.
- HEAD final registrado: `a660bb426e9566871289b49b93aefab81230cb56`.
- Estado final observado: `open`, `draft=false`, `merged=false`, `mergeable=true`.
- Se marcó Ready for review el 2026-11-28.
- **No fusionar sin autorización humana explícita.**

Cambios principales:
1. Opción opt-in `STRATA_INK_MANAGED_TRUNK=1`.
2. Reserva del trunk mediante `cudaMallocManaged`.
3. Preferencia inicial de ubicación CPU para Unified Memory y acceso concurrente GPU mediante CUDA 13 `cudaMemLocation`.
4. Comportamiento por defecto preservado si la opción opt-in no está activada.
5. Diagnósticos de cold lane: lane GPU exacta o CPU, arena host pinned-direct o pageable-bounce, graph/eager y workers.
6. Heurística conservadora: si el arena host no está pinned (`!h.sec4_is_pinned`) y no se ha forzado el modo exacto, seleccionar cálculo CPU para expertos fríos.
7. `STRATA_INK_EXACT=1` fuerza explícitamente la copia GPU exacta y permite comparaciones A/B.

Ficheros de PR #2 (cuatro en total):
- `terminal/tools/inkling_cuda_msi_sweep.sh`
- `docs/inkling2-msi-gsq-rco-cuda-tuning.md`
- `engine/src/inkling2/cuda/ink_runner.cuh`
- `engine/src/inkling2/ink_main.cpp` (ayuda CLI)

El cambio heurístico se basa en A/B real del MSI, no en una suposición general sobre el rendimiento relativo de CPU y GPU.

## 5. Build y validaciones de software

El worktree de validación MSI usado en la última campaña fue:

```bash
WT="$HOME/strata-pr1-cuda-msi-20261128"
BIN="$WT/engine/build/cuda-compile/src/inkling2/strata-inkling"
MODEL="$HOME/models/inkling-2-mini-gsq-rco/Inkling-2-Mini-GSQ-RCO-IQ2_S.gguf"
```

La build CUDA del HEAD de PR #2 terminó correctamente. Se observaron warnings en `ink_hybrid.cuh:92` por ignorar el valor de retorno de `fscanf` (`-Wunused-result`, warning #1650-D); no impidieron la compilación. Debe mantenerse como warning pendiente, no como error de build.

Validaciones disponibles:
- compilación CUDA sm_86: PASS.
- CUDA managed-memory allocation y concurrent access en la RTX 3050: confirmados.
- selfcheck CUDA: PASS.
- SHA-256 del GGUF antes de las pruebas: coincide con el valor fijado en §2.
- pruebas de benchmark exact GPU y CPU: exit 0.
- prueba de selección automática: exit 0.
- generación semántica: exit 0 y salida correcta.
- diagnóstico de logits: todos los logits informados finitos.

No se declara CI de GitHub como ejecutada para el HEAD final: la consulta de workflows para `a660bb426e9566871289b49b93aefab81230cb56` no devolvió runs asociados. La build local CUDA del MSI sí está documentada por la salida comunicada.

## 6. Diseño de memoria y rutas de ejecución

### 6.1 Unified Memory del trunk

Con `STRATA_INK_MANAGED_TRUNK=1`, el trunk se reserva como Unified Memory. El log de la prueba informa 3,133 MiB (3.29 GB decimales en el resumen de carga), con preferencia CPU y acceso concurrente desde GPU 0.

La asignación no significa que todo el modelo resida permanentemente en VRAM. La mayoría de expertos permanecen en host por las restricciones de memoria del MSI.

### 6.2 Arena host y expertos fríos

El loader informa:
- 424 expertos asignados a GPU 0.
- 2,648 expertos en host.
- arena host de expertos de 11.86 GB.
- arena no pinned: supera el umbral del 45 % de RAM disponible.
- transferencia pageable con pinned bounce ring.
- ruta de grafo eager en las pruebas medidas.

La ruta GPU exacta copia los expertos fríos al dispositivo para computarlos con kernels GPU. La ruta CPU calcula los expertos fríos desde la memoria host. En el MSI medido, el patrón pageable-bounce penalizó claramente la ruta GPU exacta.

### 6.3 Política automática incorporada

| Condición | Ruta |
|---|---|
| Arena pageable, lane automática | CPU cold |
| Arena pageable, `STRATA_INK_EXACT=1` | GPU exacta / copy-in |
| Arena pinned | se conserva la ruta de selección/probe existente; requiere validación específica |

La heurística no afirma que el CPU sea universalmente superior. Evita que el probe de lanzamiento seleccione GPU cuando la copia completa desde arena pageable domina el coste de ejecución.

## 7. Campaña A/B en MSI — primera medición

**Fecha:** 2026-11-28.  
**Worktree:** `$HOME/strata-pr1-cuda-msi-20261128`.  
**Artefacto:** GGUF original, hash fijado en §2.  
**Parámetros:** contexto 256, prompt 8 tokens, generación 8 tokens, workers 8, KV FP16.

Directorio de salida:
`/home/ssantos/inkling-gsq-rco-cuda-sweep-20261128T195228Z`.

El barrido inicial, sobre el commit `83fc9f9c991dcef7970f49837da830ddea4ab1c3`, produjo:

| Modo | Prefill | Decode | Resultado |
|---|---:|---:|---|
| GPU exacta | 0.4 ppts (21.91 s) | 0.4 tok/s (21.24 s) | Exit 0 |
| CPU cold | 0.8 ppts (10.16 s) | 1.0 tok/s (8.18 s) | Exit 0 |

Cálculo comparativo aproximado: CPU cold ~2.0× más rápido en prefill y ~2.5× en decode para esa ejecución.

La primera prueba de lanzamiento/probe había estimado CPU ~1021.7 ms/token y GPU exacta ~839.7 ms/token, y había seleccionado GPU. El benchmark controlado posterior mostró que ese probe de lanzamiento no predecía el rendimiento total de la carga. Esta discrepancia motivó la heurística basada en arena pageable.

## 8. Campaña A/B en MSI — HEAD a660bb4

**HEAD:** `a660bb426e9566871289b49b93aefab81230cb56`.  
**Directorio de logs:** `/home/ssantos/inkling-gsq-rco-cuda-sweep-20261128T203503Z`.  
**Configuración:** contexto 256, prompt 8, generación 8, workers 8, KV FP16.

### 8.1 GPU exacta

Log relevante:

```text
[InkCUDA] trunk: Unified Memory, CPU-preferred (3133 MiB), GPU 0 concurrent access
[InkTier] off ... does not fit available RAM (5.30 GiB, 11.05 GiB already planned)
[InkHybrid] cold experts: copied into the card and computed by its kernels (STRATA_INK_EXACT=1...)
[InkCUDA] ... host spill 11.05 GiB ... pageable host arena
[InkHybrid] host expert arena 11.86 GB not pinned ... available RAM 5.7 GB
[InkCUDA] Loaded ... trunk=3.29 GB, experts=424 GPU0 + 0 GPU-1 / 2648 host
[InkHybrid] cold lane config: lane=exact-gpu host=pageable-bounce graph=eager workers=8
[bench] ... prefill=0.4 ppts (22.04s) | decode=0.3 tps agg (0.3 tps/slot, 29.24s)
EXIT=0
```

### 8.2 CPU cold

```text
[InkCUDA] trunk: Unified Memory, CPU-preferred (3133 MiB), GPU 0 concurrent access
[InkTier] off ... (7.06 GiB, 11.05 GiB already planned)
[InkHybrid] host spill ... pageable host arena
[InkHybrid] host expert arena 11.86 GB not pinned ... available RAM 7.6 GB
[InkCUDA] Loaded ... experts=424 GPU0 + 0 GPU-1 / 2648 host
[InkHybrid] cold lane config: lane=cpu host=pageable-bounce graph=eager workers=8
[bench] ... prefill=0.8 ppts (9.55s) | decode=1.1 tps agg (1.1 tps/slot, 7.51s)
EXIT=0
```

### 8.3 Comparación

| Métrica | GPU exacta | CPU cold | Relación CPU/GPU |
|---|---:|---:|---:|
| Prefill | 0.4 ppts | 0.8 ppts | ~2.0× por valores redondeados; ~2.3× por tiempos (22.04/9.55) |
| Decode | 0.3 tok/s | 1.1 tok/s | ~3.7× por valores redondeados |
| Tiempo decode | 29.24 s | 7.51 s | ~3.9× menos tiempo |
| Arena | pageable-bounce | pageable-bounce | equivalente |
| Workers | 8 | 8 | equivalente |
| Exit | 0 | 0 | ambos correctos |

Los tiempos son la comparación más útil para este microbenchmark. Los tok/s se muestran redondeados a una decimal y pueden exagerar la relación si se dividen directamente.

## 9. Validación de la heurística automática

Después de introducir la heurística, se repitió el benchmark sin definir `STRATA_INK_EXACT`:

```bash
env -u STRATA_INK_EXACT \
  STRATA_INK_MANAGED_TRUNK=1 \
  STRATA_INK_THREADS=8 \
  "$BIN" --bench --native "$MODEL" --gpu 0 --kv fp16 \
  --ctx 256 --prompt-len 8 --gen 8
```

Salida relevante:

```text
[InkCUDA] trunk: Unified Memory, CPU-preferred (3133 MiB), GPU 0 concurrent access
[InkTier] off: the host copy of the card's experts (1.77 GiB more) does not fit the available RAM (6.32 GiB, 11.05 GiB already planned)
[InkCUDA] Note: GGUF/HF host spill 11.05 GiB exceeds soft RAM cap 4.32 GiB (allocating pageable host arena)
[InkHybrid] host expert arena 11.86 GB not pinned (larger than 45% of the available RAM; available RAM 6.8 GB): pageable memory with a pinned bounce ring
[InkHybrid] host expert arena 11.86 GB allocated as pageable RAM + pinned bounce ring (avail=6.8 GB)
[InkCUDA] Loaded ... trunk=3.29 GB (4.90s), experts=424 GPU0 + 0 GPU-1 / 2648 host (75.17s, ep2=0, p2p=0, hyb=1)
[InkHybrid] cold experts: auto selects CPU for pageable host arena (STRATA_INK_EXACT=1 forces GPU copy-in)
[InkHybrid] cold lane config: lane=cpu host=pageable-bounce graph=eager workers=8
[bench] ... prefill=0.7 ppts (10.77s) | decode=0.9 tps agg (0.9 tps/slot, 9.31s)
EXIT=0
```

Conclusión: la condición de selección automática funciona para el caso medido. La prueba confirma:
- variable `STRATA_INK_EXACT` ausente.
- arena pageable de 11.86 GB.
- heurística activa.
- lane seleccionada `cpu`.
- generación/benchmark finaliza con exit 0.

No valida la rama pinned ni todos los tamaños de contexto, concurrencias o GPUs.

## 10. Generación semántica real y diagnóstico de logits

### 10.1 Preparación de tokenizer y prompt

El tokenizer se exportó desde el GGUF original al directorio:

`$HOME/inkling-gsq-rco-tokenizer-test/tokenizer.hf.json`

Entorno de herramientas:
`$HOME/inkling-gsq-rco-tokenizer-test/venv`, paquete `tokenizers 0.23.3`.

IDs de tokens especiales confirmados:

| Token | ID |
|---|---:|
| `<|message_system|>` | 200002 |
| `<|content_text|>` | 200004 |
| `<|end_message|>` | 200010 |
| `<|message_user|>` | 200000 |
| `<|message_model|>` | 200001 |
| `<|content_model_end_sampling|>` | 200006 |

Se usó el tokenizer exportado con `encode(add_special_tokens=False)`. El prompt de 38 tokens respetó la plantilla de conversación:
- mensaje system: `Thinking effort level: 0`.
- mensaje user: `Responde en español. ¿Cuánto es 17 multiplicado por 23? Explica brevemente el cálculo.`
- prefijo de respuesta: `<|message_model|><|content_text|>`.

No se usó el prompt fallback por defecto del CLI.

### 10.2 Ejecución

La ejecución usó:
- `STRATA_INK_MANAGED_TRUNK=1`.
- `STRATA_INK_THREADS=8`.
- `STRATA_INK_EXACT` sin definir.
- `INK_LOGITS_DIAG=1`.
- GPU 0, KV FP16, contexto 256.
- prompt IDs reales exportados, `--gen 48`, temperatura 0.

Resultado de carga:
- trunk managed: 3.29 GB.
- expertos: 424 GPU + 2,648 host.
- cold lane: CPU / pageable-bounce / eager / 8 workers.
- carga correcta, generación exit 0.

### 10.3 Respuesta producida

Tokens generados (26 incluyendo los dos tokens de terminación):

```text
68107,150766,220,68169,196977,220,68107,150766,196976,68020,196986,220,18,8,196977,220,79281,196986,220,69387,196977,220,89431,13,200010,200006
```

Decodificación del tokenizer:

```text
17 × 23 = 17 × (20 + 3) = 340 + 51 = 391.<|end_message|><|content_model_end_sampling|>
```

La respuesta es semánticamente correcta: 17 × 23 = 391, con explicación breve y en español. La inferencia se detuvo por los tokens de finalización antes de agotar el máximo de 48.

### 10.4 Diagnóstico numérico

En los pasos reportados desde -1 hasta 24:
- vocabulario: 200,058 logits.
- finitos: 200,058.
- NaN: 0.
- Inf: 0.
- primer índice inválido: -1.

No se detectó ningún logit no finito en los pasos diagnosticados. Esta evidencia, junto con la respuesta decodificada y exit 0, confirma una ruta funcional de inferencia del GGUF GSQ-RCO en el MSI.

## 11. Scripts, comandos y reproducción

### 11.1 Paths locales del MSI

| Elemento | Ruta |
|---|---|
| Worktree | `$HOME/strata-pr1-cuda-msi-20261128` |
| Binario CUDA | `$HOME/strata-pr1-cuda-msi-20261128/engine/build/cuda-compile/src/inkling2/strata-inkling` |
| Script sweep | `$HOME/strata-pr1-cuda-msi-20261128/terminal/tools/inkling_cuda_msi_sweep.sh` |
| GGUF | `$HOME/models/inkling-2-mini-gsq-rco/Inkling-2-Mini-GSQ-RCO-IQ2_S.gguf` |
| Sweep inicial | `/home/ssantos/inkling-gsq-rco-cuda-sweep-20261128T195228Z` |
| Sweep HEAD final | `/home/ssantos/inkling-gsq-rco-cuda-sweep-20261128T203503Z` |
| Log automático | `$HOME/inkling-gsq-rco-auto-20261128.log` |
| Tokenizer de prueba | `$HOME/inkling-gsq-rco-tokenizer-test/tokenizer.hf.json` |
| Venv tokenizer | `$HOME/inkling-gsq-rco-tokenizer-test/venv` |

### 11.2 Preflight de integridad

```bash
MODEL="$HOME/models/inkling-2-mini-gsq-rco/Inkling-2-Mini-GSQ-RCO-IQ2_S.gguf"
sha256sum "$MODEL"
stat -c '%s %n' "$MODEL"
```

El hash debe coincidir exactamente con §2 antes de cualquier prueba.

### 11.3 Benchmark automático reproducible

```bash
WT="$HOME/strata-pr1-cuda-msi-20261128"
BIN="$WT/engine/build/cuda-compile/src/inkling2/strata-inkling"
MODEL="$HOME/models/inkling-2-mini-gsq-rco/Inkling-2-Mini-GSQ-RCO-IQ2_S.gguf"
LOG="$HOME/inkling-gsq-rco-auto-20261128.log"

set -o pipefail
env -u STRATA_INK_EXACT \
  STRATA_INK_MANAGED_TRUNK=1 \
  STRATA_INK_THREADS=8 \
  "$BIN" --bench --native "$MODEL" --gpu 0 --kv fp16 \
  --ctx 256 --prompt-len 8 --gen 8 \
  2>&1 | tee "$LOG"

echo "EXIT=${PIPESTATUS[0]}"
grep -E 'cold lane config|host expert arena|prefill=|Loaded ' "$LOG"
```

### 11.4 Reproducción del A/B

Para la comparación:
- GPU exacta: establecer `STRATA_INK_EXACT=1`.
- CPU cold: establecer la selección CPU explícita según el script del sweep.
- mantener constantes GGUF, contexto, prompt, generación, workers y KV.
- guardar salida completa y exit code por cada ejecución.
- registrar RAM disponible y VRAM antes/después.

El script versionado `terminal/tools/inkling_cuda_msi_sweep.sh` es la referencia para repetir la matriz completa; no sustituirlo por una prueba de parámetros distintos y llamarla A/B equivalente.

### 11.5 Reproducción semántica

La generación semántica requiere volver a exportar el tokenizer desde el mismo GGUF si no se conserva el JSON, construir el prompt con tokens especiales reales y suministrar los IDs al CLI mediante `--prompt-ids`. La interfaz admite `--export-tokenizer`, `--prompt-ids` (lista o `@file`), `--ctx`, `--gen`, `--selfcheck`, `--bench` y `--serve`. El CLI directo imprime IDs, no texto decodificado; la decodificación se realiza con el tokenizer exportado.

No utilizar el prompt fallback para una prueba semántica. Conservar prompt exacto, IDs, salida decodificada, flags, log de logits y código de salida.

## 12. Comentarios y trazabilidad en PR #2

Los siguientes comentarios fueron publicados en la conversación de PR #2:

- [Comentario de validación automática pageable](https://github.com/robertosantosx2/Strata/pull/2#issuecomment-7245551030) — ID `7245551030`; documenta el caso automático con `STRATA_INK_EXACT` ausente, arena pageable, lane CPU, métricas y exit 0.
- [Comentario de generación semántica y logits](https://github.com/robertosantosx2/Strata/pull/2#issuecomment-7245785207) — ID `7245785207`; documenta el prompt de 38 tokens, respuesta correcta, logits finitos y exit 0.
- [Agradecimiento a Niko](https://github.com/robertosantosx2/Strata/pull/2#issuecomment-7245844261) — ID `7245844261`; reconocimiento del trabajo de Niko y de la ingeniería del runtime.

El cuerpo del PR #2 también se actualizó para reflejar las pruebas de CUDA, A/B, heurística y generación semántica. El PR se marcó Ready for review el 2026-11-28.

## 13. Límites, riesgos y lo que no se ha demostrado

1. **Arena pinned:** no se ha validado una ejecución equivalente con arena host pinned-direct. La heurística se ha probado para arena pageable-bounce.
2. **Generalización:** no se ha demostrado que CPU sea más rápido para otras GPUs, tamaños de RAM, contextos, batch, concurrencia o modelos.
3. **Rendimiento:** los benchmarks usan ctx256, prompt8 y gen8; son microbenchmarks cortos, no mediciones de throughput sostenido ni latencia de servicio.
4. **Calidad lingüística:** se validó una tarea aritmética sencilla. No equivale a una evaluación amplia de calidad, razonamiento, coding o robustez.
5. **PLE:** la ausencia de `per_layer_token_embd.weight` se observó, pero no se ha demostrado que sea una limitación.
6. **Build warning:** queda el warning de retorno de `fscanf` en `ink_hybrid.cuh:92`.
7. **CI:** no se encontró un workflow run asociado al HEAD final durante la consulta; la evidencia de build es local al MSI.
8. **Artefactos brutos:** los directorios de logs indicados existen en el registro local comunicado, pero no se han adjuntado a este commit de LEONES. Este expediente conserva las salidas y métricas esenciales compartidas en la conversación.
9. **PRs:** PR #1 y PR #2 no deben describirse como fusionados. PR #2 está abierto y listo para revisión.
10. **Integridad:** cada repetición debe volver a verificar SHA-256. No modificar, reescribir ni convertir el GGUF original.

## 14. Estado de los hitos

| Hito | Estado | Evidencia |
|---|---|---|
| Identificación del GGUF GSQ-RCO original | **CERRADO** | Ruta, tamaño, SHA-256 y metadatos |
| Corrección CPU GGUF cold-store | **IMPLEMENTADA / PR #1** | Rama y HEAD registrados; pruebas CPU |
| CUDA Managed Trunk opt-in | **IMPLEMENTADO / VALIDADO EN MSI** | CUDA sm_86, managed allocation, concurrent access |
| A/B GPU exacta vs CPU pageable | **MEDIDO** | Dos campañas, exit 0 |
| Heurística automática pageable => CPU | **VALIDADA EN MSI** | Variable exact ausente, lane CPU, exit 0 |
| Generación semántica GSQ-RCO | **VALIDADA EN MSI** | Respuesta correcta 391, exit 0 |
| Logits finitos | **VALIDADO EN PASOS REPORTADOS** | 200,058/200,058 finitos; NaN/Inf 0 |
| Arena pinned-direct | **PENDIENTE** | No ejecutado |
| Benchmark largo / servicio concurrente | **PENDIENTE** | No ejecutado |
| CI para HEAD final | **NO CONSTA** | No se encontró run asociado |
| PR #2 revisión/fusión upstream | **ABIERTO / READY FOR REVIEW** | No fusionado |

## 15. Próximas acciones recomendadas

Ordenadas por valor y riesgo:

1. **Preservar el estado actual:** mantener hash del GGUF, HEAD de PR #2 y logs originales. No rebase/force-push sin comprobar el estado remoto.
2. **Revisión de PR #2:** responder a observaciones y mantener la distinción entre arena pageable y pinned. No fusionar hasta autorización explícita y revisión satisfactoria.
3. **Validación pinned-direct:** si el MSI y la política de memoria permiten crear un arena pinned de tamaño viable sin presión peligrosa, ejecutar un A/B idéntico. No forzar una asignación de 11.86 GB pinned si no cabe con seguridad.
4. **Ampliar matriz:** contextos y tamaños de prompt/generación mayores, manteniendo logs y mediciones de RAM/VRAM.
5. **Corregir o justificar warning:** revisar el retorno de `fscanf` en `ink_hybrid.cuh:92`.
6. **Adjuntar artefactos brutos:** transferir de forma selectiva logs del sweep y generación, junto con manifiesto SHA-256, al área de evidencias LEONES cuando se disponga de los ficheros locales.
7. **Actualizar inventario maestro:** incorporar el estado del GGUF GSQ-RCO como motor/modelo ejecutado, separado de SQ-10 y NVFP4/MXFP8.

## 16. Fuentes primarias y enlaces

- [Strata — PR #1 CPU GGUF ColdStore](https://github.com/robertosantosx2/Strata/pull/1)
- [Strata — PR #2 CUDA Managed Trunk / MSI RTX 3050](https://github.com/robertosantosx2/Strata/pull/2)
- [Rama de desarrollo PR #2](https://github.com/robertosantosx2/Strata/tree/feat/inkling2-cuda-managed-trunk-3050)
- [Script de sweep y tuning en el PR](https://github.com/robertosantosx2/Strata/blob/feat/inkling2-cuda-managed-trunk-3050/terminal/tools/inkling_cuda_msi_sweep.sh)
- [Documento de tuning del PR](https://github.com/robertosantosx2/Strata/blob/feat/inkling2-cuda-managed-trunk-3050/docs/inkling2-msi-gsq-rco-cuda-tuning.md)
- [Campaña previa Inkling-2-Mini SQ-10 en LEONES](../../benchmarks/strata-inkling-sq10-2026-11-23.md)

---

**Criterio final:** el GGUF original Inkling 2 Mini GSQ-RCO IQ2_S ya ha demostrado carga CUDA e inferencia semántica correcta en el MSI RTX 3050 mediante Strata. El resultado técnico más importante no es una promesa de rendimiento universal: es la evidencia reproducible de que, con el arena host pageable observado, la selección automática CPU para expertos fríos evita la ruta GPU copy-in más lenta. La implementación está propuesta en PR #2 y permanece pendiente de revisión/fusión.
