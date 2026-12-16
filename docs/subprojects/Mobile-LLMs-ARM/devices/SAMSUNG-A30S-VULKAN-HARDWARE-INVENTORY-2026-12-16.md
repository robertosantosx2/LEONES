# Samsung Galaxy A30s — inventario físico CPU, memoria y Vulkan

**Fecha:** 2026-12-16  
**Dispositivo:** Samsung Galaxy A30s `SM-A307FN` / `a30s`  
**SoC:** Exynos 7904 / plataforma `universal7904`  
**Clasificación:** `device_observed`; no es benchmark ni prueba de inferencia.

## CPU

Captura ADB:
- `/sys/devices/system/cpu/present`: `0-7`
- `/sys/devices/system/cpu/online`: `0-7`
- `/proc/cpuinfo`: CPU 0–5, implementador ARM `0x41`, part `0xd03` (Cortex-A53); CPU 6–7, implementador ARM `0x41`, part `0xd09` (Cortex-A73).

Topología observada: **6× Cortex-A53 + 2× Cortex-A73**, ocho CPU lógicas online.

## Memoria y ZRAM

| Métrica | Valor observado |
|---|---:|
| MemTotal | 3.813.616 kB (≈3,64 GiB) |
| MemAvailable | 1.662.228 kB (≈1,59 GiB) |
| SwapTotal | 2.097.148 kB (≈2 GiB) |
| SwapFree | 1.056.200 kB (≈1,01 GiB) |
| ZRAM disksize | 2.147.483.648 bytes (2 GiB) |
| ZRAM algoritmo activo | `lz4` |
| ZRAM mm_stat orig_data_size | 1.040.621.568 bytes |
| ZRAM mm_stat compr_data_size | 298.010.865 bytes |

Los valores de memoria son instantáneos y dependen de la carga Android. `/proc/swaps` denegó acceso, pero `/proc/meminfo` expuso SwapTotal/SwapFree. ZRAM no debe sumarse a la RAM física como capacidad equivalente.

## GPU y Vulkan — consulta directa

`cmd gpu vkjson` enumeró el dispositivo físico:
- `deviceName`: `Mali-G71`
- `apiVersion`: `4198531` = Vulkan **1.1.131**
- `driverVersion`: `109051904`
- `vendorID`: `5045`
- `deviceID`: `1621098498`
- `queueFlags`: `7` (Graphics + Compute + Transfer)
- `queueCount`: `2`
- `maxComputeSharedMemorySize`: 32.768 bytes
- `maxComputeWorkGroupInvocations`: 384
- `subgroupSize`: 4
- `memoryHeapCount`: 1
- heap size: `0xe4d81000` bytes (≈3,58 GiB)
- `maxMemoryAllocationSize`: `0xe4d81000` bytes

El heap Vulkan representa memoria del sistema compartida con la GPU; **no es VRAM dedicada ni memoria libre garantizada**. La familia de colas anuncia capacidad compute, pero la enumeración no demuestra ejecución correcta de shaders.

OpenGL ES: `ro.opengles.version=196610` (3.2). La propiedad `ro.hardware.vulkan.version=4198400` corresponde a Vulkan 1.1.0; la consulta específica `vkjson` devuelve la versión más precisa del dispositivo, 1.1.131.

## Límites de la captura

- Las zonas térmicas bajo `/sys/class/thermal/thermal_zone*` no expusieron `type` ni `temp` en la sesión ADB sin root. Esto no demuestra ausencia de sensores.
- No se ha ejecutado todavía un pipeline compute, dispatch de shader, readback ni checksum en la Mali-G71.
- No se ha ejecutado inferencia LLM con backend Vulkan.
- No se ha medido throughput, latencia, energía ni throttling sostenido.

## Siguiente gate experimental

1. Compilar un microbenchmark Android ARM64 que cree instancia/dispositivo Vulkan y seleccione una cola compute.
2. Crear un pipeline compute, despachar un shader determinista sobre un buffer y leer el resultado desde CPU.
3. Verificar checksum y repetir ejecuciones para detectar errores o inestabilidad.
4. Medir tiempos de dispatch y transferencias, manteniendo separados los resultados de latencia GPU y CPU.
5. Solo después, probar un runtime LLM con backend Vulkan y compararlo con CPU usando el mismo modelo, cuantización, prompt y contexto.

No root, desbloqueo, flasheo ni modificación de kernel/firmware forman parte de esta campaña.
