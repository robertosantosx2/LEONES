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

### Disponibilidad del decodificador en el host MSI

La consulta local de APT devuelve un candidato desde el repositorio oficial configurado `http://archive.ubuntu.com/ubuntu`, suite `resolute/main`:

- Paquete: `device-tree-compiler`
- Versión candidata: `1.7.2-2ubuntu1`
- Tamaño descargado declarado: 227,316 bytes.
- Installed-Size declarado: 423 KiB.
- Dependencias declaradas: `libc6 (>= 2.38)`, `libfdt1 (>= 1.7.2)`, `libyaml-0-2`.
- Espacio disponible en `/`: 55 GiB (937 GiB total, 94% usado).

La consulta no instala el paquete. Antes de instalar, se debe revisar el plan de APT y las dependencias que realmente añadiría. La instalación propuesta es exclusivamente en el host Ubuntu MSI, no en el rootfs Debian y mucho menos en el teléfono.

## 7. Evaluación y próximos pasos

**Conclusión:** el conjunto Debian Server/kernel/firmware 7.2 ha pasado la verificación de hashes y una inspección estática inicial razonablemente positiva. El DTB extraído está identificado como FDT versión 17, pero sus nodos aún no se han inspeccionado. Es un candidato válido para continuar la auditoría offline, no para instalación ni arranque físico.

Siguientes tareas documentales/offline:

1. Revisar el plan de APT para `device-tree-compiler` en el MSI, sin aceptar cambios automáticamente.
2. Instalar únicamente el decodificador en el host si APT no propone cambios inesperados.
3. Decodificar el DTB sin ejecutar su contenido.
4. Inspeccionar nodos `gpu`, `gmu`, `mdss`, DSI/panel, Goodix, USB controller/PHY/role-switch y clocks/power domains.
5. Comparar el DTB descompilado con la propuesta upstream, distinguiendo coincidencias de diferencias.
6. Añadir los resultados al dossier y mantener los estados de compatibilidad/funcionalidad como no demostrados.

No extraer todavía el rootfs de 3 GiB ni ejecutar chroot, scripts, hooks o binarios. No desbloquear bootloader, no escribir particiones y no arrancar el teléfono. El plan vigente Android sin root continúa siendo la autoridad.

## 8. Referencias

- PR LEONES: https://github.com/robertosantosx2/LEONES/pull/384
- Manifiesto de artefactos: https://github.com/robertosantosx2/LEONES/blob/research/raphael-linux-uefi-audit-20261215/research/mobile-llms-arm/raphael-linux-artifact-manifest-2026-12-15.md
- Kernel upstream DTS proposal: https://lkml.iu.edu/hypermail/linux/kernel/2510.2/08987.html
- Debian 7.2 release assets: https://github.com/GengWei1997/linux-xiaomi-raphael-uefi/releases/tag/kernel-v7.2


## 9. Actualización: descompilación del DTB completada

Esta sección supersede las afirmaciones anteriores de las secciones 6 y 7 que indicaban que el DTB aún no se había descompilado o que device-tree-compiler no estaba instalado. Se conserva el historial anterior para trazabilidad.

### Herramienta instalada en el host

Se instaló exclusivamente en el MSI Ubuntu el paquete oficial de Ubuntu Resolute: device-tree-compiler versión 1.7.2-2ubuntu1. Descarga: 227 kB. Espacio adicional informado por APT: 433 kB. APT instaló un único paquete nuevo; no actualizó ni eliminó otros paquetes en esta operación.

### Resultado de descompilación

Se ejecutó dtc -I dtb -O dts sobre el DTB extraído del DEB, sin instalar el kernel. La descompilación terminó correctamente y produjo inspection/sm8150-xiaomi-raphael.dts, con 6,423 líneas.

`dtc` emitió advertencias estructurales, entre ellas: discrepancia de unit-address en /soc@0/ipa@1e00000; #address-cells/#size-cells innecesarios en algunos nodos; direcciones unitarias duplicadas en descripciones I2C/SPI/serial bajo GeniQUP; y graph child address en el conector Type-C. Se registran como deuda de validación. No se ha realizado validación completa con dt-validate contra bindings YAML ni determinado si cada advertencia es heredada, inocua o indicativa de un defecto.

