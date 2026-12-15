# Samsung Galaxy S6 Edge+ — perfil de hardware LEONES

**Identidad comunicada:** Samsung Galaxy S6 Edge+, variante `SM-G928F`.  
**Estado físico comunicado:** el dispositivo funciona correctamente.  
**Android instalado:** UNKNOWN; pendiente de inventario.  
**Línea LEONES:** [Mobile-LLMs-ARM](../docs/subprojects/Mobile-LLMs-ARM/README.md).  
**Campaña:** [plan Android/Linux/LLM](../docs/subprojects/Mobile-LLMs-ARM/devices/SAMSUNG-GALAXY-S6-EDGE-PLUS-PLAN.md).  
**Estado de evidencia:** `SOURCE_VERIFIED` para especificaciones de plataforma documentadas; `DEVICE_UNVERIFIED` para inventario físico y capacidades operativas; `NOT_TESTED` para inferencia local.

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
| Android actual | UNKNOWN | Inventario pendiente |
| API level / ABI / kernel | UNKNOWN | Inventario pendiente |
| Bootloader / root | UNKNOWN | No inspeccionado |
| Estado batería / térmico | UNKNOWN | No medido |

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
