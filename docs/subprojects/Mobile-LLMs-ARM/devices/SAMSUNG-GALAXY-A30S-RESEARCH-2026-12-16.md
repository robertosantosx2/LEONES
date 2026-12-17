# Samsung Galaxy A30s — expediente de investigación móvil (2026-12-16)

**Proyecto padre:** [Mobile-LLMs-ARM](../README.md)  
**Estado:** G0 de identificación física y smoke test Vulkan compute completados; G1-G6 continúan parcialmente pendientes.  
**Clasificación de evidencia:** inventario `device_observed`; ejecución Vulkan compute básica `compute_execution_reproduced`; inferencia LLM, rendimiento y Linux nativo aún no demostrados.

## 1. Objetivo y alcance

Evaluar el Samsung Galaxy A30s como plataforma secundaria de experimentación para inferencia LLM compacta y Linux de usuario en ARM64. Las líneas cubiertas son:

- Android sin root: Termux, NDK/JNI y runtimes nativos.
- Debian ARM64 en espacio de usuario mediante PRoot, sin sustituir el kernel Android.
- Inferencia CPU con llama.cpp y modelos GGUF pequeños/cuanti­zados.
- Caracterización de memoria, almacenamiento, temperatura, consumo y throttling.
- GPU Mali/Vulkan: smoke test compute físico completado; microbenchmark e inferencia backend Vulkan pendientes. Viabilidad de Linux nativo se evalúa por separado.
- Posible nodo edge de REDIL, únicamente si las pruebas de red, estabilidad y seguridad lo justifican.

El A30s se considera un candidato adicional; **no sustituye** al Xiaomi Mi 9T Pro, que sigue siendo la plataforma móvil de referencia de LEONES.

## 2. Identidad y hardware: inventario observado

La unidad conectada por ADB se identifica como Samsung Galaxy A30s `SM-A307FN`, dispositivo `a30s`, producto `a30seea`. Las propiedades siguientes proceden de una captura ADB en el MSI Ubuntu; describen el estado observado y no deben confundirse con benchmarks.

| Campo | Valor observado | Evidencia / matiz |
|---|---|---|
| Modelo | Samsung Galaxy A30s `SM-A307FN` | `ro.product.model` |
| Device / product | `a30s` / `a30seea` | `getprop` |
| SoC | Exynos 7904 | `ro.hardware=exynos7904`; plataforma `universal7904` |
| ABI | `arm64-v8a` | ARM64 confirmado |
| Android | 11 / API 30 | Captura de `getprop` |
| Parche de seguridad | 2023-08-01 | Captura de `getprop` |
| Kernel | Linux `4.4.177-22825772` | `aarch64`; build observado |
| Memoria | `MemTotal=3813616 kB` (≈3,64 GiB) | MemAvailable ≈1,53 GiB en esa captura; variable |
| CPU | 6× Cortex-A53 (`part 0xd03`, CPU 0–5) + 2× Cortex-A73 (`part 0xd09`, CPU 6–7) | `/proc/cpuinfo`; 8/8 CPU presentes y en línea |
| GPU | ARM Mali-G71 | `dumpsys SurfaceFlinger` |
| API gráfica | OpenGL ES 3.2; driver string `v1.r26p0-01eac0` | No demuestra Vulkan ni backend LLM GPU |
| Almacenamiento | `/data`: filesystem 109G, 68G disponibles (39% usado) | `df -h /data`; no equivale necesariamente a capacidad comercial total |
| ADB | `device` | Conexión USB y autorización operativas durante captura |

### Evidencia de captura y límites

- `adb devices -l` identificó `model:SM_A307FN`, `device:a30s`, `product:a30seea`.
- `ro.hardware=exynos7904`, `ro.board.platform=universal7904`, ABI `arm64-v8a`.
- Android 11, API 30, parche `2023-08-01`.
- Kernel `4.4.177-22825772`, compilado para `aarch64`.
- `/proc/meminfo` informó `MemTotal: 3813616 kB` y `MemAvailable: 1602972 kB` en el instante de captura. La memoria disponible cambia con la carga Android.
- La captura completa de `/proc/cpuinfo` identificó CPU 0–5 como `CPU part: 0xd03` (Cortex-A53) y CPU 6–7 como `CPU part: 0xd09` (Cortex-A73). `/sys/devices/system/cpu/present` y `online` reportaron `0-7`. El atributo `cluster_id` no estuvo disponible en sysfs, pero los identificadores ARM de CPU permiten distinguir los dos grupos.
- SurfaceFlinger reportó `ARM, Mali-G71` y OpenGL ES 3.2. `pm list features` anuncia `android.hardware.vulkan.compute`, `android.hardware.vulkan.level=1` y `android.hardware.vulkan.version=4198400` (Vulkan 1.1). La ejecución física de compute se validó posteriormente; véase el informe enlazado en la sección 9.
- `df -h /data` reportó un filesystem de 109G con 68G disponibles.