### Nodos y compatibles observados directamente

- Raíz: compatible = xiaomi,raphael y qcom,sm8150.
- Táctil: compatible = goodix,gt9886.
- GPU: nodo gpu@2c00000, referencia a GMU y firmware qcom/sm8150/Xiaomi/raphael/a640_zap.mbn.
- GMU: compatible qcom,adreno-gmu-640.1 y qcom,adreno-gmu.
- Display: qcom,sm8150-mdss, controladores DSI y panel samsung,ams639rq08.
- Wi-Fi: compatible qcom,wcn3990-wifi.
- USB: controladores Qualcomm, PHY USB 2.0 y USB 3.x declarados, y nodos con usb-role-switch.

La búsqueda de texto que detectó estas declaraciones no es una auditoría completa de propiedades, phandles, clocks, resets, regulators, power domains, pinctrl, interrupciones ni estados status. La presencia de USB3 PHY en el SoC/árbol no prueba que SuperSpeed esté habilitado en el conector Raphael; la propuesta upstream citada describe Type-C role switching High-Speed.

### Interpretación

El DTS confirma que el DTB empaquetado contiene descripciones explícitas y específicas de Raphael para Goodix GT9886, Adreno 640/GMU, panel Samsung AMS639RQ08, WCN3990 y USB role switching. Esto eleva la evidencia desde coincidencia de nombres/configuración a inspección directa del árbol distribuido.

No demuestra que el kernel arranque, que los controladores enlacen, que firmware/GMU inicialicen, que la pantalla o táctil funcionen, que Wi-Fi/USB operen correctamente ni que exista aceleración gráfica Vulkan/OpenGL. Tampoco se ha comparado aún el DTS completo con el parche upstream ni validado contra los bindings del kernel.

### Límites de seguridad y estado

- No se instaló ningún DEB Raphael.
- No se montó ni ejecutó el rootfs.
- No se ejecutó ningún script de mantenimiento del paquete.
- No se escribió en el teléfono ni se modificó bootloader, recovery, particiones, kernel, ROM o firmware.
- Estado actualizado: ARTIFACTS_HASH_VERIFIED / STATIC_PACKAGE_AND_DTB_AUDIT_PARTIAL.
- Siguiente trabajo recomendado: extraer bloques DTS completos de GPU/GMU, panel/DSI, Goodix, Wi-Fi y USB con sus propiedades; revisar clocks/regulators/power domains y estados; luego comparar con la propuesta upstream y validar bindings. Mantener el trabajo offline y no arrancar el dispositivo.

## 10. Actualización: revisión enfocada de nodos y limitación USB

Esta sección complementa y supersede, cuando corresponda, las conclusiones preliminares de las secciones 4, 5 y 9. Se inspeccionaron fragmentos del DTS descompilado; no se ha completado aún la resolución de todos los phandles ni la validación contra bindings.

### Goodix GT9886

El controlador I2C padre aparece habilitado (`status = "okay"`). El nodo `goodix@5d` declara `compatible = "goodix,gt9886"`, dirección `0x5d`, AVDD/VDDIO, interrupción extendida, GPIO de reset y dimensiones 0x438 × 0x924 (1080 × 2340). El nodo hijo no incluye una propiedad `status` explícita en el fragmento inspeccionado. Esto confirma la descripción DT del panel táctil, no el funcionamiento del controlador ni la correspondencia final de GPIO/IRQ en ejecución.

### Adreno 640 y GMU

`gpu@2c00000` declara `compatible = "qcom,adreno-640.1", "qcom,adreno"`, `status = "okay"`, IOMMU, tabla OPP de seis frecuencias (257, 345, 427, 499.2, 585 y 675 MHz), referencia a GMU y firmware ZAP `qcom/sm8150/Xiaomi/raphael/a640_zap.mbn`.

