# Transcripción consolidada — validación MSI AVX2 / AVX-VNNI

**Expediente:** [Qwen3-8B AVX-VNNI 256-bit](README.md)  
**Fuente:** resultados de consola comunicados en la conversación de trabajo del 2026-12-03.  
**Naturaleza:** transcripción fiel de las métricas y líneas de estado preservadas; no es una captura íntegra de stdout/stderr ni sustituye los logs originales del directorio local.

## 1. Identidad de binarios A/B

```text
AVX2:     4ab0045eb92641e62d69f8354a2db09f71cf880905c15c813eca4424053ee5cd
AVX-VNNI: 57e809a7ee4c226a03fc2a1533d641c6e3798825ef32ca7eaf71328854d96e38
CPU flags: avx2, avx_vnni
```

## 2. Benchmark A/B inicial (no concluyente)

Primera ejecución comunicada:
```text
AVX2: prefill 8.83 tok/s | decode 5.04 tok/s | wall 6.50 s | RSS 7,880,828 KB
VNNI: prefill 17.15 tok/s | decode 5.26 tok/s | wall 4.71 s | RSS 7,881,184 KB
```
Se trató como observación preliminar, no como resultado estadístico ni como prueba aislada del kernel.

## 3. Benchmark A/B controlado — seis ejecuciones por variante

Condiciones: Qwen3-8B Q8_0, contexto 512, prompt 30, 8 hilos; tres parejas con orden alternado; 84 tokens generados por ejecución; RSS aprox. 7.54 GiB.

```text
AVX2 prefill: 14.52, 13.28, 13.01, 12.67, 12.36, 12.38 tok/s
VNNI prefill: 15.64, 15.98, 15.34, 15.07, 14.51, 14.26 tok/s

AVX2 decode:  5.01, 5.05, 5.05, 5.04, 5.03, 5.02 tok/s
VNNI decode:  5.13, 5.14, 5.10, 5.09, 5.12, 5.11 tok/s

AVX2 median:  prefill 12.845 tok/s | decode 5.035 tok/s
VNNI median:  prefill 15.205 tok/s | decode 5.115 tok/s
Change:       prefill +18.4% | decode +1.59%
Outputs:      identical across paired inference runs
RSS:          approx. 7.54 GiB both variants
```

## 4. Matriz diferencial Q8_0

La primera ejecución K=288 tuvo un fallo de harness en v2 FP16 debido a un argumento K que permanecía fijado en 160. Se corrigió antes de la matriz final.

Salida final resumida comunicada por el usuario:

```text
K=256
AVX2/VNNI Q8 v1 max_abs_diff = 0.000e+00
AVX2/VNNI Q8 v2 max_abs_diff = 0.000e+00
v1 vs FP32 max_abs_err = 1.907e-06
v2 vs FP32 max_abs_err = 1.431e-06
ALL PURE-ASM MATH & SIMD KERNEL UNIT TESTS PASSED!

K=288
AVX2/VNNI Q8 v1 max_abs_diff = 0.000e+00
AVX2/VNNI Q8 v2 max_abs_diff = 0.000e+00
v1 vs FP32 max_abs_err = 1.907e-06
v2 vs FP32 max_abs_err = 1.907e-06
ALL PURE-ASM MATH & SIMD KERNEL UNIT TESTS PASSED!

K=320
AVX2/VNNI Q8 v1 max_abs_diff = 0.000e+00
AVX2/VNNI Q8 v2 max_abs_diff = 0.000e+00
v1 vs FP32 max_abs_err = 3.815e-06
v2 vs FP32 max_abs_err = 1.907e-06
ALL PURE-ASM MATH & SIMD KERNEL UNIT TESTS PASSED!

K=352
AVX2/VNNI Q8 v1 max_abs_diff = 0.000e+00
AVX2/VNNI Q8 v2 max_abs_diff = 0.000e+00
v1 vs FP32 max_abs_err = 9.537e-07
v2 vs FP32 max_abs_err = 9.537e-07
ALL PURE-ASM MATH & SIMD KERNEL UNIT TESTS PASSED!
```

La variante VNNI se construyó con `REQUIRE_AVX_VNNI=1`; por tanto, el test fallaba si el detector no seleccionaba AVX-VNNI en el MSI. Máximo error frente a referencia FP32: 3.815e-06, umbral <1e-5.

## 5. Estado de CI

```text
Workflow run: 47002754276
QEMU smoke (Qwen3-0.6b q4_k): completed / success
build (all phases):            completed / success
QEMU smoke (Qwen3-0.6b q4_0):  completed / success
QEMU smoke (Qwen3-0.6b q8_0):  completed / success
QEMU/KVM benchmark:            completed / success
```

En el job principal: make all, AVX1 fallback build, SSE2 bare-metal build, make check-all, kernel tests y validación Multiboot completados correctamente.

## 6. Limitaciones

- No se recuperaron los logs crudos del directorio local MSI durante esta sesión.
- Esta transcripción no debe presentarse como stdout íntegro.
- Los hashes de binarios/modelo se conservan en `ARTIFACT-MANIFEST.md`; los binarios y el modelo no están adjuntos aquí.
- La evidencia de ejecución VNNI real es la matriz ejecutada en MSI; QEMU/CI es evidencia complementaria de build/compatibilidad/smoke, no sustituto de la prueba hardware.
