# Samsung Galaxy S6 Edge+ — perfil de hardware LEONES

**Identidad comunicada:** Samsung Galaxy S6 Edge+, variante `SM-G928F`.  
**Estado físico comunicado:** el dispositivo funciona correctamente.  
**Android instalado:** LineageOS 21 (Android 14), build `lineage-21.0-20261124-UNOFFICIAL-zenlte`; instalación y uso de Termux/SSH confirmados.  
**Línea LEONES:** [Mobile-LLMs-ARM](../docs/subprojects/Mobile-LLMs-ARM/README.md).  
**Campaña:** [plan Android/Linux/LLM](../docs/subprojects/Mobile-LLMs-ARM/devices/SAMSUNG-GALAXY-S6-EDGE-PLUS-PLAN.md).  
**Estado de evidencia:** `DISCOVERED` para inventario real; `REPRODUCED` para pruebas mínimas de compilación C++/OpenBLAS, Rust y Go; `NOT_TESTED` para inferencia LLM.

## Identidad y especificaciones

| Campo | Valor | Procedencia / estado |
|---|---|---|
| Dispositivo | Samsung Galaxy S6 Edge+ | Comunicado por el usuario |
| Variante | `SM-G928F` | Comunicado por el usuario |
| Codename | `zenlte` | Repositorio comunitario de dispositivo; confirmar en el teléfono |
| SoC | Samsung Exynos 7420 | Especificación de la variante SM-G928F |
| CPU | 4× Cortex-A57 + 4× Cortex-A53 | Especificación de plataforma |
| ISA | ARMv8-A / AArch64 | Especificación de plataforma; ABI real pendiente |
| GPU | ARM Mali-T760 MP8 | Especificación de plataforma |
| RAM nominal | 4 GB | Especificación de variante |
| Pantalla | 5,7 pulgadas, 2560×1440 | Especificación de variante |
| Almacenamiento comercial | 32/64 GB según configuración | Variante comercial; capacidad exacta pendiente |
| microSD | No | Especificación de variante |
| Batería de diseño | 3000 mAh | Especificación comercial; salud actual desconocida |
| Android anterior | Android 7.0, build `NRD90M.G928FXXU5CVG1` | Leído por ADB antes de instalar LineageOS |
| Android actual | LineageOS 21 (Android 14), build `lineage-21.0-20261124-UNOFFICIAL-zenlte` | Instalación TWRP completada; primer arranque operativo confirmado por uso posterior de Termux/SSH |
| ABI / kernel actual | `arm64-v8a`; kernel Android `3.10.108-gace2d408f5a8` | Termux, lectura directa |
| Bootloader antes de instalar ROM | OEM Unlock ON; `ro.boot.flash.locked=0`; FRP OFF; Samsung Official; Knox 0x0 | Download Mode / ADB antes del flasheo |\n| Root | KernelSU integrado en la ROM; estado de root efectivo no verificado | Notas de la build; no se ha documentado concesión de root |
| Batería en validación Termux | 100 %, GOOD, 4233 mV, 27,6 °C, USB, FULL | `termux-battery-status`; lectura puntual |

La ficha de dispositivo de la comunidad Exynos 7420 identifica SM-G928F, SM-G928I y SM-G928C, Exynos 7420, Mali-T760 MP8 y 4 GB RAM: https://github.com/samsungexynos7420/android_device_samsung_zenlte. Una ficha de especificaciones del operador Samsung también documenta Exynos 7420, Android 5.1.1 de lanzamiento y 4 GB RAM: https://s7d2.scene7.com/is/content/SamsungUS/pim/migration/doc/sm-g928tzdetmb_HHP-CARRIERAGNOSTIC-GALS6EDGE-BRO-NOV15I_1.pdf.

## Propósito en LEONES

Plataforma secundaria de investigación para estudiar inferencia LLM compacta en ARM64 antiguo, Android sin root, Linux móvil y portabilidad de kernels SIMD. Complementa —no reemplaza— al Xiaomi Mi 9T Pro establecido como plataforma móvil de referencia de Mobile-LLMs-ARM.