`gmu@2c6a000` declara `qcom,adreno-gmu-640.1`, dos interrupciones nombradas HFI/GMU, cinco relojes, dominios CX/GX, IOMMU, tabla OPP y `status = "okay"`. Es una configuración DT explícita y razonablemente completa para Adreno 640/GMU. No demuestra inicialización del firmware, binding de los drivers ni aceleración OpenGL/Vulkan.

### Samsung AMOLED y DSI

El controlador DSI en `ae94000` aparece habilitado, declara byte/pixel/core/interface/bus clocks, power domain, PHY, refgen y vdda supplies, y endpoint de cuatro lanes. El panel `samsung,ams639rq08` aparece con `status = "okay"`, supplies VDDIO/VDD3P3/VSN/VSP, GPIO de reset, pinctrl default/sleep y endpoint enlazado. La presencia de dos controladores DSI en el SoC no significa que ambos se usen para el panel. Falta validar el enlace completo y secuencias de encendido frente al binding/driver.

### WCN3990

`wifi@18800000` declara `compatible = "qcom,wcn3990-wifi"`, `status = "okay"`, región de memoria, relojes, interrupciones, IOMMU, seis referencias de alimentación y `qcom,calibration-variant = "Xiaomi_raphael"`. Esto es evidencia de una configuración específica para Raphael; no acredita asociación Wi-Fi ni operación de radio.

### USB: limitación del controlador activo

El wrapper DWC3 en `a6f8800` está habilitado. Su controlador hijo `usb@a600000` declara únicamente `usb2-phy`, `usb-role-switch` y `maximum-speed = "high-speed"`. Por tanto, el controlador USB activo representado en este DTB está limitado a High-Speed (USB 2.0).

El segundo wrapper DWC3 en `a8f8800`, cuyo hijo referencia `usb2-phy` y `usb3-phy`, declara `status = "disabled"`. La presencia de PHY USB3 en el árbol del SoC no equivale a SuperSpeed habilitado para el conector de Raphael. Este hallazgo concuerda con la propuesta upstream consultada, que describe Type-C role switching High-Speed. El soporte kernel ConfigFS NCM sigue siendo una capacidad de software para gadget networking, pero no elimina esta limitación física/configuracional del enlace.

### Conclusión revisada

La inspección de fragmentos confirma declaraciones explícitas para Goodix GT9886, Adreno 640/GMU, Samsung AMS639RQ08, WCN3990 y USB role switching. La configuración de GPU/GMU incluye OPP, clocks y power domains; pantalla y táctil incluyen supplies, reset y enlaces; Wi-Fi incluye rails y calibración específica.

La conclusión USB debe ser precisa: **el controlador habilitado está configurado como USB 2.0 High-Speed; el segundo controlador con PHY USB3 está deshabilitado**. No anunciar USB 3.x operativo a partir de este DTB.

Pendiente: inspeccionar el nodo GPU clock controller completo y resolver phandles relevantes de regulators, pinctrl, endpoints, clocks y power domains; comparar el DTS con el parche upstream y bindings del kernel. Toda la evidencia sigue siendo estática, no prueba de ejecución real.

No se instaló ningún paquete kernel/firmware Raphael, no se montó ni ejecutó rootfs y el teléfono no se modificó.


## 11. Actualización: GPUCC y conector USB-C

Esta sección completa la inspección estática de los nodos de reloj de GPU y del conector Type-C. Las conclusiones se limitan a las propiedades declaradas en el DTS descompilado.

### GPU clock controller e IOMMU

El nodo `clock-controller@2c90000` declara `compatible = "qcom,sm8150-gpucc"`, región MMIO `0x2c90000`, entradas `bi_tcxo`, `gcc_gpu_gpll0_clk_src` y `gcc_gpu_gpll0_div_clk_src`, y proporciona `#clock-cells`, `#reset-cells` y `#power-domain-cells`. Su phandle es referenciado por el GMU y el IOMMU. El nodo no contiene `status` explícito; en Device Tree la ausencia de esa propiedad normalmente deja el nodo disponible, pero no prueba que el driver se enlace ni que el hardware se inicialice.

