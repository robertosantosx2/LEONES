# Xiaomi Mi 9T Pro — handoff de validación MSI para Linux 7.3.9

**Dispositivo objetivo:** Xiaomi Mi 9T Pro / Redmi K20 Pro, codename `raphael`, Qualcomm SM8150 / Snapdragon 855.  
**Estado:** `GITHUB_KERNEL_BUILD_PASS / MSI_READ_ONLY_PREFLIGHT_NEXT / OPTIMIZED_ARTIFACT_REFRESH_NON_BLOCKING`.

## 1. Qué queda demostrado en GitHub

- Base estable: Linux v7.3.9, SHA `d88db0afbbce4f1e9d73fcd16ec4ed872b6a5bc5`.
- Fuente Raphael fijada: `8611da353242a435dacb39444c8d5912eac1d27b`.
- Rebase: 63 commits conservados; ADSP habilitado y SLPI/Sensors PD aplazado por el conflicto de propiedad del remote heap FastRPC.
- DTB Raphael compilado.
- Bindings seleccionados validados.
- `dt-validate -c --json-output`: cero errores y cero advertencias.
- Kconfig: EA8076=y, TFA9874=m, Goodix GTX8=m.
- Cross-build ARM64: PASS en run #18. Artefacto [raphael-linux-v7.3.9-arm64-cross-build](https://github.com/robertosantosx2/LEONES/actions/runs/49679956531/artifacts/16946828638), 866,196,299 bytes; digest ZIP SHA-256 `39b83f3b0537457b66ea53a77f2f0cdc6f8f50c2c5c664f0550c9d41bb070723`.
- Rebase del build run #18: SHA `4826b4641febc76a0381afd935bae1f98d3a8fcd`, 63 commits sobre la base estable.
- SHA-256 `Image.gz`: `839504688e0268b31d48e0a95b92546b9111c6fbe555a0f68effd7791210abbc`.
- SHA-256 DTB Raphael: `ac7a0bf3e461c121b154580a7f80ab6cd4e5af531cc4e73e7074da0cfedd67a0`.
- SHA-256 `System.map`: `636d450d813ff1fdd0dc83090ddaa4eea084882b4995748c0174440202975201`.
- SHA-256 `modules.tar.gz`: `077c26af0be14d35f3c3a1e93f3de34e5d42fdb01371313617af24d8f9280b08`.
- La repetición #19, ya con el script de integración fusionado y manifiesto de artefacto optimizado, sigue en curso en GitHub Actions; no bloquea el preflight MSI de solo lectura.

Estos resultados prueban integración de fuentes, Device Tree y compilación cruzada. **No prueban arranque ni funcionamiento físico en el teléfono.**

## 2. Próxima tarea en el MSI: inventario de solo lectura

Antes de preparar una imagen arrancable, hay que identificar la unidad real, la versión Android actual, el slot activo, la versión del formato boot image y la disposición de particiones. Con el teléfono conectado por USB, ejecutar únicamente consultas de lectura:

```bash
adb devices -l
adb shell getprop ro.product.device
adb shell getprop ro.product.model
adb shell getprop ro.build.version.release
adb shell getprop ro.build.fingerprint
adb shell getprop ro.boot.slot_suffix
adb shell getprop ro.boot.verifiedbootstate
adb shell uname -a
adb shell cat /proc/cmdline
adb shell cat /proc/partitions
adb shell ls -l /dev/block/by-name
```

Si el dispositivo entra voluntariamente en fastboot, consultar solo variables no destructivas:

```bash
fastboot devices
fastboot getvar product
fastboot getvar current-slot
fastboot getvar unlocked
fastboot getvar secure
```

No publicar números de serie, IMEI, identificadores únicos ni datos personales de la salida.

## 3. Qué debe resolverse antes de cualquier arranque

1. Confirmar que el dispositivo responde como `raphael` y registrar el SKU/región.
2. Determinar el header version de boot image, presencia y versión de `vendor_boot`, `dtbo`, ramdisk y disposición A/B.
3. Identificar de forma inequívoca qué DTB espera el boot chain y cómo se empaqueta.
4. Verificar una copia de seguridad recuperable de las imágenes originales y un procedimiento de restauración.
5. Comprobar que la imagen resultante incluye los módulos correspondientes al mismo `KERNELRELEASE`.

El artefacto publicado contiene kernel, DTB y módulos; no debe confundirse con una imagen Android `boot.img` ya empaquetada y lista para arrancar. La ejecución #19 puede publicar un paquete más pequeño, pero el run #18 ya demuestra la compilación cruzada.

## 4. Límites de seguridad

Este handoff no autoriza cambios en el teléfono. No ejecutar:

- `fastboot flash`, `fastboot erase`, `fastboot format` ni `fastboot set_active`.
- `fastboot flashing unlock` ni comandos de desbloqueo.
- Escrituras en boot, vendor_boot, dtbo, vbmeta, recovery o particiones de datos.
- Instalación de kernel, ROM o firmware.

Una prueba temporal de arranque solo se considerará después de verificar el empaquetado, la ruta de recuperación y recibir autorización explícita. No se presupone que `fastboot boot` esté soportado ni que el kernel pueda arrancar sin el ramdisk y los componentes correctos.

## 5. Matriz de pruebas físicas posterior

Una vez autorizado y preparado el arranque, comprobar con evidencia primaria: consola/arranque, UFS, pantalla y brillo, Goodix GT9886, USB-C/carga, Wi-Fi, Bluetooth, audio/ADSP, módem, sensores, GPU, suspensión/reanudación, temperatura y estabilidad sostenida.

SLPI/Sensors PD permanece aplazado y no debe declararse funcional en esta primera línea base.