- Topología observada: ocho CPU online; seis Cortex-A53 y dos Cortex-A73. No se debe deducir el orden de rendimiento sólo del número de CPU sin pruebas de afinidad/benchmark.
- zRAM: dispositivo `/sys/block/zram0`, tamaño configurado 2,147,483,648 bytes (2 GiB); algoritmo activo `lz4` (también disponibles `lzo` y `deflate`). La captura de `mm_stat` informó 994,717,696 bytes originales, 281,216,567 bytes comprimidos y 329,388,032 bytes de memoria ocupada por zRAM. Son contadores instantáneos, no RAM adicional ni benchmark.
- `/proc/swaps` devolvió `Permission denied`; no se infiere ausencia de swap. Los cinco directorios `thermal_zone0..4` existen, pero lectura de `type` y `temp` fue denegada; no se publican temperaturas.
- Android anuncia Vulkan compute, nivel 1 y versión 4198400 (Vulkan 1.1). Esta declaración de plataforma no sustituye la evidencia de ejecución física compute ni demuestra inferencia LLM por GPU.
No se incorporó el número de serie ADB ni otros identificadores únicos en este expediente público. El inventario completo permanece local en `~/a30s-hardware-inventory.txt`.

## 3. Rutas de software evaluadas

### A. Android + Termux

Ruta inicial preferida: conservar Android y utilizar Termux para herramientas ARM64, Python, Git, compiladores y pruebas de runtime. Permite obtener una primera línea base con el menor riesgo de modificación del dispositivo.

### B. Debian ARM64 mediante PRoot

PRoot-Distro puede proporcionar un userspace Debian ARM64 dentro de Termux. Esto **no instala un kernel Debian**, no arranca una VM Linux independiente y no concede automáticamente acceso a GPU, dispositivos ni funciones privilegiadas. Las limitaciones de Android y del kernel anfitrión permanecen.

### C. Aplicación Android nativa / JNI

Comparar la ruta Termux con una app nativa basada en NDK/JNI. Candidatos documentales del proyecto Mobile-LLMs-ARM incluyen llama.cpp, llama.kt, MNN, MLC-LLM y ExecuTorch. La disponibilidad de un runtime no implica compatibilidad ni aceleración en el A30s.

### D. Linux nativo / postmarketOS

No se ha localizado una imagen Debian/postmarketOS lista y verificada para esta unidad. Un port nativo exigiría comprobar boot chain, desbloqueo, kernel, device tree, firmware, pantalla, táctil, almacenamiento, USB, Wi-Fi y energía. No se considera una ruta de instalación disponible.

Los repositorios de ROM o kernel de terceros son pistas de investigación, no prueba de soporte Linux mainline ni de compatibilidad de esta unidad.

## 4. Hipótesis de inferencia LLM

Primera hipótesis: inferencia CPU ARM64 con modelos compactos GGUF y contexto pequeño. Los candidatos deben seleccionarse después de conocer la RAM efectiva y el espacio disponible.

| Candidato de evaluación | Propósito | Estado |
|---|---|---|
| SmolLM2 135M cuantizado | Smoke test y latencia mínima | No ejecutado |
| Qwen2.5 0.5B cuantizado | Baseline compacto | No ejecutado |
| Qwen3 0.6B cuantizado | Comparación de familia/modelo | No ejecutado |
| TinyLlama 1.1B cuantizado | Límite superior exploratorio | No ejecutado |
| Modelos de 1.5B o mayores | Estudiar presión de memoria | No recomendar hasta medir RAM |

No se publican estimaciones de tokens/s ni garantías de que un modelo quepa. La memoria disponible, el tamaño real de pesos, el KV cache, el contexto, Android y los procesos residentes determinan la viabilidad. Los modelos de varios miles de millones de parámetros no son objetivo inicial.

## 5. Protocolo de validación LEONES