El IOMMU Adreno/SM8150 declara relojes `ahb`, `bus` e `iface`, un power domain procedente de GPUCC y sus interrupciones globales. En conjunto con las referencias GPU→GMU→GPUCC/IOMMU, OPPs y firmware ZAP ya documentados, el DTS presenta una descripción estática consistente del subsistema Adreno 640. Sigue sin existir evidencia runtime de inicialización de GMU, render node, Mesa/Freedreno o aceleración OpenGL/Vulkan.

### PM8150B Type-C y alimentación VBUS

El PM8150B declara un regulador `qcom,pm8150b-vbus-reg` habilitado, con límites declarados de 500,000 µA mínimo y 3,000,000 µA máximo. El controlador `qcom,pm8150b-typec` también está habilitado y declara interrupciones para detección de cable/RID, VBUS, cambios de estado CC, attach/detach, mensajes USB-PD y cambios de rol. Referencia el regulador VBUS y una alimentación para el PHY de PD.

El conector hijo `usb-c-connector` declara `power-role = "dual"`, `data-role = "dual"`, `self-powered`, source PDOs y sink PDOs, y un endpoint enlazado al endpoint del controlador DWC3 activo. Esto acredita que el árbol describe gestión Type-C, alimentación VBUS y roles duales; no demuestra negociación PD, carga, OTG, intercambio de roles ni funcionamiento físico.

### Límite de velocidad USB

Se mantiene el hallazgo de la sección 10: el DWC3 activo `a6f8800` tiene un controlador hijo limitado a `maximum-speed = "high-speed"` y usa únicamente `usb2-phy`. El segundo wrapper `a8f8800`, cuyo controlador hijo referencia USB2 y USB3 PHY, está `status = "disabled"`. Por tanto, la descripción del conector Type-C con roles duales no debe confundirse con soporte SuperSpeed: **el enlace USB habilitado en este DTB está configurado como USB 2.0 High-Speed**. Los PDOs y la presencia de PHY USB3 en otros nodos no alteran esta conclusión.

### Estado y límites

La inspección de los fragmentos GPUCC/IOMMU y PM8150B Type-C cierra la revisión estática enfocada de estos nodos. Pendiente queda validar los bindings aplicables, resolver las referencias de alimentación/PHY y comparar el árbol con la propuesta upstream. Ninguno de estos hallazgos prueba funcionamiento real.

No se instaló ningún DEB Raphael, no se montó ni ejecutó rootfs y el teléfono no se modificó.


## 12. Contraste con la propuesta DTS upstream de Raphael

Se contrastaron los fragmentos del DTB distribuido con la propuesta publicada el 22 de octubre de 2025, titulada `[PATCH 2/2] arm64: dts: qcom: sm8150: Add support for Xiaomi Redmi K20 Pro` (Piyush Raj Chouhan): https://lkml.iu.edu/hypermail/linux/kernel/2510.2/08987.html

### Coincidencias principales

- La propuesta identifica `xiaomi,raphael` sobre `qcom,sm8150`, igual que la raíz del DTB inspeccionado.
- GPU Adreno 640/GMU, firmware ZAP, panel Samsung AMS639RQ08, WCN3990 y controlador Goodix GT9886 coinciden en la intención de plataforma.
- La propuesta configura Type-C role switching High-Speed, elimina el PHY USB3 del DWC3 activo y declara `maximum-speed = "high-speed"`. Coincide con el DTB distribuido: controlador activo High-Speed/USB2 y segundo wrapper DWC3 con USB3 deshabilitado. Esto confirma que la limitación USB2 no es un hallazgo accidental de la lectura parcial: está alineada con la configuración explícita de la propuesta Raphael.
- La propuesta usa cuatro lanes DSI para el panel y el DTB distribuido también declara cuatro lanes y el mismo compatible de panel.
- La propuesta sólo deja un comentario `goodix,gt9886 @5d` en el nodo I2C19; el DTB distribuido incluye un nodo hijo GT9886 con dirección, supplies, IRQ, reset y dimensiones.

