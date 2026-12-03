# Qwen3-8B — integración de prefill batched (#98) y AVX-VNNI 256-bit (#99) sobre paged-KV (#107)

**Fecha:** 2026-12-03  
**Estado:** MSI VALIDATED — PASS funcional y diferencial; benchmark A/B exploratorio, 3 parejas  
**Repositorio de implementación:** [alesha-pro/llm.asm PR #112](https://github.com/alesha-pro/llm.asm/pull/112)  
**Rama integrada:** `integration/qwen3-batched-prefill-avx-vnni-2026-12-03`  
**Commit validado:** `46228fcf8f64b2086ac08c90ff467e8ea2b49fcd`  
**Base:** upstream main con #107, commit `2e5203d79786854dc5388ff23b22050958cd31f4`.

## 1. Objetivo y alcance

Validar que la ruta de prefill por lotes de #98 y el kernel AVX-VNNI de 256 bits de #99 conviven sobre la arquitectura paged-KV de #107, sin reintroducir la reserva eager de KV ni perder la ruta AVX-VNNI compatible con el Intel Core i7-12650H.

La integración conserva rutas SIMD separadas: AVX512-VNNI cuando el CPU/OS exponen los requisitos completos, AVX-VNNI 256-bit cuando está disponible y AVX2 como fallback. La máquina MSI usa AVX2 + AVX-VNNI 256-bit; no dispone de AVX512-VNNI.

## 2. Plataforma y condiciones

- MSI Thin 15 B12UC; Intel Core i7-12650H; Ubuntu 26.04.1 LTS; 16 GB RAM; RTX 3050 Laptop 4 GB (GPU no utilizada).
- CPU-only; Qwen3-8B Q8_0 ASMBIN v2.
- Modelo: `/home/ssantos/models/qwen3-8b-q8_0.asmbin`.
- SHA-256 del modelo: `7ec60f1784797259fad13e13339f342a9fb84881cc9dd6ac4513b7777d0a5c5f`.
- 8 hilos; contexto 1024; prompt de 572 tokens; 64 tokens generados.
- A/B emparejado, orden alterno: AVX2/VNNI, VNNI/AVX2, AVX2/VNNI.
- Builds separados con `AVX_VNNI=0` y `AVX_VNNI=1`; ambos ejecutables se conservaron con SHA-256.

## 3. Validación funcional y diferencial

| Gate | Resultado |
|---|---|
| `make test-avx-vnni`, K=256/288/320/352 | PASS |
| Detección runtime AVX-VNNI exigida en los tests VNNI | PASS |
| Build independiente AVX2 | PASS |
| Build independiente AVX-VNNI | PASS |
| Seis inferencias end-to-end | PASS |
| Comparación de las seis salidas normalizadas | PASS — idénticas |

Hashes de los binarios medidos:

- AVX2: `4dbb183383f9699d12a335342d6b9ad4a433492c5a42fcf48500f563297b41fc`
- AVX-VNNI: `dab6c3df2d8841ea94b69e3491347d73acb96cb9ea6fea4aa88e0cc46f76c178`

## 4. Resultados A/B MSI

Todas las velocidades están en tokens/s.

| Pareja | Prefill AVX2 | Prefill VNNI | Decode AVX2 | Decode VNNI |
|---|---:|---:|---:|---:|
| 1 | 14.46 | 18.79 | 3.90 | 5.07 |
| 2 | 17.07 | 18.97 | 5.32 | 4.80 |
| 3 | 16.18 | 17.39 | 5.33 | 5.39 |
| **Mediana** | **16.18** | **18.79** | **5.33** | **5.07** |

- Prefill mediano: AVX-VNNI **+16.1 %** respecto a AVX2.
- Decode mediano: AVX-VNNI **−4.9 %** respecto a AVX2.
- La ruta VNNI mejora el prefill en las tres parejas; decode no presenta una mejora consistente.
- Estos datos describen exclusivamente este equipo, modelo, contexto, prompt y configuración. Tres parejas constituyen evidencia exploratoria, no una caracterización estadística ni una garantía de mejora universal.
- No atribuir todo el incremento a una instrucción aislada: se mide el comportamiento end-to-end de los builds integrados, incluyendo el prefill batched.

## 5. Integridad, memoria y compatibilidad

La revisión estática de la rama y CI verificaron que el paged-KV de #107 conserva la reserva lazy mediante `sys_mmap_anon`; no se reintroduce `MAP_POPULATE`/ `sys_mmap_anon_populate` para materializar eager los bloques KV. Se mantienen los límites de la tabla de bloques, free-list, reciclaje y zero-before-reuse.

Las rutas SIMD tienen detección y requisitos de estado separados: AVX512-VNNI requiere estado ZMM/opmask/XCR0 y AVX512F/VL/VNNI; AVX-VNNI 256-bit requiere OSXSAVE, AVX, XMM/YMM y CPUID.7.1:EAX[4]. AVX2 permanece como fallback. La inicialización de características se realiza antes del arranque de workers.

Se corrigió además el camino de fallo parcial de asignación del arena de activaciones batch para liberar el mapping si falla el mapping de scratch por hilo. La asignación de `CTX_BB_SCRQ` conserva el tamaño máximo de threads por la secuencia actual de inicialización (`model_init` precede a `tp_init`); no se rediseñó ese ciclo de vida en este cambio.

No se observaron eventos OOM en la ventana consultada; la consulta del journal solo devolvió los marcadores de habilitación/deshabilitación del OOM killer. No se debe presentar esto como una auditoría exhaustiva de memoria del sistema.

## 6. CI y artefactos

- CI de integración: [run #47191877491](https://github.com/alesha-pro/llm.asm/actions/runs/47191877491), cinco jobs PASS, incluyendo build, AVX1 fallback, SSE2 bare-metal, kernel tests, QEMU smokes Q4_0/Q4_K/Q8_0 y prefill Q8_0 de 572 tokens (umbral mínimo 128).
- PR de integración: [#112](https://github.com/alesha-pro/llm.asm/pull/112), permanece draft hasta revisión/aceptación upstream.
- Script reproducible: [validate_avx_vnni_integration_msi.sh](https://github.com/alesha-pro/llm.asm/blob/integration/qwen3-batched-prefill-avx-vnni-2026-12-03/scripts/validate_avx_vnni_integration_msi.sh).
- Transcript consolidado y manifiesto: ficheros hermanos en este expediente.

**Ubicación local de resultados MSI:** `/home/ssantos/llm-asm-integration-20261203/artifacts/msi-avx-vnni-integration-20261203T211442Z/`. Los logs y normalized outputs permanecen en el MSI; no se suben binarios ni modelo a este expediente.

## 7. Limitaciones y siguiente gate

La validación local confirma compatibilidad funcional de las rutas probadas y equivalencia de las salidas normalizadas. No demuestra equivalencia de logits, calidad general, estabilidad bajo contextos largos, rendimiento en otros CPUs ni comportamiento GPU. La integración todavía necesita revisión upstream y aceptación del mantenedor. Mantener #98 y #99 abiertos hasta que #112 sea revisado y se resuelva su destino; no fusionar automáticamente.

