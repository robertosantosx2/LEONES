# Xiaomi Mi 9T Pro — matriz de aceptación Linux 7.3.9

**Fecha:** 2026-12-16  
**Objetivo:** kernel Linux estable 7.3.9 funcional, reproducible y mantenible para `raphael` / SM8150.  
**Base estable:** `v7.3.9` — `d88db0afbbce4f1e9d73fcd16ec4ed872b6a5bc5`.  
**Fuente Raphael:** `8611da353242a435dacb39444c8d5912eac1d27b`, 65 commits downstream sobre el ancestro v7.3.  
**Estado general:** `STABLE_REBASE_CI_IN_PROGRESS / ADSP_ENABLED_IN_DTS / SLPI_DEFERRED`.

Este documento define criterios verificables; no convierte la presencia de nodos, opciones Kconfig, firmware o código en una declaración de funcionalidad.

## 1. Estados de evidencia

- `SOURCE_PRESENT`: existe código, binding, DTS, Kconfig o firmware referenciado.
- `STATIC_REVIEWED`: se inspeccionó la coherencia de las fuentes.
- `CI_VALIDATED`: un workflow reproducible pasó sobre un SHA fijado.
- `BUILD_VERIFIED`: kernel, DTB y módulos se generaron con toolchain identificado.
- `BOOT_VERIFIED`: se observó arranque con consola/logs y commit identificados.
- `HARDWARE_VERIFIED`: el componente operó en el teléfono con evidencia primaria.
- `ACCEPTED`: cumple los criterios de estabilidad, seguridad y mantenimiento acordados.

Un estado no implica automáticamente el siguiente.

## 2. Integración estable y alcance

La rama downstream Raphael parte de Linux v7.3 y añade 65 commits. La base mantenida debe ser v7.3.9, no v7.3.0. El rebase CI excluye explícitamente los commits `31ca223` y `440c036`, que introducen una implementación de heap FastRPC para SLPI Sensors PD incompatible con el ciclo de vida de heap ADSP Audio PD en stable.

La integración conserva el ADSP:
- `remoteproc_adsp` habilitado con firmware `qcom/sm8150/Xiaomi/raphael/adsp.mbn`;
- `remoteproc_slpi` deshabilitado;
- región `fastrpc_mem` no reservada mientras Sensors PD esté aplazado;
- campos y devolución del heap ADSP de la implementación stable preservados.

Detalle: [conflicto FastRPC y decisión de aplazar SLPI](raphael-linux-7.3.9-fastrpc-conflict-2026-12-16.md).

## 3. Matriz de subsistemas

| Subsistema | Evidencia actual | Gate pendiente |
|---|---|---|
| Identidad/DT | DTS `xiaomi,raphael` / `qcom,sm8150`; ADSP habilitado en DTS | DTB, bindings, memoria y compatibles |
| UFS | UFS habilitado; `qcom,no-runtime-pm`; dos regiones y clocks descritos | validar schema, probe, lectura/escritura y suspensión |
| Pantalla | MDSS/DSI y panel Samsung EA8076 | schema, alimentación, DRM, brillo y resume |
| Táctil | Goodix GT9886 + driver GTx8 + binding | schema, IRQ/reset/rails, input events, gestos y resume |
| GPU | Adreno 640/GMU, OPP y ZAP firmware | firmware, GPUCC, render node, Mesa/Freedreno y prueba real |
| Wi-Fi | WCN3990 habilitado, rails/calibración y ath10k SNOC | firmware, asociación, transferencia y reconexión |
| Bluetooth | WCN3990 BT por UART | firmware, HCI, audio/perfiles y reconexión |
| Módem | MPSS/firmware declarado | registro, datos, llamadas/SMS por SKU y operador; no asumir soporte |
| Audio/ADSP | ADSP habilitado, WCD934X, SM8150 machine y TFA9874; FastRPC stable preservado | firmware/calibración, altavoz, auriculares, micrófonos, routing y ciclo de vida Audio PD |
| SLPI/Sensors PD | deshabilitado intencionalmente en el baseline estable | portar heap Sensors PD sobre FastRPC stable, reinicio SLPI, SCM y enumeración de sensores |
| Carga/batería | PM8150B charger/fuel gauge, SMB1390, tablas | corriente con signo correcto, PD/QC, límites térmicos y seguridad |
| USB-C | Type-C dual-role y DWC3 High-Speed | role swap, OTG, gadget/host; el árbol activo limita a USB 2.0 |
| Vibración/flash | haptics PM8150B y flash LED | activación, control y consumo |
| Cámara | no elevar a soportada por la mera presencia del SoC | pipeline completo, ISP, sensores, firmware y userspace |
| Suspensión/energía | nodos de energía y runtime-PM modificados | suspend/resume, idle, consumo, temperatura y estabilidad |

## 4. Prioridad de validación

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
- ADSP/audio básico y control de volumen.