### Diferencias que requieren cautela

1. **Firmware Adreno: mayúsculas/minúsculas.** La propuesta usa `qcom/sm8150/xiaomi/raphael/a640_zap.mbn` (directorio `xiaomi` en minúsculas). El DTB distribuido usa `qcom/sm8150/Xiaomi/raphael/a640_zap.mbn` (directorio `Xiaomi` con X mayúscula), y el paquete firmware auditado contiene el blob bajo la ruta con `Xiaomi` mayúscula. Por tanto, DTB y paquete distribuido son coherentes entre sí, pero difieren literalmente de la ruta upstream. En Linux las rutas son sensibles a mayúsculas/minúsculas: la compatibilidad depende de que el consumidor solicite exactamente la ruta que contiene el paquete. No se debe normalizar ni renombrar el blob sin comprobar el kernel/driver y el paquete completo.
2. **Rol de alimentación Type-C.** La propuesta declara `power-role = "source"`, `data-role = "dual"` y un source PDO fijo de 5 V/3 A. El DTB distribuido declara `power-role = "dual"`, `data-role = "dual"`, además de source PDOs y sink PDOs. Es una diferencia funcional relevante en la política de rol de alimentación, no una prueba por sí sola de error: hace falta revisar el binding y el código/versión del controlador PM8150B Type-C que acompaña al kernel para determinar si el DTB distribuido soporta realmente ambos roles.
3. **Goodix.** La propuesta upstream sólo documenta el dispositivo mediante comentario; el DTB distribuido añade propiedades activas. Esto puede ser una ampliación downstream y no constituye por sí misma una regresión.

### Evaluación

El DTB distribuido comparte una base sustancial con la propuesta Raphael, y la configuración USB High-Speed-only coincide explícitamente. No es una copia textual exacta: al menos el case del path del firmware Adreno y la política `power-role` Type-C difieren. Estas dos diferencias deben quedar abiertas como comprobaciones de compatibilidad/procedencia, sin etiquetarlas como defectos confirmados.

Fuente primaria: https://lkml.iu.edu/hypermail/linux/kernel/2510.2/08987.html (especialmente descripción inicial de funciones, nodos GPU/panel, Type-C y DWC3). La propuesta tiene fecha 22-10-2025; no demuestra que el paquete kernel 7.2 se construyera desde ese parche ni que lo integre sin cambios.

No se instaló ningún paquete Raphael, no se montó ni ejecutó rootfs y el teléfono no se modificó.


## 13. Actualización: resolución de firmware Adreno y política de rol PM8150B Type-C

Esta sección cierra las dos comprobaciones estáticas abiertas en la sección 12, contrastando el DTB/paquetes con el código y los bindings de Linux v7.2. La referencia de código utilizada es el tag upstream `v7.2`; no se ha demostrado todavía que el árbol downstream que produjo el DEB sea idéntico byte a byte a ese tag.

### 13.1. Firmware ZAP Adreno: ruta literal coherente

El nodo ZAP del DTB distribuido declara:

`qcom/sm8150/Xiaomi/raphael/a640_zap.mbn`

El paquete `firmware-xiaomi-raphael` contiene el fichero en exactamente esa ruta, incluida la `X` mayúscula de `Xiaomi`. La revisión de `drivers/gpu/drm/msm/adreno/adreno_gpu.c` en Linux v7.2 confirma que `zap_shader_load_mdt()` lee la propiedad `firmware-name` del nodo `zap-shader`; cuando existe, asigna esa cadena a `fwname` y llama directamente a `request_firmware_direct()`. En este camino no normaliza el case ni recurre al nombre alternativo de la tabla de GPUs.

Código revisado: https://github.com/torvalds/linux/blob/v7.2/drivers/gpu/drm/msm/adreno/adreno_gpu.c

