# Xiaomi Mi 9T Pro — matriz de aceptación Linux 7.3

**Fecha:** 2026-12-16  
**Objetivo:** kernel Linux 7.3 funcional, estable, reproducible y mantenible para `raphael` / SM8150.  
**Estado general:** `SOURCE_FOUND / CI_AND_RUNTIME_GATES_OPEN`.

Este documento define criterios verificables; no convierte la presencia de nodos, opciones Kconfig, firmware o código en una declaración de funcionalidad.

## 1. Estados de evidencia

- `SOURCE_PRESENT`: existe código, binding, DTS, Kconfig o firmware referenciado.
- `STATIC_REVIEWED`: se inspeccionó la coherencia de las fuentes.
- `CI_VALIDATED`: un workflow reproducible pasó sobre un SHA fijado.
- `BUILD_VERIFIED`: kernel, DTB, módulos y paquetes se generaron con toolchain identificado.
- `BOOT_VERIFIED`: se observó arranque con consola/logs y commit identificados.
- `HARDWARE_VERIFIED`: el componente operó en el teléfono con evidencia primaria.
- `ACCEPTED`: cumple los criterios de estabilidad, seguridad y mantenimiento acordados.

Un estado no implica automáticamente el siguiente.

## 2. Matriz de subsistemas

| Subsistema | Evidencia en la rama Raphael v7.3 | Gate pendiente |
|---|---|---|
| Identidad/DT | DTS `xiaomi,raphael` / `qcom,sm8150` | `dtbs_check`, memoria y compatibles |
| UFS | UFS habilitado; `qcom,no-runtime-pm`; dos regiones y clocks descritos | validar schema, probe, lectura/escritura y suspensión |
| Pantalla | MDSS/DSI y panel Samsung EA8076 | schema, secuencia de alimentación, framebuffer/DRM y brillo |
| Táctil | Goodix GT9886 + driver GTx8 + binding | schema, IRQ/reset/rails, input events, gestos y resume |
| GPU | Adreno 640/GMU, OPP y ZAP firmware | firmware, GPUCC, render node, Mesa/Freedreno y prueba real |
| Wi-Fi | WCN3990 habilitado, rails/calibración y ath10k SNOC | firmware, asociación, transferencia y reconexión |
| Bluetooth | WCN3990 BT por UART | firmware, HCI, audio/perfiles y reconexión |
| Módem | MPSS/firmware declarado | registro, datos, llamadas/SMS por SKU y operador; no asumir soporte |
| Audio | ADSP, WCD934X, SM8150 machine y TFA9874 | firmware/calibración, altavoz, auriculares, micrófonos y routing |
| Carga/batería | PM8150B charger/fuel gauge, SMB1390, tablas | corriente con signo correcto, PD/QC, límites térmicos y seguridad |
| USB-C | Type-C dual-role y DWC3 High-Speed | role swap, OTG, gadget/host; el árbol activo limita a USB 2.0 |
| Vibración/flash | haptics PM8150B y flash LED | activación, control y consumo |
| Sensores | SLPI/ADSP y FastRPC con cambios específicos | enumeración, calibración, sensores y suspensión |
| Cámara | no elevar a soportada por la mera presencia del SoC | pipeline completo, ISP, sensores, firmware y userspace |
| Suspensión/energía | nodos de energía y runtime-PM modificados | suspend/resume, idle, consumo, temperatura y estabilidad |

## 3. Prioridad de validación

### P0 — Bloqueantes de arranque y almacenamiento
- memoria/reserved-memory y mapa entregado por UEFI;
- consola UART y secuencia de arranque;
- UFS, PHY, ICE, clocks, resets y runtime-PM;
- reguladores RPMh y comportamiento de no-readback;
- integridad de initramfs, módulos y firmware.

### P1 — Interfaz básica
- panel EA8076, DSI, backlight y reset;
- Goodix GT9886, IRQ, rails y calibración;
- USB-C, role switch y gadget SSH;
- audio básico y control de volumen.

### P2 — Conectividad y aceleradores
- Wi-Fi/BT y firmware;
- modem/MPSS y IPA;
- Adreno 640/GMU, GPUCC y Mesa/Freedreno;
- DSP, FastRPC y sensores.

### P3 — Uso móvil sostenido
- suspensión/resume, wake sources y consumo idle;
- batería/carga/temperatura;
- cámara y periféricos;
- estabilidad térmica durante cargas prolongadas.

## 4. Gates GitHub antes de MSI

1. Fijar el commit upstream v7.3 y el HEAD Raphael exacto.
2. Revisar los 65 commits adicionales por subsistema.
3. Reconciliar `raphael.config` con `sm8150-xiaomi-raphael.config`, especialmente EA8076/TFA9874/ADSP.
4. Añadir CI para validar YAML, compilar el DTB Raphael y ejecutar `dt_binding_check`/`dtbs_check`.
5. Ejecutar una compilación cruzada reproducible en GitHub Actions y archivar `.config`, DTB, Image, módulos, toolchain y SHA-256.
6. Verificar que la build no depende de ramas móviles ni descargas sin hash.
7. Revisar licencias y redistribución de firmware/artefactos antes de publicar paquetes.

Solo después de estas gates se necesita el MSI para pruebas que dependan del entorno de destino o para contrastar rendimiento/consumo con el hardware de referencia. Un runner GitHub no puede certificar el comportamiento del teléfono.

## 5. Límite del dispositivo

La campaña vigente del Xiaomi sigue siendo Android sin root y no autoriza cambios de bootloader, recovery, particiones, kernel, ROM ni firmware. Este objetivo de desarrollo no constituye autorización de flasheo o arranque físico. Cualquier prueba en el teléfono requiere una decisión separada, copia de seguridad verificada y ruta de recuperación probada.

## 6. Definición de terminado

El objetivo solo se considerará alcanzado cuando:
- CI reproducible compile el SHA fijado y valide el DTS;
- UFS, pantalla, táctil, USB-C, audio, conectividad y energía hayan pasado sus pruebas correspondientes;
- no haya regresiones de suspensión, temperatura o estabilidad;
- las limitaciones conocidas (incluida USB 2.0 High-Speed) estén documentadas;
- el árbol sea actualizable desde upstream con parches pequeños, trazables y mantenibles;
- las pruebas y artefactos puedan repetirse desde un checkpoint limpio.

Hasta entonces el estado permanece `SOURCE_FOUND / CI_AND_RUNTIME_GATES_OPEN`.