### P2 — Conectividad y aceleradores
- Wi-Fi/BT y firmware;
- modem/MPSS y IPA;
- Adreno 640/GMU, GPUCC y Mesa/Freedreno;
- Audio PD y FastRPC estable;
- SLPI/Sensors PD queda aplazado hasta una implementación compatible con v7.3.9.

### P3 — Uso móvil sostenido
- suspensión/resume, wake sources y consumo idle;
- batería/carga/temperatura;
- cámara y periféricos;
- estabilidad térmica durante cargas prolongadas.

## 5. Gates GitHub antes de MSI

1. Fijar el tag estable v7.3.9 y su SHA exacto.
2. Fijar el HEAD Raphael y su ancestro v7.3.
3. Rebasar el patch stack; excluir los dos commits SLPI/FastRPC incompatibles y resolver explícitamente el bloque DTS ADSP.
4. Compilar el DTB Raphael y validar los schemas relevantes con dtschema.
5. Generar configuración desde `defconfig` + `sm8150-xiaomi-raphael.config`; no usar el fragmento de empaquetado `raphael.config` que desactiva ADSP.
6. Comprobar display, audio, Goodix, remoteproc, FastRPC, UFS, Wi-Fi y DWC3 en el `.config` final.
7. Compilar Image.gz, DTB y módulos en GitHub Actions y archivar SHA, toolchain, configuración y checksums.
8. Revisar licencias y redistribución de firmware/artefactos antes de publicar paquetes.

PRs de CI:
- [#390 — rebase estable y validación DT](https://github.com/robertosantosx2/LEONES/pull/390)
- [#392 — rebase estable y cross-build ARM64](https://github.com/robertosantosx2/LEONES/pull/392)

Solo después de estas gates se necesita el MSI para pruebas que dependan del entorno de destino o para contrastar rendimiento/consumo con el hardware de referencia. Un runner GitHub no puede certificar el comportamiento del teléfono.

## 6. Límite del dispositivo

La campaña vigente del Xiaomi sigue siendo Android sin root y no autoriza cambios de bootloader, recovery, particiones, kernel, ROM ni firmware. Este objetivo de desarrollo no constituye autorización de flasheo o arranque físico. Cualquier prueba en el teléfono requiere una decisión separada, copia de seguridad verificada y ruta de recuperación probada.

## 7. Definición de terminado

El objetivo solo se considerará alcanzado cuando:
- CI reproducible compile el SHA integrado y valide el DTS;
- UFS, pantalla, táctil, USB-C, audio/ADSP, conectividad y energía hayan pasado sus pruebas correspondientes;
- SLPI/Sensors PD esté integrado en una serie FastRPC compatible y haya pasado pruebas de reinicio y asignación de memoria;
- no haya regresiones de suspensión, temperatura o estabilidad;
- las limitaciones conocidas (incluida USB 2.0 High-Speed) estén documentadas;
- el árbol sea actualizable desde upstream con parches pequeños, trazables y mantenibles;
- las pruebas y artefactos puedan repetirse desde un checkpoint limpio.

Hasta entonces el estado permanece `STABLE_REBASE_CI_IN_PROGRESS / SLPI_DEFERRED`.


## GitHub CI status — 2026-12-16

- **Kconfig reconciliation:** PASS in GitHub Actions run #5. The Raphael-specific fragment resolves the EA8076 panel, TFA9874 amplifier and Goodix GTX8 symbols as expected.
- **Device Tree compilation:** PASS on the pinned Linux v7.3.9 rebase.
- **Binding schema build:** PASS for the selected binding set.
- **Strict DTB validation:** first run reported eight errors in PM8150B SPMI child-binding dispatch. The standard status-property correction is merged in #405; parent-schema routing is under rerun in #407. This gate is not yet accepted.
- **ARM64 kernel cross-build:** running in #392; no successful build artifact is claimed until the job and artifact upload complete.
- **Physical boot and hardware operation:** NOT TESTED. The phone remains untouched; no bootloader, recovery, partition, kernel, ROM or firmware changes are authorized by this research workflow.


## GitHub gates completed — 2026-12-16

- Stable base: Linux v7.3.9, commit `d88db0afbbce4f1e9d73fcd16ec4ed872b6a5bc5`.
- Raphael source: `8611da353242a435dacb39444c8d5912eac1d27b`; 63 commits rebased; ADSP enabled and SLPI deferred.
- Rebased kernel tree from the strict DT workflow: `25495348177aaf6fe5c21f0a012b937193773f3e`.
- Raphael DTB compilation: PASS.
- Selected `dt_binding_check` targets: PASS.
- Strict `dt-validate -c --json-output`: PASS, zero errors and zero warnings.
- Kconfig reconciliation: PASS; EA8076=y, TFA9874=m, Goodix GTX8=m.
- ARM64 kernel/Image.gz, Raphael DTB and modules: first cross-build PASS with artifact published; a final optimized-artifact run using the merged DT integration script is in progress in PR #392.

The remaining gate is device-specific: verify the exact phone identity, boot-image header/ramdisk layout and partition map from the MSI using read-only ADB/Fastboot queries. No bootloader unlock, flashing, partition writes or physical boot is authorized by this workflow.