**Resultado:** la ruta declarada por el DTB y el fichero incluido en el paquete de firmware son literalmente coincidentes. La diferencia frente a la propuesta DTS upstream (que escribe `xiaomi` en minúsculas) no constituye un fallo de resolución dentro del conjunto DTB + firmware distribuido. Debe conservarse como diferencia downstream respecto al parche, no como defecto confirmado.

**Límite:** esto demuestra coherencia estática de nombres. No prueba que el nodo reservado ZAP, la firma/clave del firmware, el GMU, la inicialización de GPU o el renderizado funcionen en el dispositivo.

### 13.2. PM8150B Type-C: DRP está admitido por el binding y el driver v7.2

El binding genérico `usb-connector.yaml` define `power-role = "dual"` como Dual Role Port (DRP). El binding específico `qcom,pmic-typec.yaml` referencia ese esquema para el nodo `connector` del controlador Qualcomm PMIC Type-C.

Fuentes:
- https://github.com/torvalds/linux/blob/v7.2/Documentation/devicetree/bindings/connector/usb-connector.yaml
- https://github.com/torvalds/linux/blob/v7.2/Documentation/devicetree/bindings/usb/qcom,pmic-typec.yaml

El driver PM8150B de Linux v7.2 se encuentra en `drivers/usb/typec/tcpm/qcom/`. En `qcom_pmic_typec_port.c`, la función `qcom_pmic_typec_port_start_toggling()` contempla explícitamente `TYPEC_PORT_DRP` y lo traduce a `EN_TRY_SNK`; el inicio del controlador configura igualmente el modo inicial TRY_SNK. El driver principal registra el controlador `qcom,pm8150b-typec` y conecta el Type-C port manager con TCPM.

Código revisado:
- https://github.com/torvalds/linux/blob/v7.2/drivers/usb/typec/tcpm/qcom/qcom_pmic_typec.c
- https://github.com/torvalds/linux/blob/v7.2/drivers/usb/typec/tcpm/qcom/qcom_pmic_typec_port.c
- https://github.com/torvalds/linux/blob/v7.2/drivers/usb/typec/tcpm/tcpm.c

El fragmento de configuración de construcción `uefi-raphael.config` en `GengWei1997/kernel-deb` activa `CONFIG_TYPEC=y`, `CONFIG_TYPEC_TCPM=y` y `CONFIG_TYPEC_QCOM_PMIC=y`. El script de construcción Raphael descarga ese fragmento desde `kernel-deb/main`. Esta evidencia respalda que el driver está previsto en la configuración de construcción, aunque el fragmento remoto no está fijado por hash/commit en el script y, por ello, no sustituye la lectura de la configuración final embebida en el DEB.

Fuentes:
- https://github.com/GengWei1997/kernel-deb/blob/main/uefi-raphael.config
- https://github.com/GengWei1997/linux-xiaomi-raphael-uefi/blob/master/raphael-kernel_build.sh

**Resultado:** `power-role = "dual"` es una declaración válida DRP y el driver PM8150B de Linux v7.2 contiene una ruta explícita para DRP. La diferencia con la propuesta upstream (`power-role = "source"`) no es por sí misma una incompatibilidad del binding ni una función no implementada por el driver v7.2. El DTB downstream expresa una política de puerto más amplia que la propuesta upstream, y el driver incluye la lógica de toggling DRP.

**Límites:** no se ha validado el DTS contra el binding con `dt-validate`; no se ha probado el controlador en runtime; y no se ha verificado en hardware el comportamiento de carga, source/sink, PD negotiation, role swaps o VBUS. La presencia de source PDOs y sink PDOs en el DTB no debe confundirse con una prueba de negociación satisfactoria.

### 13.3. Estado revisado de las dos diferencias

| Tema | Resultado estático | Estado |
|---|---|---|
| Adreno ZAP firmware path | DTB y paquete firmware usan exactamente `Xiaomi`; Linux v7.2 consume literalmente `firmware-name` | Coherente en artefactos; runtime no probado |
| PM8150B `power-role = "dual"` | Binding define DRP y driver v7.2 implementa `TYPEC_PORT_DRP` | Compatible en diseño; runtime no probado |
| USB SuperSpeed | DWC3 activo sigue limitado a High-Speed y el segundo wrapper sigue disabled | No hay evidencia de USB 3.x operativo |

