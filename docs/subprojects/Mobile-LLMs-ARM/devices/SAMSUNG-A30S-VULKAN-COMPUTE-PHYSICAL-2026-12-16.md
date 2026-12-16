# Samsung Galaxy A30s — evidencia física de Vulkan compute

**Fecha:** 2026-12-16  
**Dispositivo:** Samsung Galaxy A30s `SM-A307FN` / `a30s`  
**GPU:** ARM Mali-G71  
**Clasificación:** `device_observed` + `compute_execution_reproduced`; no es benchmark de rendimiento ni prueba de inferencia LLM.

## Procedencia del artefacto

- Pull request: [#395](https://github.com/robertosantosx2/LEONES/pull/395)
- Workflow: [A30s Vulkan compute smoke build](https://github.com/robertosantosx2/LEONES/actions/runs/49680847816)
- Run ID: `49680847816`; conclusión CI: `success`.
- Artefacto: `a30s-vulkan-compute-smoke-arm64`.
- Artefacto SHA-256 (archivo publicado por Actions): `89cf2cd31663b89b7de014d6bfa5175580b6b32ec18c1f2c933dfdb600449cde`.
- El workflow compila el ejecutable `arm64-v8a` y el shader SPIR-V; la ejecución descrita abajo se realizó separadamente en el teléfono físico mediante ADB.

## Ejecución física

El artefacto se descargó desde GitHub Actions, se transfirió con `adb push` a `/data/local/tmp/` y se ejecutó directamente, sin instalar una aplicación, sin root y sin modificar el sistema.

Salida íntegra relevante:

```text
device=Mali-G71
apiVersion=1.1.131
queueFamily=0 queueFlags=7
dispatch=4x1x1 localSize=64 elements=256
checksum=99712
A30S_VULKAN_COMPUTE_SMOKE: PASS
```

El shader procesa 256 valores `uint32` con la transformación `out[i] = 3*i + 7`. El programa verifica cada elemento leído de vuelta y el checksum esperado `99712`.

## Qué queda demostrado

- El ejecutable Android ARM64 se inicia correctamente en el A30s.
- La aplicación crea y utiliza un dispositivo/pipeline Vulkan compute sobre la Mali-G71.
- La cola seleccionada es la familia 0, con `queueFlags=7` (graphics, compute y transfer).
- Se envía un dispatch de cuatro workgroups de 64 invocaciones.
- La lectura de vuelta coincide con los resultados esperados y el programa termina con PASS.

## Límites — no extrapolar

Este smoke test no mide throughput, latencia, energía, temperatura ni estabilidad bajo carga sostenida. Tampoco demuestra inferencia LLM, soporte de operaciones matriciales específicas, rendimiento útil de Vulkan para llama.cpp, ni Linux nativo. El heap Vulkan observado es memoria de sistema compartida, no VRAM dedicada.

## Siguiente gate

Diseñar un microbenchmark Vulkan repetible con tamaños de buffer y cargas crecientes, medir por separado coste de envío/dispatch/lectura y throughput efectivo, repetir para detectar variación térmica y guardar logs/CSV. Después evaluar un backend LLM Vulkan sólo si existe soporte real para Mali-G71 y una comparación CPU controlada.

No se realizaron cambios de root, bootloader, recovery, particiones, kernel, ROM ni firmware.