1. **G0 — Identidad:** completado para modelo, SoC, ABI, Android/API, parche, kernel, RAM, topología CPU, ZRAM, GPU/Vulkan y almacenamiento visible.
2. **G1 — Entorno:** Termux y Debian PRoot; registrar versiones, arquitectura y límites de permisos.
3. **G2 — Runtime:** compilar/instalar llama.cpp ARM64; registrar commit, flags y backend.
4. **G3 — Smoke test:** modelo pequeño, contexto limitado, prompt fijo y generación reproducible.
5. **G4 — Medición:** TTFT, prefill, decode, RAM pico, temperatura, duración, throttling, consumo si existe fuente fiable y estabilidad.
6. **G5 — Aceleración:** smoke test Vulkan compute físico PASS; siguiente paso microbenchmark de latencia/throughput. Después, evaluar un backend LLM Vulkan y compararlo con CPU.
7. **G6 — Linux nativo:** estudio de portabilidad separado; no flashear como parte de esta campaña inicial.

Cada ejecución debe registrar dispositivo/código de modelo, sistema, runtime y commit, modelo/hash/cuanti­zación, contexto, hilos, comando, duración, logs y condiciones térmicas. Una ejecución exploratoria no se etiquetará como benchmark sostenido NEPENTHES.

## 6. Relación con LEONES

- **Mobile-LLMs-ARM:** expediente de dispositivo y matriz Android/Linux ARM.
- **NEPENTHES:** protocolo común de medición móvil, cuando exista una campaña reproducible.
- **Atlas:** identidad y procedencia del dispositivo, runtime y modelos.
- **Router:** futuro perfil hardware-aware, sólo con compatibilidad y mediciones suficientes.
- **REDIL:** candidato a nodo edge; no asumir que la inferencia distribuida será eficiente.
- **Xiaomi Mi 9T Pro:** conservar como referencia móvil existente; no mezclar sus resultados con los del A30s.

## 7. Seguridad y límites

- No desbloquear bootloader, rootear, flashear recovery, ROM, kernel ni firmware durante G0-G5.
- No asumir que USB debugging equivale a root ni que PRoot equivale a Linux nativo.
- No atribuir aceleración GPU/NPU sin evidencia de backend ejecutado.
- No mezclar especificaciones comerciales, estimaciones de encaje y mediciones LEONES.
- No incorporar repositorios externos como dependencias sin revisión de licencia, procedencia, mantenimiento y seguridad.

## 8. Fuentes primarias y referencias