La campaña separa cuatro rutas:

1. Android existente + Termux + runtime CPU.
2. APK Android propia + JNI/NDK + runtime nativo.
3. Linux ARM64 / Debian como investigación de portabilidad y soporte de hardware.
4. Cliente móvil que delega inferencia a un servidor LEONES, como ruta funcional alternativa si la inferencia local resulta demasiado limitada.

## Capacidades previstas y límites

- CPU ARMv8-A con NEON: candidato natural para inferencia CPU ARM64; las características visibles deben capturarse en el dispositivo.
- 4 GB RAM nominales: no equivalen a 4 GB disponibles para pesos, KV cache y runtime. Medir memoria real antes de seleccionar modelos.
- Mali-T760 MP8: hardware gráfico identificado por especificación; no asumir OpenCL, Vulkan compute ni aceleración de llama.cpp.
- Sin NPU dedicada identificada para esta generación.
- No atribuir a este SM-G928F los resultados de Linux del SM-G9280. Son variantes distintas aunque compartan la familia Exynos 7420.

## Evidencia Linux relacionada

El repositorio https://github.com/xtb123456789/zenlte-linux6 documenta un port Linux 6.6 + Ubuntu 24.04 ARM64 para **SM-G9280**, con trabajo de pantalla, IOMMU/SYSMMU, touch y Panfrost/Mali-T760. El propio proyecto indica que mainline no soporta el dispositivo out of the box y que contiene cambios específicos.

Clasificación LEONES:
- `SOURCE_VERIFIED`: existe un proyecto comunitario Linux 6.6 para SM-G9280.
- `NOT_TRANSFERABLE_AS_PROOF`: no demuestra arranque ni compatibilidad en SM-G928F.
- `PENDING_DEVICE_VALIDATION`: no se ha probado kernel Linux, Debian, GPU ni periféricos en el teléfono de esta campaña.

El proyecto comunitario Samsung Exynos 7420 mantiene árboles Android/LineageOS para la familia, incluido S6 Edge+: https://github.com/samsungexynos7420. Esto no equivale a una distribución Debian ni a soporte Linux mainline completo.

## Seguridad y restricciones

- La primera campaña es de inventario y software en espacio de usuario, sin root.
- No desbloquear bootloader, flashear recovery, kernel, ROM o firmware, modificar particiones ni borrar datos.
- No instalar imágenes preparadas para SM-G9280 u otras variantes en SM-G928F.
- No recopilar IMEI, número de serie, MAC, cuentas ni identificadores personales.
- No instalar APK, ROM o binarios de fuentes no verificadas.
- Cualquier experimento que requiera root, desbloqueo o escritura en particiones necesita una decisión humana explícita y una evaluación de recuperación/riesgo independiente.

## Inventario pendiente

Recopilar, preferentemente por ADB y después Termux si la versión Android lo permite:

- `ro.product.model`, `ro.product.device`, `ro.build.fingerprint`, fabricante y producto;
- versión Android, API level, ABI primaria/secundarias y kernel;
- `/proc/cpuinfo`, topología CPU y características ARM visibles;
- RAM total/disponible, zRAM/swap y almacenamiento libre;
- GPU/driver y APIs realmente enumeradas por el sistema;
- versión de Termux y disponibilidad de compilador/NDK/runtime;
- batería, temperaturas y thermal throttling en reposo y bajo carga controlada.

Redactar identificadores únicos antes de archivar las salidas.

## Criterios de estado

| Estado | Significado |
|---|---|
| `DECLARED` | Dato comunicado por el usuario |
| `SOURCE_VERIFIED` | Dato de plataforma respaldado por fuente primaria/comunitaria identificada |
| `DISCOVERED` | Dato leído del dispositivo, aún sin prueba funcional |
| `COMPATIBLE` | Runtime y modelo compatibles según evidencia concreta |
| `REPRODUCED` | Inferencia funcional repetida en el SM-G928F identificado |
| `MEASURED` | Benchmark con protocolo, versiones, configuración y artefactos |
| `ACCEPTED` | Gate revisada y aceptada según criterios LEONES |

