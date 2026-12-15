# Raphael Linux 7.2 — informe de inspección offline del kernel y paquetes

**Fecha:** 2026-12-15  
**Campaña:** LEONES Mobile-LLMs-ARM / LNX-R1  
**Dispositivo objetivo:** Xiaomi Mi 9T Pro / `raphael` / SM8150  
**Estado:** `ARTIFACTS_HASH_VERIFIED / STATIC_PACKAGE_AUDIT_PARTIAL`  
**Límite:** no se ha instalado ningún paquete, ejecutado ningún script de mantenimiento, montado ni arrancado el rootfs, ni modificado el teléfono.

## 1. Verificación local de artefactos

Los cinco artefactos Debian Server 7.2 Trixie y sus paquetes kernel asociados se descargaron al directorio aislado del MSI:

`$HOME/research/raphael-linux-lnx-r1`

La comprobación local `sha256sum` devolvió `OK` para cada uno:

| Artefacto | Tamaño | SHA-256 |
|---|---:|---|
| Debian Server 7.2 rootfs | 458,670,091 B | `5ef250ada76f7c133370bf2d3c180e5e1cac40d48e67c3b1c7f35ae80489f1c5` |
| linux-image 7.2 | 24,691,314 B | `e864b459f5cedc23e754b53cbd815243e8fbcf987751995bdbb3e14d520e6de6` |
| linux-headers 7.2 | 9,503,818 B | `89f8562f637e95b557cf822ccca2f7d16f75884c1d30e2c2cbb1343e59f0ddd2` |
| firmware 7.2 | 58,677,230 B | `54e4886099c5d0a2b3fe8e93808817f6c2c9a4436ba7ebc324cc8502f1fa5b4f` |
| ALSA 7.2 | 1,804 B | `f3d4ca05d01a7358f29b6c496d1520e647470ca8772588bcfabaf073ac3093da` |

`7z t rootfs-debian-server-7.2-trixie.7z` terminó con `Everything is Ok`. El archivo contiene un único `rootfs.img` de 3,221,225,472 bytes (3 GiB). Esta prueba valida la integridad estructural del archivo comprimido, no la seguridad ni la funcionalidad del sistema de archivos contenido.

## 2. Metadatos de paquetes

Los cuatro DEB son paquetes ARM64:

- `linux-image-7.2.0-sm8150-gbcea8a2fbf62`, versión `7.2.0-gbcea8a2fbf62-1`.
- `linux-headers-7.2.0-sm8150-gbcea8a2fbf62`, misma versión.
- `firmware-xiaomi-raphael`, versión `1.0`.
- `alsa-xiaomi-raphael`, versión `1.0`, dependencia `alsa-ucm-conf`.

El paquete de imagen incluye kernel, configuración, System.map, DTB y módulos. El DTB empaquetado es:

`/usr/lib/linux-image-7.2.0-sm8150-gbcea8a2fbf62/qcom/sm8150-xiaomi-raphael.dtb`

Tamaño observado: 108,440 bytes.

El paquete de firmware contiene, entre otros, `qcom/sm8150/Xiaomi/raphael/a640_zap.mbn`, firmware ADSP/CDSP/modem/IPA y ficheros de WCN3990. Esto demuestra que los blobs están incluidos en el paquete, no que cada subsistema funcione en el teléfono.

### Trazabilidad del mantenedor

El campo Maintainer del paquete kernel identifica `root` y una dirección de correo de un runner interno Azure. No identifica de forma útil a una persona u organización mantenedora. Es una limitación de trazabilidad/procedencia que debe conservarse en la evaluación; por sí sola no demuestra comportamiento malicioso.

## 3. Scripts de mantenimiento Debian

Se extrajeron y leyeron los scripts de control del paquete kernel mediante `dpkg-deb --control`; no se ejecutaron. Los scripts observados son wrappers Debian genéricos que usan `set -e`, exportan parámetros de mantenimiento y delegan en hooks mediante `run-parts` bajo `/etc/kernel` y `/usr/share/kernel`.

No se observaron en esos scripts comandos explícitos de flasheo, particionado o escritura directa a dispositivos. Aun así, los hooks del sistema de destino pueden tener efectos; por ello no se instalaron los DEB ni se ejecutaron scripts. Esta observación se limita al paquete de imagen inspeccionado.

## 4. Configuración de kernel por subsistema

### GPU y pantalla

La configuración incluye `CONFIG_DRM=y`, `CONFIG_DRM_MSM=y`, MIPI-DSI, DPU, MDSS y los componentes MSM correspondientes. DRM/MSM está integrado en el kernel (`=y`), por lo que no se debe interpretar la ausencia de un `msm.ko` como ausencia del controlador.

El firmware incluye `a640_zap.mbn`. La configuración y el blob son señales positivas de soporte previsto para Adreno, pero no prueban que Mesa/Freedreno, GMU, clocks, power domains, render node ni Vulkan/OpenGL estén operativos.

### Audio

Se habilitan como módulos ALSA/ASoC y los componentes Qualcomm SM8150/QDSP6, junto con codecs WCD934X/WCD937X/WCD939X y WSA. El paquete ALSA contiene UCM específica Raphael (`Raphael/HiFi.conf` y referencia `sm8150_raphael`). Es una base de integración coherente; falta validar DT, firmware DSP, routing, altavoz, micrófonos y auriculares.

### Wi-Fi y Bluetooth

