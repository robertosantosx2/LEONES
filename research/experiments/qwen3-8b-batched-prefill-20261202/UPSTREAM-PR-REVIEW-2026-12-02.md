# Upstream llm.asm — revisión de PRs (2026-12-02)

**Repositorio:** https://github.com/alesha-pro/llm.asm  
**Alcance:** consulta de 64 PRs visibles en la búsqueda del repositorio, revisión prioritaria de los PRs recientes y de los cambios que afectan a prefill, KV-cache, SIMD y la plataforma. Estado comprobado directamente en GitHub el 2026-12-02.

## 1. Cambios integrados desde la última revisión

| PR | Estado | Merge commit | Novedad / efecto |
|---|---|---|---|
| [#64 Q4_0 / Q4_K](https://github.com/alesha-pro/llm.asm/pull/64) | Merged | `808bba16414cab259f549631541a56e6192d5ba3` | Añade formatos Q4 y layout v4. Es base directa de la integración de #80. |
| [#80 Batched prefill](https://github.com/alesha-pro/llm.asm/pull/80) | Merged | `3acd9ddcb2a930165bd14ff3a8e678315a519977` | Prefill en chunks de hasta 32 tokens, reutilizando la lectura de filas de pesos. Mantiene paridad bit a bit; Q4 y Qwen3.5 conservan fallback token-wise. |
| [#89 /tokens](https://github.com/alesha-pro/llm.asm/pull/89) | Merged | `a73ddf40278e03ca211679e4ee87b3c16a386f03` | Permite previsualizar tokens del prompt sin alterar el estado de chat ni una continuación /more. |
| [#92 COM1 sin UART](https://github.com/alesha-pro/llm.asm/pull/92) | Merged | `0d16292bfba8a15e0c1af616d3536bfc8cbd4ff1` | Trata LSR=0xFF como ausencia de UART; dependencia relevante para la entrada USB de #94. |
| [#90 paired-head attention](https://github.com/alesha-pro/llm.asm/pull/90) | Merged | `346f1d104b8a3612391af4eaf4a1fb86052488a9` | Lee K/V una vez por pareja de query heads cuando la relación GQA es par. Autor informa +13% decode y +6% prefill en Qwen3-0.6B, VM Xeon 2 vCPU; no es parte del commit #80 usado en nuestra campaña. |
| [#63 CPU power policy](https://github.com/alesha-pro/llm.asm/pull/63) | Merged | `4c172a237e83ccbfea50c91567d3f81cf4f554c5` | Conserva /clock, /turbo on/off y turbo al arranque. El tiled prefill se retiró y queda cubierto por #80. |
| [#70 paged KV + sesiones](https://github.com/alesha-pro/llm.asm/pull/70) | Merged | `cb3d23cc96f0e5e1274bc9c92691125b34b912f4` | Tras rebase, incorpora reservas de chunk para batch32, ctx_shift compatible con páginas, estado DeltaNet separado por sesión en Qwen3.5 y corrección de reserva al cerrar respuestas truncadas. Checks Qwen3/Qwen3.5, AVX1/SSE2, FAST_Q8=0 y cuatro sesiones QEMU reportados como pasados. |

La secuencia de integración comunicada por el mantenedor (#64 → #80 → #63 → #70) ya se ha completado. #70 confirmó en su comentario final que los campos KV empiezan en 456, que la reserva cubre el prompt antes de los chunks de 32, y que la paginación Qwen3.5 conserva estado DeltaNet por sesión.

## 2. PRs abiertos de mayor interés

A la hora de la consulta, la búsqueda devolvió **9 PRs abiertos**. Los tres más recientes y técnicamente relevantes son:

### #95 — AVX512-VNNI para batched prefill
https://github.com/alesha-pro/llm.asm/pull/95

- Follow-up directo de #80: añade kernel con `vpdpbusd`, mosaico de 2 filas × 4 tokens y dispatch runtime CPUID + XCR0.
- El PR afirma paridad bit-identical con AVX2 y publica resultados en Ryzen 9 7900 y Xeon Sapphire Rapids.
- CI del head `71696053906d97aaf9ee9e93fc80ab55422d0903`: **success**.
- **Compatibilidad MSI:** nuestro i7-12650H tiene AVX2 y AVX-VNNI de 256 bits, pero no AVX512-VNNI / AVX512VL. No puede ejecutar este kernel; la campaña MSI documentada aquí valida el camino AVX2 de #80, no #95.
- Comentario de resultados publicado por nosotros en #95 (comment ID `7360089234`), explicando esta distinción y enlazando la medición real de #80.
- Revisión técnica a vigilar: dispatch CPUID/XCR0, fallback AVX2 en todos los builds, colas de tokens y escalas FP16/FP32, y paridad exacta en los casos de K no múltiplo del tile. El PR documenta fallback para K % 128 != 0 y escalas FP32; verificarlo en el diff y CI específica sigue siendo importante.

### #93 — Migración de builds a ASMR
https://github.com/alesha-pro/llm.asm/pull/93

- Sustituye la orquestación Makefile por ASMR para inference, kernels Qwen3/Qwen3.5, trainer y Zero-App OS.
- CI del head `67dce868177731baa4f0ab9c83bc96b3b4a8c9bf`: **success**.
- El autor informa comparación byte a byte de siete artefactos, build incremental y ejecución CLI preservada.
- Riesgo/área de revisión: el bootstrap necesita un parche de build-script para ASMR 0.7.2 y fija una revisión externa hasta que exista el hook upstream. Conviene mantener pin verificable, hashes y revisión de supply chain; la migración es amplia y toca el camino de build de todas las fases.

### #94 — Driver xHCI USB HID para UEFI
https://github.com/alesha-pro/llm.asm/pull/94

- Añade controlador xHCI polled compartido, presentado a las capas superiores como entrada PS/2, para teclados/ratones USB en UEFI.
- CI del head `e8277abc8a45062e84e984bc70286e51bb29d562`: **success**.
- Evidencia declarada: QEMU/OVMF y pruebas en hardware Intel 8-series y AMD; depende de la corrección #92 para sistemas sin COM1.
- Límites explícitos: sin hubs ni hotplug, solo HID boot protocol, máximo dos controladores y cuatro dispositivos por controlador; parte de la tabla de IDs PCH se reconoce como no contrastada y solo 8086:8C31 fue probado.
- La superficie DMA/MMIO, handoff BIOS/OS y el mapeo de BAR deben seguir siendo foco de revisión; no se ha hecho aquí una validación independiente de hardware.

### Otros PRs abiertos
- [#22 bench_compare.sh](https://github.com/alesha-pro/llm.asm/pull/22): comparación llama.cpp; revisar parsing robusto, repetición/logs y separación explícita entre prefill no comparable y decode.
- [#41 Windows console](https://github.com/alesha-pro/llm.asm/pull/41): host Windows para el harness; el propio PR dice que no se ha probado inferencia real ni el hypervisor.
- [#43 WHPX](https://github.com/alesha-pro/llm.asm/pull/43): modo QEMU Windows; WHPX real aún pendiente de confirmación en Windows.
- [#82 README formatting](https://github.com/alesha-pro/llm.asm/pull/82): documentación.
- [#77 Vietnamese Base27](https://github.com/alesha-pro/llm.asm/pull/77): laboratorio aislado.
- [#34 Limine UEFI](https://github.com/alesha-pro/llm.asm/pull/34): objetivo UEFI nativo; mantener atención a pruebas de hardware/boot y compatibilidad con el camino Multiboot existente.

## 3. Resultados MSI publicados en upstream

### Comentario nuevo en #80
https://github.com/alesha-pro/llm.asm/pull/80#issuecomment-7360088501

Publicamos la campaña A/B sobre el merge exacto #80 (`3acd9dd...`):
- MSI Thin 15 B12UC, Intel Core i7-12650H, CPU-only, Qwen3-8B Q8_0.
- 4 hilos fijados a CPUs 4–7, contexto 2048, FAST_Q8=1.
- Mismo binario y prompts de 130 + 84 tokens; batch32 frente a `--no-batch`.
- 2 warmups + 10 parejas alternadas.
- 8.6960 tok/s frente a 4.9674 tok/s: **+75.061%** de throughput de prefill.
- 10/10 parejas favorecen batch32; diferencia emparejada 18,472.194 ms, IC95% [15,526.593, 21,417.795] ms.
- Se explicitaron swap desigual y la anomalía de 7078.07 s de tiempo total en ROUND-09; no se eliminó el dato ni se atribuyó causalidad sin evidencia.
- No se afirmó mejora de decode.

### Comentario nuevo en #95
https://github.com/alesha-pro/llm.asm/pull/95#issuecomment-7360089234

Aclaramos que el MSI no tiene AVX512-VNNI y que la prueba mide solo el kernel AVX2 de #80. No extrapolamos los resultados al kernel `vpdpbusd`.

## 4. Conclusión de la revisión

- El cambio de mayor impacto para nuestro objetivo de acelerar inferencia CPU en el MSI es #80: está integrado y ahora cuenta con una validación real sobre Qwen3-8B Q8_0 en el i7-12650H.
- #95 es el siguiente experimento SIMD relevante, pero requiere otra plataforma (Zen 4 o Sapphire Rapids) para validar su kernel AVX512-VNNI.
- #90 puede afectar a decode y atención con GQA, pero fue fusionado después del commit #80 que usamos; medirlo requiere una campaña separada contra el nuevo main.
- #63 y #70 ya están integrados; #70 incorpora explícitamente compatibilidad con el prefill en chunks de #80.
- #93 y #94 tienen CI verde según los heads consultados; la revisión de riesgos anterior no equivale a aprobación de esos PRs.

## 5. Método y cautelas

- Los estados y hashes se consultaron en GitHub; los estados CI citados corresponden a los heads indicados.
- Los números de rendimiento MSI proceden de la campaña del experimento enlazado, no de las descripciones de los PRs.
- Esta revisión no ejecuta builds ni pruebas en el MSI y no sustituye una revisión línea por línea completa de todos los PRs históricos.