No declarar modelos, runtimes, aceleradores ni distribuciones como compatibles hasta disponer de evidencia en el SM-G928F. No convertir estimaciones ni resultados de otros Exynos 7420 en medidas de este dispositivo.


## Inventario real y estado tras instalación — 2026-12-16

### Identidad confirmada

- Modelo: `SM-G928F`; producto `zenltexx`; dispositivo/codename `zenlte`.
- ID ADB observado durante inventario: `[REDACTED_DEVICE_ID]` (identificador operativo; no reproducir en informes públicos ni usar como clave de identificación externa).
- SoC: Samsung Exynos 7420 (`samsungexynos7420`).
- Arquitectura Android: `arm64-v8a`.
- CPU: 8 núcleos online (`0-7`), clústeres Cortex-A53 y Cortex-A57; NEON/ASIMD, AES, PMULL, SHA1, SHA2 y CRC32 visibles.
- RAM: `3770972 kB` total (~3,6 GiB). Muestra de memoria disponible durante validación: ~866 MiB; swap ~2 GiB, casi libre.
- Almacenamiento de datos: partición de 25 GB, ~13 GB usados y ~12 GB libres en la última medición.
- Kernel Android observado desde Termux: `3.10.108-gace2d408f5a8`.
- Temperaturas térmicas expuestas: zonas observadas entre ~27,6 y 36 °C en una muestra; no se atribuyen a componentes concretos porque no se validó el mapeo de zonas.

### ROM instalada

- LineageOS 21 / Android 14, build `lineage-21.0-20261124-UNOFFICIAL-zenlte.zip`.
- Proyecto de distribución: https://github.com/fakemanoan/LineageOS-Releases
- Release/tag: `A14-24112026`; commit comunicado: `de13f62`; fecha de build indicada: 25 Nov 2026.
- SHA-256 del ZIP verificado antes de instalación: `720b124c7fa3a17a267649fe15c74f9ddb92787727a2429227cb398690054369`.
- Tamaño: 887,338,495 bytes.
- Instalación desde TWRP 3.7.0-9.0-3-fakeman para `zenlte`: TWRP reportó `Instalar Zip — Éxito` y `script succeeded; result was [1.000000]`.
- Primer arranque/uso: el usuario confirmó reinicio y posteriormente instaló/ejecutó Termux, Termux:API y SSH. Clasificación: ROM instalada y entorno de usuario operativo.
- GApps: no instaladas; mantener sistema ligero.
- Notas de la build: KernelSU integrado; SELinux permissive; VoLTE/Wi-Fi calling no disponibles; MindTheGapps Legacy opcional. Root efectivo y estado Knox posterior al flasheo no verificados. El flasheo de binarios custom puede disparar Knox 0x1; no afirmar que haya ocurrido sin lectura posterior.

### Recovery, copias y recuperación

- TWRP: `3.7.0-9.0-3-fakeman_zenlte`; recovery TAR SHA-256 `e4ce6fac156712a37c3088f4e6e8d01fdf6fd44f152ef6c6d4621893bb2213d2`; recovery.img SHA-256 `0723828d48da19f52a0dfbd24d46910814288ed6be0e3a9d3a40d6a0f696ccd0`.
- Backup TWRP anterior a ROM: Boot, System, Data (sin almacenamiento interno) y EFS. Copia local verificada: 9/9 hashes SHA-256 OK; manifiesto `TWRP-BACKUPS-SHA256SUMS.txt`, SHA-256 `e3a49e54f5904f296ae80139abe37380acaf5b86141207aff186a23ba855a76b`.
- Copia del almacenamiento compartido anterior a ROM: 46 archivos, 110,720,316 bytes; manifiesto `SHA256SUMS.txt`; verificación SHA-256 OK.
- CPEFS se respaldó por separado en modo solo lectura; ambos archivos copiados y sus SHA-256 verificados. El archivo `.nv_core.bak.md5` contiene un digest que no coincide con el MD5 calculado del backup; la discrepancia ya existía en origen. Preservar sin modificar.
- Firmware stock Spain PHE correspondiente al firmware previo: PDA `G928FXXU5CVG1`, CSC `G928FPHE5CVH1`, Android 7.0, binary 5. ZIP descargado y validado (MD5 del proveedor y `unzip -t`); SHA-256 local `9dd9bc34b3fb1059e729c83bd1a057eb0d3bbef1bf0e03901f3bfeb1deea76af`.
- Copias contienen datos sensibles; permisos locales restringidos. No publicar archivos ni identificadores.

