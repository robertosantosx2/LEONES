# Mobile-LLMs-ARM — Roadmap técnico

Este roadmap organiza gates de investigación; no declara aceptación anticipada.

## G0 — Inventario y procedencia
- [ ] Consolidar proyectos Android, Linux ARM, runtimes, SDKs y aceleradores.
- [ ] Confirmar repositorio/fuente primaria, licencia, actividad y plataforma.
- [ ] Deduplicar y mantener historial; marcar candidatos no verificados.

## G1 — Matriz SoC/OS/acelerador
- [ ] ARM ISA: NEON, dotprod, i8mm y extensiones disponibles.
- [ ] Android API/ABI/NDK, root/no-root y restricciones de procesos.
- [ ] Linux móvil: kernel, firmware, GPU/NPU y estado de drivers.
- [ ] Qualcomm Hexagon/HTP, QNN/FastRPC; MediaTek y Exynos cuando haya documentación.
- [ ] Distinguir soporte teórico, compilación y ejecución probada.

## G2 — Runtime y modelos
- [ ] llama.cpp, MLC LLM, LiteRT y ExecuTorch.
- [ ] Termux/proot frente a app nativa/JNI.
- [ ] Modelos compactos, VLM, ASR/TTS, MoE ligeros y embeddings.
- [ ] Cuantización, KV cache, contexto, concurrencia y API local.

## G3 — Benchmark móvil NEPENTHES
- [ ] TTFT, prefill, decode y throughput sostenido.
- [ ] RAM, picos de memoria, energía por token y potencia.
- [ ] Temperatura, duración, thermal throttling y recuperación.
- [ ] Calidad de tarea junto al rendimiento.
- [ ] Guardar comandos, versiones, hashes, logs y CSV/JSON.

## G4 — Linux móvil y embedded
- [ ] postmarketOS, Ubuntu Touch y Linux ARM en dispositivos compatibles.
- [ ] Drivers, firmware, upstream status y restricciones de kernel.
- [ ] SBC/edge ARM como contraste, no sustituto de teléfono.

## G5 — Nodos y clústeres
- [ ] Teléfono como servidor local y nodo REDIL.
- [ ] Descubrimiento, health checks, colas, límites térmicos y scheduling.
- [ ] Medir red, latencia E2E y coste de particionado.
- [ ] Pool de teléfonos antiguos, energía, carga y seguridad.

## G6 — Curación e integración
- [ ] Revisión humana de candidatos, licencias y dependencias.
- [ ] Promoción selectiva a Atlas y adaptadores Router.
- [ ] Incorporación del protocolo a NEPENTHES si la evidencia lo justifica.
- [ ] Evaluar REDIL y publicar límites, fallos y no-resultados.

## Riesgos

| Riesgo | Control |
|---|---|
| Claims NPU no reproducibles | separar prefill/decode y exigir versiones/logs |
| SDK o firmware propietario | registrar disponibilidad, licencia y acceso real |
| Thermal throttling | sesiones largas y temperatura |
| Fragmentación Android | matriz por dispositivo/OS/SoC |
| Benchmarks incomparables | protocolo común y hashes |
| Fuentes sociales anecdóticas | marcar como pistas, no evidencia de ejecución |
| Scraping limitado | registrar errores y respetar términos |

G0 en implementación; G1-G6 pendientes. Solo pruebas físicas con artefactos permiten estado MEASURED.

## Campaña de dispositivo — Xiaomi Mi 9T Pro

Esta campaña concreta el trabajo G1-G3 para la plataforma móvil de referencia, sin alterar la autoridad del INDEX maestro de NEPENTHES.

- [Perfil de hardware](../../../hardware/XIAOMI-MI-9T-PRO-6GB.md)
- [Plan de pruebas y gates](devices/XIAOMI-MI-9T-PRO-TEST-PLAN.md)
- [Matriz de runtimes](devices/XIAOMI-MI-9T-PRO-RUNTIME-MATRIX.md)
- [Protocolo NEPENTHES móvil](devices/XIAOMI-MI-9T-PRO-BENCHMARK-PROTOCOL.md)

Checkpoint: Android/API, ABI, kernel, root y drivers UNKNOWN; almacenamiento libre >30 GB según el usuario. La campaña empieza sin root. No se autoriza modificación de bootloader, ROM, kernel ni firmware. No existen aún resultados físicos medidos. La matriz de rendimiento es una hipótesis de investigación y no un ranking observado.


## Subcampaña — Samsung Galaxy A30s

Objetivo: caracterizar el A30s como nodo ARM64 secundario y evaluar inferencia compacta, Termux/Debian PRoot y, separadamente, la viabilidad de Linux nativo.

- [Expediente y estado de evidencia](devices/SAMSUNG-GALAXY-A30S-RESEARCH-2026-12-16.md)

