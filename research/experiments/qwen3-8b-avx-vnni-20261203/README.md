# Qwen3-8B Q8_0 — kernel AVX-VNNI 256-bit y validación diferencial

**Fecha:** 2026-12-03  
**Estado:** implementación validada en MSI; CI completo PASS; PR upstream abierto y Ready for review (no fusionado).  
**Tipo:** investigación de kernel SIMD, dispatch runtime, equivalencia numérica y A/B end-to-end.  
**Repositorio de implementación:** [alesha-pro/llm.asm](https://github.com/alesha-pro/llm.asm)  
**PR:** [#99 — Add runtime-dispatched 256-bit AVX-VNNI Q8 kernel](https://github.com/alesha-pro/llm.asm/pull/99)  
**Rama upstream:** `feature/avx-vnni-q8-qwen3-8b-2026-12-03`  
**Head validado:** `84518d9d677d013f4d551ad5aa9d21859202d0c7`

> Este expediente documenta exclusivamente la iteración 2026-12-03. No combina sus resultados con la campaña previa del 2026-12-02 (10 pares, contexto 2048), que permanece archivada en [su expediente independiente](https://github.com/robertosantosx2/LEONES/tree/research/qwen3-8b-avx2-vnni-ab-2026-12-02/research/experiments/qwen3-8b-avx2-vnni-20261202).

## 1. Objetivo y alcance

Portar un kernel Q8_0 de producto punto AVX-VNNI de 256 bits al árbol actual de `llm.asm`, con detección de capacidades en tiempo de ejecución y fallback AVX2. Validar:
- dispatch real a AVX-VNNI en el MSI;
- equivalencia numérica AVX2/VNNI para Q8_0 v1 (escala FP32) y v2 (escala FP16);
- dos cuerpos VNNI consecutivos y residuos AVX2 de 0, 32, 64 y 96 elementos;
- compatibilidad de compilación AVX1 y SSE2 bare-metal;
- rendimiento end-to-end Qwen3-8B Q8_0 bajo una configuración controlada.

No se considera una validación de AVX-512, CUDA/GPU, ni una prueba universal de superioridad de AVX-VNNI.

## 2. Plataforma física

- Equipo: MSI Thin 15 B12UC.
- CPU: Intel Core i7-12650H, 6 P-cores + 4 E-cores, 16 hilos lógicos.
- ISA observada: AVX2 y AVX-VNNI; no AVX-512.
- RAM: 16 GB instalada (aprox. 14 GiB disponibles al sistema).
- GPU: NVIDIA RTX 3050 Laptop 4 GB; **no utilizada**.
- SO: Ubuntu 26.04.1 LTS.
- Ejecución: CPU-only.
- Campaña A/B: 8 hilos, contexto 512, prompt 30 tokens, 84 tokens generados por ejecución.

## 3. Modelo y baseline

- Modelo: Qwen3-8B Q8_0, formato `.asmbin v2`.
- Tamaño: 8,713,535,680 bytes.
- SHA-256 del modelo: `7ec60f1784797259fad13e13339f342a9fb84881cc9dd6ac4513b7777d0a5c5f`.
- Baseline de referencia previo, AVX2: prefill 14.01 tok/s, decode 5.06 tok/s, RSS aprox. 7.54 GiB; 8 hilos, contexto 512 y prompt 30. Esta referencia es una campaña anterior y no se mezcla con las medianas A/B de esta iteración.
- Los dos binarios de la primera compilación A/B se identificaron por:
  - AVX2: `4ab0045eb92641e62d69f8354a2db09f71cf880905c15c813eca4424053ee5cd`
  - AVX-VNNI: `57e809a7ee4c226a03fc2a1533d641c6e3798825ef32ca7eaf71328854d96e38`

Los SHA anteriores son hashes de los ejecutables locales comunicados durante la validación. Los ejecutables no se suben a este repositorio; se preservan sus identificadores para trazabilidad.

## 4. Implementación

PR upstream #99 modifica siete ficheros:
- `.github/workflows/ci.yml`
- `01-qwen3-inference/test_math.asm`
- `Makefile`
- `scripts/test_math.py`
- `shared/isa.inc`
- `shared/matmul.asm`
- `shared/threads.asm`

### 4.1 Detección runtime

El detector `matmul_init_cpu_features`:
1. comprueba que CPUID leaf 7 está disponible;
2. comprueba OSXSAVE y AVX en CPUID leaf 1;
3. usa XGETBV y exige XCR0 bits XMM/YMM (bits 1 y 2);
4. comprueba que el subleaf 7.1 está disponible;
5. lee CPUID.7.1:EAX[4] (AVX-VNNI);
6. establece `g_has_avx_vnni` solo si todas las condiciones se cumplen.

La detección se inicializa una vez desde `tp_init`, antes de crear/arrancar workers. El test unitario llama explícitamente al detector porque no pasa por el pool de hilos. AVX2 permanece como fallback. `AVX_VNNI=0` permite compilar el binario AVX2-only; el valor por defecto `AVX_VNNI=1` incorpora el dispatch runtime, no fuerza la ejecución de instrucciones VNNI en CPUs incompatibles.

### 4.2 Kernel

- Macro `INT8_1ROW_4BLK_VNNI` procesa cuatro bloques Q8_0 (128 pesos) con cuatro acumuladores int32 independientes y cuatro instrucciones VPDPBUSD.
- Mantiene las escalas por bloque y la secuencia de conversión/acumulación FP32/FMA.
- La ruta VNNI se usa en los row-dot Q8 para escalas FP32 y FP16.
- Restaura `ymm15` (`q8_one16`) al salir del cuerpo VNNI para que la cola AVX2 y las siguientes operaciones reciban la constante esperada.
- AVX1 y `FAST_Q8=0` no incluyen/usan esta ruta.
- El build bare-metal no invoca el detector del pool Linux y conserva el fallback AVX2 inicializado a cero.

### 4.3 Antecedentes

- PR upstream #54: implementación anterior AVX-VNNI 256-bit, cerrada sin merge y basada en árbol antiguo; se usó como antecedente, no como base de código vigente.
- PR upstream #95: AVX-512-VNNI; no aplicable al i7-12650H del MSI.
- PR #99 porta el kernel al árbol actual y conserva dispatch seguro/fallback AVX2.

## 5. Validación diferencial en hardware MSI

El objetivo `make test-avx-vnni` ejecuta la matriz K=256/288/320/352. Para cada K compila un binario AVX2-only y otro VNNI. La compilación VNNI usa `REQUIRE_AVX_VNNI=1`, de modo que el test falla si el detector no selecciona AVX-VNNI en el hardware real.

| K | Cuerpos VNNI de 128 | Residuo AVX2 | Q8 v1 FP32 | Q8 v2 FP16 | Diferencia AVX2/VNNI máxima |
|---:|---:|---:|---:|---:|---:|
| 256 | 2 | 0 | PASS | PASS | 0.000e+00 |
| 288 | 2 | 32 | PASS | PASS | 0.000e+00 |
| 320 | 2 | 64 | PASS | PASS | 0.000e+00 |
| 352 | 2 | 96 | PASS | PASS | 0.000e+00 |

Errores máximos frente a referencia FP32:
- K=256: v1 1.907e-06; v2 1.431e-06.
- K=288: v1 1.907e-06; v2 1.907e-06.
- K=320: v1 3.815e-06; v2 1.907e-06.
- K=352: v1 9.537e-07; v2 9.537e-07.

Máximo global: `3.815e-06`, por debajo del umbral `1e-5`. En las ocho comparaciones (cuatro K × dos formatos) AVX2 y VNNI dieron diferencia absoluta máxima exactamente cero. Los cuatro casos terminaron con `ALL PURE-ASM MATH & SIMD KERNEL UNIT TESTS PASSED!`.

### 5.1 Incidencia corregida durante el desarrollo

La primera ampliación de K=288 falló solo en Q8 v2 FP16: la ruta contenía todavía un `mov rcx,160` heredado del test anterior, pese a que el buffer y payload ya eran K=288. Se corrigieron los argumentos K restantes y se volvió a ejecutar; ambas variantes v1/v2 pasaron con diferencia AVX2/VNNI cero. Posteriormente el harness se parametrizó y se amplió a los cuatro K de la matriz. No se oculta el fallo inicial: queda registrado como defecto del test harness, corregido antes de la validación final.

## 6. Benchmark A/B end-to-end

### 6.1 Condiciones

- Modelo y SHA: Qwen3-8B Q8_0, el indicado en §3.
- MSI i7-12650H, CPU-only, 8 hilos.
- Contexto 512, prompt 30 tokens.
- Tres parejas, orden alternado AVX2/VNNI y VNNI/AVX2.
- Cada ejecución produjo 84 tokens (EOS antes del límite solicitado de 96).
- Seis ejecuciones por variante.
- RSS de ambas variantes aprox. 7.54 GiB.
- Las salidas de las seis ejecuciones emparejadas fueron idénticas.

### 6.2 Valores individuales conservados

| Variante | Prefill tok/s (6 ejecuciones) | Decode tok/s (6 ejecuciones) |
|---|---|---|
| AVX2 | 14.52, 13.28, 13.01, 12.67, 12.36, 12.38 | 5.01, 5.05, 5.05, 5.04, 5.03, 5.02 |
| AVX-VNNI | 15.64, 15.98, 15.34, 15.07, 14.51, 14.26 | 5.13, 5.14, 5.10, 5.09, 5.12, 5.11 |

### 6.3 Medianas y lectura

| Métrica | AVX2 | AVX-VNNI | Diferencia descriptiva |
|---|---:|---:|---:|
| Prefill | 12.845 tok/s | 15.205 tok/s | +18.4% |
| Decode | 5.035 tok/s | 5.115 tok/s | +1.59% |

La mejora de prefill es consistente en esta pequeña muestra (los seis valores VNNI superan los seis AVX2), pero es una medida end-to-end y no aísla exclusivamente el kernel. Decode mejora poco (+1.59%) y no debe generalizarse. Las medianas de esta campaña no deben confundirse con el baseline histórico AVX2 de 14.01/5.06 tok/s ni con la campaña distinta del 2 de diciembre.

**Conclusión limitada:** la ruta VNNI es numéricamente equivalente en la matriz probada y mostró mejor throughput en este workload concreto. Se requiere perfilado/benchmark aislado adicional para atribuir causalidad y caracterizar otros contextos, prompts, hilos y modelos.

## 7. CI y compatibilidad

Workflow run [#152 / 47002754276](https://github.com/alesha-pro/llm.asm/actions/runs/47002754276): todos los cinco jobs finalizaron `completed/success`:
- build (all phases);
- QEMU smoke Qwen3-0.6B Q4_0;
- QEMU smoke Qwen3-0.6B Q4_K;
- QEMU smoke Qwen3-0.6B Q8_0;
- QEMU/KVM benchmark Q8_0 vs Q4_0 vs Q4_K.

El job build incluye `make all`, build de compatibilidad AVX1 (`AVX1=1 AVX_VNNI=1`), build SSE2 bare-metal (`SSE2=1 AVX_VNNI=1`), `make check-all`, tests matemáticos/kernels y validación de imagen Multiboot.

**Límite:** QEMU/CI valida compilación, fallback y smokes de modelos de prueba; no sustituye la detección/ejecución VNNI real en MSI. Esa evidencia proviene de la matriz hardware §5.

## 8. Historial técnico relevante

- PR #99 head inicial: `58979e47c0b5a86df04b44d8e449d98663023259`.
- Test diferencial inicial y guard de dispatch: commits `770a4d4` y `7132ae0d8edda6853c9acb5f9c229bec40d4a3ab`.
- Parametrización de la matriz y correcciones del harness: commits comunicados `6185d289559098a53f7e0191d3fc2814b5a20796`, `83ad1ac3d5ee8e441c6d2011ec34ab79dee9060e`, `bbec11c6`, `3b0c1d53`.
- Commit final con CI AVX1/SSE2: `84518d9d677d013f4d551ad5aa9d21859202d0c7`.
- PR upstream #99: abierto, Ready for review, mergeable; no fusionado.
- CI final: run #152, success.

Los identificadores abreviados se conservan tal como se comunicaron en la sesión; el head SHA completo y el diff del PR son la referencia canónica del estado final.

## 9. Artefactos, logs y trazabilidad

- [PR #99, diff completo y discusión](https://github.com/alesha-pro/llm.asm/pull/99).
- [CI run #152](https://github.com/alesha-pro/llm.asm/actions/runs/47002754276).
- [Transcripción consolidada de validación MSI](MSI-VALIDATION-TRANSCRIPT.md).
- [Manifiesto de hashes y artefactos](ARTIFACT-MANIFEST.md).
- [Campaña A/B previa del 2026-12-02](https://github.com/robertosantosx2/LEONES/tree/research/qwen3-8b-avx2-vnni-ab-2026-12-02/research/experiments/qwen3-8b-avx2-vnni-20261202).

**Limitación de preservación:** en esta sesión no se proporcionaron ni quedaron accesibles los ficheros de log crudos del directorio de trabajo MSI para la campaña del 3 de diciembre. Por ello, el archivo `MSI-VALIDATION-TRANSCRIPT.md` es una transcripción consolidada de los resultados y salidas comunicados, no un log binario/terminal íntegro. Tampoco se copian al repositorio el modelo de 8.7 GB ni los ejecutables locales; se registran sus SHA-256. Los artefactos crudos de la campaña del 2 de diciembre sí están en su expediente separado. No se atribuye a este expediente la existencia de logs que no se han recuperado.

## 10. Conclusión y siguientes pasos

1. PR #99 está listo para revisión upstream, no fusionado.
2. La detección real AVX-VNNI y la equivalencia AVX2/VNNI están validadas en MSI para los cuatro tamaños K y ambos layouts Q8.
3. CI de compatibilidad y QEMU terminó completamente en verde.
4. El benchmark end-to-end favorece VNNI en este workload, con una mejora mucho más clara en prefill que en decode; no se generaliza.
5. Siguientes trabajos de investigación: benchmark de kernel aislado, perfiles con prompts/contextos mayores y sweep de hilos, manteniendo AVX2 como fallback y conservando comparabilidad estricta.

---
*Expediente LEONES — Qwen3-8B AVX-VNNI 256-bit — 2026-12-03.*