### Termux: entorno ARM64 de desarrollo

- F-Droid instalado; Termux `0.118.3`, Termux:API app `0.54.1`; paquete CLI `termux-api` `0.60.1`.
- Acceso SSH desde la LAN al servicio Termux en puerto `8022`; dirección observada del teléfono `[REDACTED_LOCAL_IP]` (puede cambiar por DHCP; no tratar como identidad persistente).
- Herramientas instaladas desde repositorio oficial Termux main: Git 2.56.1, Git LFS 3.8.1, Clang/LLVM 21.1.8, CMake 4.5.1, Ninja 1.13.2, Make 4.4.1, Python 3.14.10, Rust 1.100.1, Go 1.27.5, Node.js 24.24.0/npm 12.2.3, Perl 5.44, Ruby 4.0.10, OpenSSH 10.6p2, rsync 3.5.2, aria2, curl, wget, jq, tmux, htop, binutils, patchelf y utilidades de archivo.
- Bibliotecas numéricas: `blas-openblas` / `libopenblas` 0.3.34, FFTW 3.3.11, libjpeg-turbo 3.2.1, libwebp 1.6.0 y libpng 1.6.59.
- Herramientas Android en Termux: `android-tools` 37.0.1 (ADB y fastboot); además dnsutils 9.20.32, iproute2 7.3.0 y traceroute 2.1.6.
- Compilador Clang target: `aarch64-unknown-linux-android24`.
- Validaciones ejecutadas:
  - C++ + CBLAS/OpenBLAS compiló y ejecutó; producto escalar de prueba = `32.0`.
  - Rust `cargo build --release -j1`: correcto.
  - Go `go build` ARM64: correcto.
  - `pkg-config` reconoce `openblas`, `blas`, `lapack`, `cblas` y `lapacke`.
  - `ldd` no instalado; no es bloqueo, ya que el binario enlazó y ejecutó.
- Diagnóstico de recursos: 8 CPU online; ~3,6 GiB RAM física; ~866 MiB MemAvailable en la muestra posterior a validación; swap ~2 GiB; almacenamiento de usuario ~12 GB libre. Batería 100 %, GOOD, ~27,6 °C durante la última validación.
- Clasificación: `DISCOVERED` para inventario leído; `REPRODUCED` para las tres pruebas de compilación/ejecución pequeñas (C++/BLAS, Rust, Go). Esto no constituye aún validación de llama.cpp ni inferencia LLM.

### Estado de la campaña y siguientes gates

- Instalación de LineageOS 21: completada.
- Termux + SSH: operativo.
- Toolchain ARM64: instalada y validada para proyectos mínimos C++, Rust y Go.
- OpenBLAS/CBLAS: validado funcionalmente.
- llama.cpp: pendiente; el usuario ha pospuesto expresamente su clonación/compilación.
- Descarga de GGUF, inferencia, rendimiento tokens/s, consumo RAM, estabilidad térmica sostenida y throttling: `NOT_TESTED`.
- Linux nativo/Debian, kernel alternativo, GPU compute y aceleración Mali: `NOT_TESTED`.
- No iniciar nuevas descargas/builds ni experimentos de inferencia hasta reanudar la campaña.

### Seguridad y desviaciones del plan inicial

La campaña ya no está en la fase exclusivamente no destructiva descrita en la ficha original: el usuario autorizó explícitamente flashear TWRP e instalar LineageOS 21, incluyendo los wipes necesarios para esa instalación limpia. La operación se realizó y hay backups previos verificados. No se interpreta esa autorización histórica como permiso abierto para nuevos wipes, flasheos, unlocks o modificaciones. Cualquier nueva operación destructiva requiere autorización explícita específica.