G0 físico y smoke test Vulkan compute completados en `SM-A307FN`: Exynos 7904, Android 11, ARM64, kernel 4.4.177, 3,64 GiB RAM, CPU 6×A53 + 2×A73, Mali-G71, Vulkan 1.1.131 y ZRAM 2 GiB. El binario ARM64 ejecutado físicamente creó pipeline compute, despachó 256 elementos, verificó checksum `99712` y terminó en `A30S_VULKAN_COMPUTE_SMOKE: PASS`. Evidencia: [informe de ejecución física](devices/SAMSUNG-A30S-VULKAN-COMPUTE-PHYSICAL-2026-12-16.md). Siguiente gate: microbenchmark de latencia/throughput y caracterización térmica/energética. Inferencia LLM GPU y Linux nativo siguen sin demostrar. Mantener Android sin root y no modificar bootloader, recovery, particiones, kernel, ROM ni firmware. El Xiaomi Mi 9T Pro conserva su condición de referencia móvil.

## Subcampaña — Xiaomi Mi 9T Pro / Linux 7.3

Objetivo: kernel Linux 7.3 funcional, estable, reproducible y mantenible para `raphael` / SM8150.

- [Trazabilidad de fuente](../../../research/mobile-llms-arm/raphael-linux-7.3-source-lineage-2026-12-16.md)
- [Auditoría Device Tree y bindings](../../../research/mobile-llms-arm/raphael-linux-7.3-dt-bindings-audit-2026-12-16.md)
- [Auditoría de build y procedencia](../../../research/mobile-llms-arm/raphael-linux-7.3-build-provenance-audit-2026-12-16.md)
- [Matriz de aceptación](../../../research/mobile-llms-arm/raphael-linux-7.3-acceptance-matrix-2026-12-16.md)
- [PR de CI DTB en GitHub Actions](https://github.com/robertosantosx2/LEONES/pull/407)

Gates actuales: source lineage verificada; Kconfig PASS; rebase estable de 63 commits; DTB y bindings PASS; strict dt-validate PASS con cero errores y cero advertencias; cross-build ARM64 PASS en PR #392; artefacto publicado (run #18), con una repetición de empaquetado optimizado #19 no bloqueante; validación física pendiente y no autorizada. No promover a COMPATIBLE/BOOT_VERIFIED/ACCEPTED sin evidencias correspondientes.


### Base estable de mantenimiento

La rama Raphael localizada parte de Linux v7.3.0, pero la base objetivo es ahora **Linux 7.3.9** (última revisión estable publicada el 2026-12-14). El patch stack de 65 commits debe rebasarse sobre ese tag antes de compilar y validar.

- [Auditoría de actualización a v7.3.9](../../../research/mobile-llms-arm/raphael-linux-7.3-stable-base-2026-12-16.md)
- [Reconciliación de configuración Kconfig](../../../research/mobile-llms-arm/raphael-linux-7.3-config-reconciliation-2026-12-16.md)
- [CI DT y rebase estable — integrado](https://github.com/robertosantosx2/LEONES/pull/407)
- [Preflight MSI de solo lectura](../../../research/mobile-llms-arm/raphael-linux-7.3-msi-handoff-2026-12-16.md)
- [Cross-build ARM64 y rebase estable](https://github.com/robertosantosx2/LEONES/pull/392)

La base de mantenimiento v7.3.9 ya supera los gates de rebase, configuración y Device Tree en GitHub. No declarar COMPATIBLE/BOOT_VERIFIED/ACCEPTED hasta completar la inspección de boot chain, arranque controlado autorizado y pruebas físicas por subsistema.


### FastRPC / SLPI — alcance de la primera base estable

El rebase detectó que los cambios Sensors PD de Raphael interfieren con el heap Audio PD ya mantenido por Linux 7.3.9. El primer baseline conserva ADSP/audio y deja SLPI/Sensors PD deshabilitado hasta una adaptación FastRPC separada.

- [Análisis del conflicto y resolución](../../../research/mobile-llms-arm/raphael-linux-7.3.9-fastrpc-conflict-2026-12-16.md)


## Campaña secundaria — Samsung Galaxy S6 Edge+ (SM-G928F)

Objetivo: evaluar inferencia compacta Android ARM64, runtime CPU, posible APK nativa y viabilidad documental de Linux/Debian sin alterar el teléfono.

- [Perfil de hardware](../../../hardware/SAMSUNG-GALAXY-S6-EDGE-PLUS.md)
- [Plan de campaña y gates](devices/SAMSUNG-GALAXY-S6-EDGE-PLUS-PLAN.md)

Checkpoint G0 completado: SM-G928F/zenlte con LineageOS 21 (Android 14), ABI `arm64-v8a`, kernel 3.10.108, 8 CPU online, ~3,6 GiB RAM física, Termux/SSH y smoke tests C++/OpenBLAS, Rust y Go. No se ha probado llama.cpp ni inferencia LLM. El port Linux 6.6 hallado corresponde a SM-G9280, no al SM-G928F. G1 (runtime CPU e inferencia compacta) pendiente. No se autoriza ninguna nueva modificación destructiva.