La configuración incluye `cfg80211`, `mac80211`, `ath10k` (incluyendo SDIO/SNOC), WCN36XX y Bluetooth HCI USB/UART con QCA. El paquete firmware contiene ficheros WCN3990. No se ha probado el bus físico, secuencia de alimentación, carga del firmware ni conectividad.

### USB

La configuración habilita USB ConfigFS con funciones ACM, NCM, ECM, RNDIS, EEM, mass storage y HID; CDC-NCM y CDC-Ethernet están como módulos. `CONFIG_USB_G_NCM` no está habilitado, pero esto no invalida el camino ConfigFS. Sigue pendiente demostrar UDC, PHY, role switching y la configuración userspace. No asumir USB 3.x: la propuesta DTS upstream consultada describe Type-C role switching en High-Speed.

### Táctil y retroiluminación

El kernel contiene módulos Goodix (incluyendo Berlin y GTX8), `CONFIG_INPUT_TOUCHSCREEN` y soporte de backlight Qualcomm WLED. La correspondencia del controlador con el panel táctil físico y su protocolo exacto no se ha demostrado.

## 5. Correlación con la propuesta DTS upstream para Raphael

La propuesta upstream titulada “arm64: dts: qcom: sm8150: Add support for Xiaomi Redmi K20 Pro” identifica el dispositivo como `xiaomi,raphael` / `qcom,sm8150` y describe:

- GPU Adreno 640 con GMU habilitado y firmware `qcom/sm8150/xiaomi/raphael/a640_zap.mbn`.
- Pantalla Samsung AMOLED `samsung,ams639rq08` conectada por DSI.
- Comentario de controlador táctil Goodix GT9886 en I²C19.
- USB Type-C con role switching High-Speed.

Fuente: https://lkml.iu.edu/hypermail/linux/kernel/2510.2/08987.html

La coincidencia del nombre del DTB del paquete, firmware Adreno y configuración DRM/DSI con esa propuesta refuerza que el conjunto está preparado específicamente para Raphael. Sin embargo, todavía no se ha descompilado el DTB del DEB ni comparado su contenido con el parche upstream. Tampoco se ha probado que el parche esté integrado exactamente en el kernel distribuido. La propuesta DTS es una referencia técnica, no evidencia de funcionamiento del binario.

## 6. Extracción y validación de formato del DTB

El DTB se extrajo directamente del archivo de sistema del DEB mediante `dpkg-deb --fsys-tarfile | tar -xOf`, sin instalar el paquete.

- Ruta local: `inspection/sm8150-xiaomi-raphael.dtb`
- Tamaño: 108,440 bytes.
- SHA-256 local: `ecb34b114ed942cb951ea69ae6a52dc4dc92b1468ecb2376ddc47c7b11c27565`
- `file` identifica el artefacto como: Device Tree Blob, version 17, size 108440, boot CPU 0, string block 4968 bytes y structure block 103416 bytes.
- No se encuentran en PATH `dtc`, `fdtdump`, `fdtget` ni `fdtput`.
- `dpkg -l device-tree-compiler` no muestra el paquete instalado.

La identificación por `file` confirma que el blob tiene una cabecera reconocible de DTB/FDT versión 17 y tamaños internos coherentes con el tamaño total. **No equivale a validar semánticamente el árbol ni sus nodos.** El DTB aún no se ha descompilado.

Antes de instalar herramientas, el siguiente paso será consultar `apt-cache policy device-tree-compiler` y el espacio disponible. Si el paquete procede de los repositorios Ubuntu configurados y el impacto es pequeño, se podrá instalar únicamente el decodificador en el MSI. No se instalará nada en el teléfono ni dentro del rootfs Debian.

## 7. Evaluación y próximos pasos

**Conclusión:** el conjunto Debian Server/kernel/firmware 7.2 ha pasado la verificación de hashes y una inspección estática inicial razonablemente positiva. El DTB extraído está identificado como FDT versión 17, pero sus nodos aún no se han inspeccionado. Es un candidato válido para continuar la auditoría offline, no para instalación ni arranque físico.

Siguientes tareas documentales/offline:

1. Consultar procedencia/candidato del paquete `device-tree-compiler` y espacio libre local.
2. Decodificar el DTB sin ejecutar su contenido.
3. Inspeccionar nodos `gpu`, `gmu`, `mdss`, DSI/panel, Goodix, USB controller/PHY/role-switch y clocks/power domains.
4. Revisar aliases/dependencias de los módulos Goodix y controladores relevantes.
5. Comparar el DTB descompilado con la propuesta upstream, distinguiendo coincidencias de diferencias.
6. Añadir los resultados al dossier y mantener los estados de compatibilidad/funcionalidad como no demostrados.

No extraer todavía el rootfs de 3 GiB ni ejecutar chroot, scripts, hooks o binarios. No desbloquear bootloader, no escribir particiones y no arrancar el teléfono. El plan vigente Android sin root continúa siendo la autoridad.

## 8. Referencias

- PR LEONES: https://github.com/robertosantosx2/LEONES/pull/384
- Manifiesto de artefactos: https://github.com/robertosantosx2/LEONES/blob/research/raphael-linux-uefi-audit-20261215/research/mobile-llms-arm/raphael-linux-artifact-manifest-2026-12-15.md
- Kernel upstream DTS proposal: https://lkml.iu.edu/hypermail/linux/kernel/2510.2/08987.html
- Debian 7.2 release assets: https://github.com/GengWei1997/linux-xiaomi-raphael-uefi/releases/tag/kernel-v7.2
