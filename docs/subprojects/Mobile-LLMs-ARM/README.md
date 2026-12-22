# Mobile-LLMs-ARM — investigación de IA local en móviles y sistemas ARM

Estado: investigación incorporada; catálogo y automatización en revisión mediante PR.

## Propósito

Investigar LLMs e IA local en Android ARM64, Linux móvil, Termux/proot, sistemas embebidos ARM y arquitecturas CPU+GPU+DSP/NPU. Medir compatibilidad, rendimiento sostenido, memoria, energía y temperatura.

## Catálogo

- [Observatorio HTML](../../../web/mobile-llms-arm.html)
- [Feed JSON](../../../web/data/mobile-llms-arm.json)
- [Registro de fuentes](../../../research/mobile-llms-arm/sources.json)
- [Generador](../../../scripts/research/mobile_llms_arm.py)
- [Roadmap](ROADMAP.md)
- [Dossier llm.asm: Linux móvil, bare metal ARM64 y Mobile Intelligence Platform](../../../research/mobile-llms-arm/llm-asm-mobile-intelligence-platform-2026-11.md)

El HTML es autocontenido y offline. La prospección se integra en Daily Atlas Prospection. GitHub y Reddit se consultan cuando sus APIs públicas están disponibles; X se mantiene como búsquedas directas hasta disponer de API autorizada.

## Taxonomía

| Área | Investigación |
|---|---|
| Android | runtimes nativos, JNI, NDK, no-root/root, API servers |
| Linux móvil | postmarketOS, Ubuntu Touch, Debian/Ubuntu ARM64, Termux/proot |
| CPU | ARM NEON, dotprod, i8mm y extensiones disponibles |
| GPU | Adreno, Mali, Vulkan, OpenCL y drivers |
| DSP/NPU | Qualcomm Hexagon/HTP, QNN, MediaTek APU, Exynos |
| Modelos | LLM compactos, VLM, MoE, ASR, TTS y embeddings |
| Sistemas | agentes locales, nodos edge y clústeres de teléfonos |
| Eficiencia | cuantización, KV cache, prefill/decode, energía y throttling |

## Evidencia y estados

- discovered: hallazgo automático.
- pending_review: requiere inspección primaria.
- source_verified: fuente y metadatos confirmados; no implica ejecución.
- reproduced: prueba documentada en dispositivo identificado.
- measured: benchmark con protocolo y artefactos.
- rejected/archived: descartado o archivado con motivo.

No convertir estrellas, README, cifras sociales o benchmarks de terceros en mediciones LEONES. Registrar SoC, RAM, sistema operativo, runtime/commit, backend, modelo/hash/cuanti­zación, contexto, hilos, duración, TTFT, prefill, decode, energía y temperatura.

## Línea relacionada: Mobile-Home-Servers

- [Mobile-Home-Servers](../Mobile-Home-Servers/README.md): hosting doméstico, Termux/PRoot, Linux móvil, servicios, seguridad y pruebas.

## Integraciones potenciales

- Atlas: identidad, procedencia y licencias.
- NEPENTHES: protocolo de benchmark móvil y observabilidad.
- Router: selección según SoC, RAM y aceleradores.
- REDIL: teléfono como nodo heterogéneo.
- LEONES Lab Agent: inventario y recibos de pruebas con aprobación explícita.

La automatización publica descubrimientos, no aprueba, recomienda, instala, ejecuta ni integra proyectos externos.

## Integración Android nativa — motores de inferencia sin Termux