- [Samsung Exynos 7904](https://semiconductor.samsung.com/processor/mobile-processor/exynos-7904/) — referencia del SoC.
- [Termux](https://termux.dev/) y [Termux app](https://github.com/termux/termux-app) — entorno Android.
- [PRoot-Distro](https://github.com/termux/proot-distro) — userspace Linux sin kernel independiente.
- [Debian ARM64](https://www.debian.org/ports/arm64/) — arquitectura de distribución.
- [llama.cpp](https://github.com/ggml-org/llama.cpp) — runtime candidato.
- [Android Debug Bridge](https://developer.android.com/tools/adb) — inventario y depuración.
- [Expediente Mobile-LLMs-ARM](../README.md) — marco de investigación y criterios de evidencia.

## 9. Estado y siguiente gate

**Estado actual:** G0 completado mediante ADB en `SM-A307FN`; topología CPU, zRAM/swap y Vulkan inventariados. El smoke test físico de compute Vulkan también ha terminado en PASS: pipeline creado, dispatch de 256 elementos, readback correcto y checksum `99712`. Evidencia: [SAMSUNG-A30S-VULKAN-COMPUTE-PHYSICAL-2026-12-16.md](SAMSUNG-A30S-VULKAN-COMPUTE-PHYSICAL-2026-12-16.md).  
**Siguiente gate:** microbenchmark Vulkan de latencia/throughput y caracterización térmica/energética; después, runtime LLM CPU y evaluación separada de backend Vulkan.  
**No demostrado:** Debian/PRoot instalado, inferencia LLM, rendimiento sostenido, eficiencia energética, utilidad de Vulkan para inferencia y Linux nativo.

La campaña sólo avanzará de `pending_review` a `reproduced` o `measured` con evidencias identificables del dispositivo y artefactos reproducibles.

## 10. Investigación de Debian nativo y cadena de arranque (2026-12-17)

### 10.1 Estado observado del bootloader y Verified Boot

Nueva captura ADB del dispositivo conectado:

| Propiedad | Valor observado | Interpretación |
|---|---|---|
| `ro.boot.flash.locked` | `1` | El estado de flasheo reportado por Android es bloqueado |
| `ro.boot.vbmeta.device_state` | `locked` | VBMeta informa estado bloqueado |
| `ro.boot.verifiedbootstate` | `green` | Verified Boot informa estado green en esta sesión |
| `ro.oem_unlock_supported` | `1` | El firmware declara soporte para la capacidad de desbloqueo OEM; no demuestra que el desbloqueo esté habilitado ni que se haya realizado |
| `ro.boot.bootloader` | `A307FNXXS4CWH1` | Identificador de bootloader observado |
| `ro.treble.enabled` | `true` | Treble habilitado |
| `ro.build.ab_update` | vacío | No se obtuvo valor; no inferir slots A/B |
| `ro.boot.slot_suffix` | vacío | No se obtuvo sufijo de slot |
| `ro.product.first_api_level` | `28` | Nivel API inicial reportado |

La salida `fastboot reboot` sólo reinició el dispositivo desde el modo Fastboot observado; no demuestra que el bootloader esté desbloqueado ni que Fastboot sea el mecanismo de flasheo soportado por Samsung para este modelo.

### 10.2 Mapa de particiones observado

La ruta `/dev/block/by-name` y la ruta de plataforma equivalente expusieron el mismo mapa. Particiones relevantes:

| Nombre | Nodo observado |
|---|---|
| `boot` | `/dev/block/mmcblk0p15` |
| `recovery` | `/dev/block/mmcblk0p16` |
| `dtb` | `/dev/block/mmcblk0p17` |
| `dtbo` | `/dev/block/mmcblk0p18` |
| `vbmeta` | `/dev/block/mmcblk0p22` |
| `system` | `/dev/block/mmcblk0p25` |
| `vendor` | `/dev/block/mmcblk0p26` |
| `userdata` | `/dev/block/mmcblk0p32` |

También aparecen particiones sensibles como `efs`, `sec_efs`, `radio`, `cpefs` y `persistent`. Sus contenidos no se han leído ni modificado. El mapa por sí solo no constituye una guía de escritura ni confirma el formato de imagen aceptado por el bootloader.

### 10.3 Evaluación de flasheo Debian

- No se ha identificado una imagen Debian/postmarketOS arrancable, mantenida y verificada para el modelo exacto `SM-A307FN / a30s`.
- Treble habilitado no implica compatibilidad con GSI Linux ni proporciona un kernel Linux mainline.
- Una ROM Android, un recovery TWRP o un kernel Android de terceros no equivalen a un port Linux nativo.
- Un port nativo requiere, como mínimo, estudiar la cadena de arranque Samsung, desbloqueo efectivo, kernel y configuración, Device Tree/DTBO, firmware y drivers para almacenamiento, pantalla/táctil, USB, conectividad, audio y gestión térmica/energética.
- No se ha demostrado que el modo Fastboot permita escribir particiones en esta unidad. No se debe trasladar un procedimiento Fastboot genérico de otros fabricantes a Samsung.
- El desbloqueo del bootloader puede borrar datos y alterar de forma irreversible indicadores de seguridad/garantía como Knox; las consecuencias exactas deben verificarse para la variante y firmware antes de cualquier acción.

### 10.4 Decisión de seguridad y rutas

**No flashear en el estado actual.** No ejecutar `fastboot flash`, Odin, Heimdall, `dd` sobre bloques, ni escribir `boot`, `recovery`, `dtb`, `dtbo`, `vbmeta`, `system` o `vendor` sin una imagen específica validada, procedimiento de recuperación probado y respaldo verificable.

Rutas diferenciadas:

1. **Debian userspace conservando Android:** Termux + PRoot-Distro ARM64. No requiere desbloqueo ni sustituye el kernel Android; es la ruta práctica de experimentación inmediata.
2. **Debian nativo:** proyecto de port específico `a30s/SM-A307FN`. Mantenerlo en fase de investigación hasta demostrar boot chain, soporte de hardware y recuperación segura.
3. **Arranque separado manteniendo Android:** posibilidad no demostrada; no asumir que exista particionado, arranque alternativo o mecanismo de chainload compatible.

### 10.5 Evidencia y límites de esta actualización

- Captura ADB completa aportada en la sesión del 2026-12-17; se archivaron los valores de propiedades y el mapa de particiones, sin incorporar el número de serie ADB.
- Archivo de transcripción original: `Texto pegado.txt` (material de sesión; no contiene una imagen de firmware ni una prueba de desbloqueo).
- No se ha desbloqueado el bootloader, obtenido root, instalado recovery, modificado particiones, ni flasheado kernel/ROM/firmware.
- No se ha instalado Debian PRoot ni ejecutado una distribución Linux en el dispositivo durante esta fase.

**Estado actualizado:** G0 de hardware y Vulkan compute permanece completado según la evidencia previa; G1-G6 siguen pendientes según sus criterios. El estudio de Linux nativo queda clasificado como `research_only / not_flashable_yet`, no como soporte disponible.