### 13.4. Seguridad y siguiente paso

Las dos dudas de compatibilidad estática quedan resueltas favorablemente, con las limitaciones anteriores. No se requiere una nueva instalación ni extracción adicional en el MSI para estas dos comprobaciones. La siguiente validación útil, si se decide continuar, sería comprobar en el MSI el `.config` final del DEB para `CONFIG_TYPEC_QCOM_PMIC` y `CONFIG_TYPEC_TCPM`, y validar el DTS con los bindings correspondientes; ambas son comprobaciones offline de solo lectura.

No se instaló ningún DEB Raphael, no se montó ni ejecutó rootfs y el teléfono no se modificó.

## 14. Actualización: configuración Type-C verificada en el DEB del kernel 7.2

Se recibió la salida de la inspección offline de la configuración de kernel incluida en el paquete Debian `linux-image-7.2.0-sm8150-gbcea8a2fbf62`. La salida reportada contiene:

```text
CONFIG_TYPEC=y
CONFIG_TYPEC_TCPM=y
CONFIG_TYPEC_QCOM_PMIC=y
CONFIG_USB_ROLE_SWITCH=y
```

Los cuatro símbolos están establecidos en `y`, por lo que los componentes Type-C core, TCPM, el controlador Qualcomm PMIC Type-C y el mecanismo USB role-switch están configurados como integrados en el kernel (built-in), no como módulos cargables.

### Correlación con el DTB y el código

Este resultado complementa la evidencia de la sección 13:

- El DTB Raphael declara el controlador `qcom,pm8150b-typec` y un conector `usb-c-connector` con `power-role = "dual"` y `data-role = "dual"`.
- El binding genérico USB connector de Linux v7.2 define `power-role = "dual"` como DRP.
- El driver PM8150B Type-C de Linux v7.2 contempla `TYPEC_PORT_DRP`.
- La configuración final reportada del paquete habilita `CONFIG_TYPEC`, `CONFIG_TYPEC_TCPM`, `CONFIG_TYPEC_QCOM_PMIC` y `CONFIG_USB_ROLE_SWITCH`.

**Resultado estático:** DTB, opciones de configuración reportadas y diseño del driver son coherentes para habilitar la ruta de gestión Type-C/DRP de PM8150B en el kernel distribuido.

### Alcance y cautelas de procedencia

La salida fue proporcionada durante la validación local. La transcripción de la sesión también contiene intentos fallidos debidos a ejecutar una ruta basada en `$HOME` bajo `root` (que resolvía a `/root`) y a pegar accidentalmente el prompt de shell como si fuera un comando. Por ello, esta sección registra los cuatro valores observados, pero no presenta los errores de ruta como una validación independiente ni atribuye a ellos los valores.

Para una reproducción auditable completa conviene conservar una salida limpia que muestre el nombre exacto del DEB, la ruta interna del fichero `/boot/config-*` extraído y los cuatro símbolos. No se debe inferir el nombre local del archivo DEB a partir de un alias anterior.

La configuración `=y` no demuestra que el controlador enlace con el dispositivo en runtime, que el PHY/PD-PHY funcione, que se negocie USB Power Delivery, que la carga/OTG/role-swap funcione o que el puerto opere correctamente en todas las orientaciones y accesorios.

### Límite USB y seguridad

La conclusión de velocidad no cambia: el controlador DWC3 activo del DTB sigue configurado como USB 2.0 High-Speed; el segundo wrapper que referencia USB3 continúa deshabilitado. La habilitación de USB role-switch no implica SuperSpeed.

No se instaló ningún DEB Raphael, no se montó ni ejecutó rootfs, no se ejecutaron scripts de mantenimiento y no se modificó el Xiaomi. La validación sigue siendo offline y estática.