- [Prospección y selección de runtimes nativos Android (2026-11-26)](integrations/ANDROID-NATIVE-INFERENCE-RUNTIMES-2026-11-26.md): comparación de llama.kt, PocketLLM, AiPaca, llmedge, MNN, MLC-LLM y ExecuTorch; arquitectura propuesta con ROS 2 Android y gates de validación.
- Selección provisional: [tensai-app/llama.kt](https://github.com/tensai-app/llama.kt), biblioteca Kotlin/JNI basada en llama.cpp. Commit observado: `d3c306d60007a714d820cb50c76086bc07aec055`.
- Estado: revisión documental archivada; compatibilidad LFM2-2.6B, build Android, integración con ROS 2 y ejecución en Snapdragon 855 siguen pendientes. No se declara instalación ni validación física.

## Plataforma de referencia — Xiaomi Mi 9T Pro

La campaña del [Xiaomi Mi 9T Pro de 6 GB](../../../hardware/XIAOMI-MI-9T-PRO-6GB.md) tiene documentación específica:

- [Plan de pruebas por gates](devices/XIAOMI-MI-9T-PRO-TEST-PLAN.md)
- [Matriz de runtimes y orden de evaluación](devices/XIAOMI-MI-9T-PRO-RUNTIME-MATRIX.md)
- [Protocolo de benchmark móvil NEPENTHES](devices/XIAOMI-MI-9T-PRO-BENCHMARK-PROTOCOL.md)
- [Primera inferencia LFM2-700M con llama.cpp (2026-11-23)](devices/XIAOMI-MI-9T-PRO-LLAMA-CPP-LFM2-700M-20261123.md)
- [Experimento LFM2-2.6B Q4_K_M con llama.cpp (2026-11-23)](devices/XIAOMI-MI-9T-PRO-LLAMA-CPP-LFM2-2.6B-20261123.md)

El primer camino es Android sin root. La versión de Android, API, ABI, kernel, root y capacidades GPU/DSP siguen UNKNOWN hasta el inventario físico. El espacio libre comunicado (>30 GB) no sustituye la comprobación de espacio efectivo ni de RAM disponible.

La primera prueba física demostró carga y generación CPU con LFM2-700M-Q4_K_M: 120.4 tokens/s de prefill y 40.2 tokens/s de generación en una única ejecución exploratoria. Posteriormente, LFM2-2.6B-Q4_K_M se cargó y generó texto en dos ejecuciones CPU con configuración idéntica: 21.6/22.1 tokens/s de prompt y 11.4/11.3 tokens/s de generación; la repetición terminó con código 0. Ambas campañas siguen siendo exploratorias y no constituyen benchmarks sostenidos NEPENTHES. Véanse los informes enlazados para hashes, parámetros, memoria, sensores y límites. La zona térmica 54 (`pm8150b-wp-therm`) permanece sin identificar.

La campaña no presupone que AIPerf, NVML, Nsight/CUPTI o QNN sean ejecutables en el teléfono. Se preservará la separación entre runner móvil, fuentes de telemetría Android y normalización posterior en NEPENTHES.


## Campaña de dispositivo — Samsung Galaxy A30s

Se ha archivado un expediente para evaluar el Galaxy A30s como plataforma ARM64 secundaria de inferencia compacta y Linux de usuario. No sustituye al Xiaomi Mi 9T Pro de referencia.

- [Expediente Samsung Galaxy A30s (2026-12-16)](devices/SAMSUNG-GALAXY-A30S-RESEARCH-2026-12-16.md)
- [Inventario físico CPU, memoria y Vulkan (2026-12-16)](devices/SAMSUNG-A30S-VULKAN-HARDWARE-INVENTORY-2026-12-16.md)
- [Microbenchmark Vulkan compute Android ARM64](../../../projects/mobile-vulkan-smoke/a30s/README.md) · [workflow de compilación](../../../.github/workflows/a30s-vulkan-compute-smoke.yml)

**Estado:** G0 físico completado y primer gate de ejecución Vulkan compute superado en `SM-A307FN`. Además del inventario, el ejecutable Android ARM64 creó un pipeline en la Mali-G71, despachó 4 workgroups × 64 invocaciones, leyó 256 resultados y verificó `checksum=99712` con `A30S_VULKAN_COMPUTE_SMOKE: PASS`. Evidencia reproducible: [ejecución física Vulkan (2026-12-16)](devices/SAMSUNG-A30S-VULKAN-COMPUTE-PHYSICAL-2026-12-16.md). Esto demuestra compute funcional para el smoke test, no inferencia LLM ni rendimiento útil. Pendientes: microbenchmark de latencia/throughput, medición térmica/energética e inferencia CPU/Vulkan. No se han modificado bootloader, recovery, particiones, kernel, ROM ni firmware.

## Linux nativo para Raphael — kernel 7.3

Se ha abierto una línea de trabajo específica para conseguir un kernel Linux 7.3 funcional y mantenible para el Xiaomi Mi 9T Pro (raphael / Snapdragon 855 / SM8150). La referencia de desarrollo es el port downstream basado en Linux v7.3; su presencia en GitHub no equivale a compatibilidad demostrada.

- [Trazabilidad del port Raphael v7.3](../../../research/mobile-llms-arm/raphael-linux-7.3-source-lineage-2026-12-16.md): commit upstream base, 65 commits adicionales, alcance por subsistema y límites de evidencia.
- [Actualización a Linux estable 7.3.9](../../../research/mobile-llms-arm/raphael-linux-7.3-stable-base-2026-12-16.md): nuevo objetivo de mantenimiento y estrategia de rebase del patch stack Raphael.
- [Conflicto FastRPC y aplazamiento SLPI](../../../research/mobile-llms-arm/raphael-linux-7.3.9-fastrpc-conflict-2026-12-16.md): preservación de Audio PD stable, ADSP habilitado y Sensors PD aplazado.
- [Auditoría Device Tree y bindings v7.3](../../../research/mobile-llms-arm/raphael-linux-7.3-dt-bindings-audit-2026-12-16.md): cobertura upstream/downstream, Goodix GT9886, DTS, USB 2.0 y gates dt-schema.
- [Auditoría de build y procedencia Debian v7.3](../../../research/mobile-llms-arm/raphael-linux-7.3-build-provenance-audit-2026-12-16.md): run histórico, discrepancias de configuración y problemas de reproducibilidad.
- [Reconciliación Kconfig Raphael](../../../research/mobile-llms-arm/raphael-linux-7.3-config-reconciliation-2026-12-16.md): comparación del fragmento de placa y del empaquetador; gate Kconfig PASS en GitHub Actions.
- [Matriz de aceptación Linux 7.3](../../../research/mobile-llms-arm/raphael-linux-7.3-acceptance-matrix-2026-12-16.md): criterios por subsistema y gates hasta hardware verificado.
- [CI de validación DT Raphael v7.3](https://github.com/robertosantosx2/LEONES/pull/407): integrado; DTB y schemas validados con cero errores ni advertencias.
- [Preparación de validación MSI](../../../research/mobile-llms-arm/raphael-linux-7.3-msi-handoff-2026-12-16.md): preflight de solo lectura y límites de seguridad antes de cualquier prueba en el teléfono.

**Estado:** fuente localizada; Linux 7.3.9 es la base estable objetivo. El rebase estable, Kconfig y la validación estricta DT ya pasan en GitHub Actions. El cross-build ARM64 ya pasó en GitHub Actions y publicó `Image.gz`, DTB y módulos; la ejecución #19 está optimizando el manifiesto del artefacto. No se declara kernel arrancado ni funcional en el teléfono. La campaña Android sin root sigue siendo la autoridad y no se autoriza modificar bootloader, recovery, particiones, kernel, ROM ni firmware.


## Expediente consolidado — Xiaomi Mi 9T Pro / raphael (2026-12-17)

- [Ficha de hardware canónica](../../../hardware/XIAOMI-MI-9T-PRO-6GB.md)
- [Expediente de estado Android, bootloader, firmware, respaldo, limpieza y rutas Debian](../../../research/mobile-llms-arm/raphael-device-status-2026-12-17.md)

El expediente actualiza el estado operativo del teléfono sin reemplazar las auditorías históricas ni presentar la preparación del kernel como prueba de arranque físico.


## Plataforma experimental secundaria — Samsung Galaxy S6 Edge+ (SM-G928F)

Se incorpora una campaña separada para el Samsung Galaxy S6 Edge+ comunicado como SM-G928F. No sustituye al Xiaomi Mi 9T Pro como plataforma móvil de referencia.

- [Perfil de hardware](../../../hardware/SAMSUNG-GALAXY-S6-EDGE-PLUS.md)
- [Plan Android, Linux ARM64 y LLM](devices/SAMSUNG-GALAXY-S6-EDGE-PLUS-PLAN.md)

**Estado:** G0 completado: LineageOS 21 / Android 14, ABI `arm64-v8a`, kernel 3.10.108, 8 CPU online, ~3,6 GiB RAM física y Termux/SSH operativos; smoke tests C++/OpenBLAS, Rust y Go correctos. No se ha ejecutado llama.cpp ni inferencia LLM. Exynos 7420, CPU Cortex-A57/A53, Mali-T760 MP8 y 4 GB son especificaciones de plataforma. El port Linux 6.6 localizado es para SM-G9280 y no demuestra compatibilidad con SM-G928F. G1 (runtime CPU e inferencia compacta) sigue pendiente. No se autoriza ninguna nueva modificación destructiva.

## Investigación comparativa adicional — 2026-12-22

- [Auditoría comparativa de runtimes Android: PocketLLM, AiPaca, llama.kt, mLLM y TensorFold Android](integrations/ANDROID-LOCAL-LLM-RUNTIMES-2026-12-22.md). Metadatos de repositorios verificados; compatibilidad a nivel de código y pruebas en dispositivos pendientes. Complementa la revisión nativa del 2026-11-26.
