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


## 15. Actualización: comparación de bindings DT upstream posterior a v7.2

**Fecha de consulta:** 2026-12-16.  
**Baseline:** Linux v7.2, commit `8d3ae59288f1e7d58d76558a6ee96d533bc5019f` (tag `v7.2`).  
**Referencia posterior:** rama `master` de `torvalds/linux`, commit observado `0c96cc29d5403fd53da416cbb3689282fecf5b24` (2026-12-15 22:31:18 UTC).

Esta comparación distingue la cobertura del baseline usado por el validador de la cobertura disponible en el upstream consultado posteriormente. No cambia retroactivamente el resultado de `dt-validate` ejecutado con los esquemas v7.2.

### 15.1. Goodix GT9886: sigue sin binding integrado en el upstream consultado

El inventario del directorio `Documentation/devicetree/bindings/input/touchscreen` en el commit upstream consultado contiene `goodix.yaml` y `goodix,gt9916.yaml`, pero no un binding GT9886/GTX8. El archivo `goodix.yaml` enumera compatibles Goodix tradicionales y no incluye `goodix,gt9886`.

La búsqueda exacta del compatible `gt9886` en el código indexado del repositorio tampoco devolvió coincidencias. Por separado, existe una serie de parches del 18 de febrero de 2026 que propone documentar GT9886 y GT9896 como controladores GTX8:

- Propuesta de binding: https://lists.openwall.net/linux-kernel/2026/02/17/1336

**Clasificación:** el compatible del DTB Raphael `goodix,gt9886` no está cubierto por el binding upstream presente en el commit master consultado. Existe una propuesta upstream identificable, pero esta comprobación no acredita su aceptación o integración. No es correcto afirmar que la ausencia sea únicamente una limitación histórica de v7.2: continúa en el upstream inspeccionado el 16-12-2026.

### 15.2. NXP TFA9874: propuesta reciente, no integrada en el árbol consultado

El directorio upstream `Documentation/devicetree/bindings/sound` contiene `nxp,tfa989x.yaml`, pero no `nxp,tfa9873.yaml`. El binding existente enumera variantes TFA9890/9895/9897 y no incluye TFA9874.

El 13 de diciembre de 2026 se publicó una propuesta independiente para documentar TFA9873 y TFA9874:

- Propuesta: https://lkml.iu.edu/2612.1/14521.html

**Clasificación:** `nxp,tfa9874` no está cubierto por el binding de sonido integrado en el commit master consultado. La propuesta tiene fecha muy reciente y no debe presentarse como código integrado. El DTB conserva un nodo de amplificador sin esquema aplicable en ese árbol.

### 15.3. PM8150B charger: el binding existente no cubre SMB5/PM8150B

El upstream consultado conserva `qcom,pmi8998-charger.yaml`, cuyo enum de compatibles incluye `qcom,pmi8998-charger` y `qcom,pm660-charger`, pero no `qcom,pm8150b-charger`.

Existe una serie upstream de agosto de 2026 para añadir soporte SMB5, incluyendo PM8150B, al driver `qcom_smbx` y extender el binding correspondiente:

- Serie v4 y discusión/seguimiento: https://lore-kernel.gnuweeb.org/linux-pm/d4cb606c-3d28-4316-8f7d-4bab14afe63e%40ixit.cz/t/
- Propuesta inicial SMB5: https://lists.openwall.net/linux-kernel/2026/08/11/2494

**Clasificación:** el compatible `qcom,pm8150b-charger` observado en Raphael no está enumerado por el binding upstream actual consultado. Hay trabajo upstream propuesto para SMB5/PM8150B, pero la presencia de la serie en la lista de correo no prueba que el binding ni el driver estén integrados en el commit de referencia. Este hallazgo se refiere al nodo charger, no al controlador PM8150B Type-C, que es un bloque distinto.

### 15.4. Type-C PM8150B: compatible cubierto en upstream actual

El archivo upstream `Documentation/devicetree/bindings/usb/qcom,pmic-typec.yaml` sí incluye `qcom,pm8150b-typec` en su enum de compatibles. También referencia el binding genérico del conector USB-C para el nodo `connector`.

**Clasificación:** el compatible Type-C del DTB tiene cobertura de binding en el commit master consultado. Esto confirma disponibilidad de esquema, no valida automáticamente todas las propiedades del nodo ni demuestra funcionamiento en hardware. La configuración DRP/dual-role y el límite USB2 se mantienen según las conclusiones de las secciones 13 y 14.

### 15.5. Adreno, GMU y GPUCC: compatibles cubiertos

Los bindings upstream actuales consultados contienen:

- `display/msm/gpu.yaml`: admite el patrón `qcom,adreno-640.1` seguido de `qcom,adreno`.
- `display/msm/gmu.yaml`: define el bloque GMU y sus compatibles Qualcomm.
- `clock/qcom,gpucc.yaml`: enumera explícitamente `qcom,sm8150-gpucc`.

El binding GPU utiliza un patrón para el compatible Adreno con ID y revisión, por lo que `qcom,adreno-640.1` coincide con la forma admitida. GPUCC incluye expresamente SM8150.

Referencias de los archivos upstream consultados:
- https://github.com/torvalds/linux/blob/master/Documentation/devicetree/bindings/display/msm/gpu.yaml
- https://github.com/torvalds/linux/blob/master/Documentation/devicetree/bindings/display/msm/gmu.yaml
- https://github.com/torvalds/linux/blob/master/Documentation/devicetree/bindings/clock/qcom,gpucc.yaml

**Clasificación:** los compatibles principales GPU/GMU/GPUCC de Raphael tienen cobertura de esquema upstream actual. Esto no es una prueba de validación completa de los nodos ni de inicialización/runtime de Adreno.

### 15.6. Matriz de estado tras comparar v7.2 con upstream posterior

| Nodo/compatible Raphael | Linux v7.2 baseline | Upstream master consultado 2026-12-16 | Interpretación |
|---|---|---|---|
| `xiaomi,raphael` | Sin binding de plataforma | No se identificó binding de plataforma Raphael | DT específico downstream/no integrado |
| `goodix,gt9886` | Sin binding | Sin binding; propuesta GTX8 localizada | Compatible no cubierto; propuesta no equivale a integración |
| `nxp,tfa9874` | Sin binding | Sin binding; propuesta del 13-12-2026 localizada | Compatible no cubierto; propuesta reciente |
| `qcom,pm8150b-charger` | Sin binding aplicable | Binding PMI8998 no lo enumera; serie SMB5 localizada | No cubierto por el esquema consultado |
| `qcom,pm8150b-typec` | Binding disponible | Binding disponible | Cobertura confirmada |
| `qcom,adreno-640.1` | Binding GPU disponible | Patrón GPU lo admite | Cobertura confirmada |
| `qcom,adreno-gmu-640.1` | Binding GMU disponible | Binding GMU disponible | Cobertura confirmada |
| `qcom,sm8150-gpucc` | Binding GPUCC disponible | Enum explícito | Cobertura confirmada |

Los errores adicionales observados en la validación v7.2 para pinctrl, UFS, SoundWire, APR/remoteproc, WCD934X y otros nodos no quedan resueltos por esta comparación selectiva. Deben conservarse como discrepancias pendientes, sin atribuirles automáticamente un defecto funcional.

### 15.7. Método, trazabilidad y límites

La comparación se realizó leyendo archivos de binding del repositorio oficial `torvalds/linux` y fijando la referencia de rama consultada al commit `0c96cc29d5403fd53da416cbb3689282fecf5b24`. El baseline de validación local continúa siendo el commit exacto del tag v7.2 indicado arriba. Los archivos de referencia de GPU, GMU, GPUCC, Type-C, Goodix, NXP y charger se consultaron en el árbol upstream; las propuestas de Goodix, TFA9874 y SMB5 se contrastaron con sus mensajes públicos de mailing list.

La consulta no ejecutó una segunda validación completa del DTB contra todos los esquemas del commit master. Por tanto, la matriz expresa **cobertura/ausencia de compatibles**, no un resultado `dt-validate` sobre el árbol actual. Tampoco demuestra qué commits concretos downstream se usaron para construir el DEB Raphael.

**Conclusión:** el subsistema Adreno/GMU/GPUCC y el Type-C PM8150B tienen bindings upstream disponibles; Goodix GT9886, TFA9874 y PM8150B charger siguen siendo compatibles no cubiertos por los bindings integrados en la referencia upstream consultada, aunque hay propuestas/series de desarrollo relacionadas. Esto es una distinción importante para interpretar los avisos del validador: ausencia de esquema no significa automáticamente que el nodo esté mal descrito o que el controlador no funcione.

No se instaló ningún paquete kernel/firmware Raphael, no se montó ni ejecutó rootfs y el teléfono no se modificó.


## 16. Actualización: clasificación detallada del registro dt-validate v7.2

**Fuente de evidencia:** transcripción completa del resultado local de `dt-validate` sobre `inspection/sm8150-xiaomi-raphael.dtb`, usando el esquema procesado desde los bindings Linux v7.2 (`8d3ae59288f1e7d58d76558a6ee96d533bc5019f`). La transcripción recibida contiene 378 líneas, incluyendo un bloque muy extenso de alternativas del esquema de plataforma Qualcomm; no deben contarse todas esas alternativas como defectos independientes.

**Resultado del proceso:** `DT_VALIDATE_EXIT=0` significa que el validador terminó sin error fatal de ejecución. No significa que el DTB haya pasado la validación. El registro sí contiene fallos de esquema. La salida completa se conserva localmente en `inspection/dt-validate-v7.2.log`; esta sección clasifica las discrepancias que aparecen en la transcripción compartida.

### 16.1. Raíz de plataforma Raphael — limitación de cobertura del esquema

El nodo raíz declara `compatible = "xiaomi,raphael", "qcom,sm8150"`. El esquema Qualcomm de plataforma en v7.2 aplica una unión de plataformas conocidas y no incluye Raphael; el validador genera una gran cascada de alternativas rechazadas.

**Clasificación:** ausencia de binding de plataforma Raphael en el baseline, no una colección de cientos de errores de hardware. El compatible secundario SM8150 identifica la familia SoC, pero no convierte automáticamente el nodo raíz en una plataforma cubierta por el esquema v7.2.

**Prioridad:** informativa para esta validación. La solución correcta sería un binding de plataforma apropiado, no sustituir el compatible del dispositivo por el de una placa distinta.

### 16.2. UFS — discrepancia estructural que requiere investigación prioritaria

Para `ufshc@1d84000 (qcom,sm8150-ufshc)`, el esquema `ufs/qcom,ufs.yaml` reporta:

- `clock-names` y `clocks` demasiado cortos respecto al esquema.
- `reg` demasiado corto.
- Falta la propiedad requerida `reg-names`.

**Clasificación:** discrepancia estructural de alta prioridad. A diferencia de los casos de compatible sin esquema, aquí existe un binding aplicable y el validador señala propiedades de recursos incompletas o con cardinalidad incompatible.

No se puede concluir todavía que UFS no funcione: podría existir una diferencia entre el binding upstream v7.2 y la variante downstream/SoC, o un defecto real del nodo. Debe compararse el bloque DTS completo, las celdas `#address-cells/#size-cells` del padre, el binding UFS SM8150 y el driver que acompaña al paquete.

### 16.3. Inline crypto — compatible no admitido por el esquema v7.2

El nodo `crypto@1d90000` declara `qcom,sm8150-inline-crypto-engine`, que no aparece en la lista de compatibles admitidos por `crypto/qcom,inline-crypto-engine.yaml` del baseline.

**Clasificación:** compatible sin cobertura en el esquema v7.2. No es una prueba de que el motor crypto esté ausente o averiado; hace falta determinar si el compatible fue añadido en un árbol posterior, si existe soporte downstream o si el nodo usa un identificador incorrecto.

### 16.4. Pinctrl SM8150 — extensiones y una propiedad de estado sospechosa

En `pinctrl@3100000 (qcom,sm8150-pinctrl)`, el validador reporta:

- `wcd-intr-default-state` falla una condición `oneOf`; el esquema rechaza un booleano en ese contexto.
- Las propiedades `bias-pull-down`, `drive-strength`, `function` y `input-enable` aparecen en un contexto donde no coinciden con el patrón esperado para grupos de pines.
- Las propiedades `tp_active`, `tp_int_suspend` y `tp_reset_suspend` no están admitidas por el esquema.

**Clasificación:** discrepancia de estructura/nombres de propiedades y extensiones downstream. No debe tratarse como una única advertencia inocua: es necesario inspeccionar el nodo completo para saber si las propiedades de configuración de pines están anidadas en el nivel correcto y si `wcd-intr-default-state` tiene el tipo esperado.

Las tres propiedades `tp_*` parecen específicas de la integración del táctil, pero su presencia no valida por sí sola el pinmux real.

### 16.5. PM8150 / PM8150B MFD, SDAM y fuel gauge

El esquema MFD `mfd/qcom,spmi-pmic.yaml` rechaza los nombres de nodo `sdam@b100` y `fuel-gauge@4000` en los PMIC inspeccionados.

Para `sdam@b100 (qcom,spmi-sdam)`, el esquema específico `nvmem/qcom,spmi-sdam.yaml` exige además `ranges`, propiedad ausente en el nodo validado.

**Clasificación:** discrepancia de nombre/estructura MFD y propiedad requerida en SDAM. La ausencia de `ranges` merece investigación directa; no se debe inferir el funcionamiento del fuel gauge a partir de que el nodo esté presente.

Debe comprobarse si el nodo SDAM está descrito como hijo directo correcto del PMIC, si el rango de direcciones se expresa en el padre adecuado y si la versión downstream usa una convención diferente.

### 16.6. PM8150B charger — compatible y propiedades no cubiertos por el baseline

Para `charger@1000` bajo `pmic@2 (qcom,pm8150b)`, el validador muestra:

- `qcom,pm8150b-charger` no coincide con los compatibles admitidos por los esquemas de cargador disponibles en v7.2.
- Faltan `qcom,fast-charge-safe-voltage` y `qcom,fast-charge-safe-current` según el esquema aplicado.
- Hay discrepancias de cardinalidad/tipo en `interrupt-names`, `interrupts` y `reg`, además de propiedades de canales IO y batería que no encajan en las ramas `oneOf` disponibles.

**Clasificación:** binding no alineado con el compatible SMB5/PM8150B y discrepancias adicionales de estructura. La comparación upstream de la sección 15 ya identificó trabajo posterior propuesto para SMB5/PM8150B, pero no acredita integración en el baseline. No se debe mezclar este nodo cargador con el controlador Type-C `qcom,pm8150b-typec`, cuya cobertura es distinta y está confirmada.

**Prioridad:** alta. Antes de modificar el DTB, revisar el nodo completo y la serie SMB5 correspondiente; determinar qué propiedades son obligatorias para la revisión exacta del PM8150B y si el kernel downstream tiene un binding/driver propio.

### 16.7. WCD934X — propiedades Qualcomm no reconocidas por el binding aplicado

En `codec@1,0 (slim217,250)`, el esquema `sound/qcom,wcd934x.yaml` no admite `qcom,ground-jack-type-normally-open` ni `qcom,hphl-jack-type-normally-open` en la ubicación observada.

**Clasificación:** propiedades downstream/no documentadas por el binding aplicado o ubicadas fuera del nivel esperado. No demuestra fallo del codec. Revisar la definición de jack detect y el driver WCD934X exacto antes de decidir si son propiedades obsoletas, extensión privada o error de ubicación.

### 16.8. SoundWire — nombre de nodo incompatible con el binding

El nodo `swm@c85 (qcom,soundwire-v1.3.0)` no satisface la expresión de nombre `^soundwire(@.*)?$` del binding `soundwire/qcom,soundwire.yaml`.

**Clasificación:** discrepancia de nomenclatura DT clara. El binding espera que el nodo se llame `soundwire` con dirección opcional. Es un candidato de corrección de bajo riesgo conceptual, pero no se debe editar el artefacto distribuido sin confirmar que el nombre no es una convención downstream necesaria y que el cambio se refleja en la fuente DTS.

### 16.9. ADSP / GLINK / APR / Q6AFE — divergencia de nombres y propiedades

En el ADSP `remoteproc@17300000 (qcom,sm8150-adsp-pas)` y el nodo `apr`, los servicios `apr-service@3`, `@4`, `@7` y `@8` no satisfacen el patrón `^service@[1-9a-d]$` de los esquemas. El esquema remoteproc también rechaza `glink-edge`, `qcom,smem-state-names` y `qcom,smem-states` como propiedades no evaluadas. En el nodo `apr-service@4 (qcom,q6afe)`, la propiedad `cc` tampoco está admitida por el binding Q6AFE aplicado.

**Clasificación:** divergencia de nombres y propiedades entre el DTS y los bindings v7.2. Puede reflejar cambios de esquema/driver o una integración downstream. Requiere cotejar el DTS completo con los bindings APR, PAS, GLINK y Q6AFE del mismo árbol fuente que generó el kernel; no permite concluir que el DSP no arranque.

**Prioridad:** alta por el impacto potencial en audio/DSP, pero sin prueba funcional ni diagnóstico de runtime.

### 16.10. WCN3990 Wi-Fi — propiedad de dirección MAC no documentada en el esquema

En `wifi@18800000 (qcom,wcn3990-wifi)`, el esquema `net/wireless/qcom,ath10k.yaml` rechaza `mac-address` como propiedad no evaluada.

**Clasificación:** extensión downstream o propiedad colocada fuera del binding aplicable. La presencia del nodo WCN3990, sus rails y firmware sigue siendo evidencia de configuración estática, pero este resultado exige revisar el binding y el controlador downstream para determinar si `mac-address` está permitido/consumido o si debe representarse de otra forma.

### 16.11. Matriz de prioridad

| Área | Hallazgo del validador | Clasificación | Prioridad |
|---|---|---|---|
| Raíz Raphael | Compatible no reconocido por unión de plataformas | Falta de binding de placa | Informativa |
| UFS | Reg/clocks/cardinalidad y reg-names | Discrepancia estructural | Alta |
| Inline crypto | Compatible SM8150 no enumerado | Falta de cobertura/compatible | Media |
| Pinctrl | Propiedades inesperadas y contexto/tipo | Estructura y extensión downstream | Alta |
| PMIC SDAM | Falta ranges y nombre no admitido | Estructura/nomenclatura | Alta |
| PM8150B charger | Compatible no cubierto y propiedades requeridas/cardinalidad | Binding/estructura | Alta |
| WCD934X | Propiedades jack no admitidas | Extensión/ubicación | Media |
| SoundWire | Nombre `swm@c85` no conforme | Nomenclatura | Media |
| ADSP/APR/Q6AFE | Nombres de servicio y propiedades no admitidas | Divergencia de esquema/driver | Alta |
| WCN3990 | `mac-address` no admitida | Extensión/ubicación | Media |

### 16.12. Qué significa y qué no significa este resultado

La salida contiene una mezcla de:
1. falta de binding de plataforma/compatible;
2. nodos o propiedades downstream no descritos por los esquemas upstream v7.2;
3. discrepancias de nomenclatura;
4. posibles defectos reales de estructura, especialmente UFS, pinctrl, SDAM y charger.

No es correcto resumir el resultado como “DTB inválido” sin matices, pero tampoco como “DTB válido porque el comando terminó con exit 0”. El resultado correcto es **DTB con validación parcial y discrepancias de esquema identificadas; varios subsistemas requieren cotejo con el árbol downstream de origen**.

La siguiente comprobación offline debe comparar los bloques DTS completos y los bindings/drivers del árbol exacto que produjo el DEB. Priorizar UFS, pinctrl, PMIC SDAM/charger y ADSP/APR. Sólo después de esa correlación se podrá distinguir con confianza entre divergencia legítima de versión y defecto de descripción.

No se corrigió ni reescribió el DTB. No se instaló ningún DEB Raphael, no se montó ni ejecutó rootfs y el teléfono no se modificó.


## 17. Correlación downstream: trazabilidad del build v7.2 y contraste UFS/pinctrl con v7.3

**Fecha de consulta:** 2026-12-16. Esta sección separa la procedencia demostrable del build v7.2 de la comparación técnica con la rama downstream posterior disponible.

### 17.1. El build v7.2 queda identificado a nivel de workflow

El Release `kernel-v7.2` de `GengWei1997/kernel-deb` declara build ID `37803614686-73` y fecha de construcción 2026-10-09 00:24:47 (Asia/Shanghai). El identificador corresponde al workflow run:

- https://github.com/GengWei1997/kernel-deb/actions/runs/37803614686
- Run ID: `37803614686`, run number `73`, branch de `kernel-deb`: `7.2`.
- Commit del repositorio de build: `a6e6428f39d8ac2a6d39c6a9c6b240eae7587090`.
- Resultado del job: `success`; runner: `ubuntu-24.04-arm`.

El workflow de ese commit ejecuta explícitamente:

```bash
sudo bash raphael-kernel_build.sh 7.2
```

El script `raphael-kernel_build.sh` en ese mismo commit contiene:

```bash
git clone https://github.com/GengWei1997/linux.git --branch raphael-$1 --depth 1 linux
```

Por tanto, el build v7.2 solicitó la rama `raphael-7.2` del repositorio `GengWei1997/linux`, con clon superficial (`--depth 1`). La configuración se copia como `raphael.config` y se aplica a `defconfig` antes de `deb-pkg`.

Fuentes reproducibles:
- Workflow: https://github.com/GengWei1997/kernel-deb/blob/a6e6428f39d8ac2a6d39c6a9c6b240eae7587090/.github/workflows/%E7%BC%96%E8%AF%91kernel.yml
- Script: https://github.com/GengWei1997/kernel-deb/blob/a6e6428f39d8ac2a6d39c6a9c6b240eae7587090/raphael-kernel_build.sh
- Release: https://github.com/GengWei1997/kernel-deb/releases/tag/kernel-v7.2

### 17.2. Limitación actual de trazabilidad del commit fuente v7.2

En la consulta actual de referencias GitHub de `GengWei1997/linux` sólo aparecen las ramas `master` y `raphael-v7.3.0`. La referencia `raphael-7.2` solicitada por el script del build histórico ya no está publicada y la API de GitHub no resuelve esa rama. El identificador de versión del DEB auditado (`7.2.0-gbcea8a2fbf62-1`) incluye el sufijo corto `bcea8a2fbf62`, pero la consulta de ese prefijo como commit en el repositorio actual tampoco resuelve un objeto.

**Conclusión de procedencia:** se ha identificado inequívocamente qué rama y repositorio pidió el workflow histórico, pero no se ha recuperado el commit completo ni el árbol exacto de esa rama. No es correcto afirmar que la rama actual v7.3 sea la fuente exacta del DEB v7.2. El estado de trazabilidad del source commit v7.2 queda como **no recuperado desde las referencias públicas actuales**.

### 17.3. UFS: el árbol downstream v7.3 contiene la forma completa que exige el binding

La rama publicada actualmente `raphael-v7.3.0`, HEAD `8611da353242a435dacb39444c8d5912eac1d27b`, contiene:

- `arch/arm64/boot/dts/qcom/sm8150.dtsi`: nodo `ufs_mem_hc` compatible con `qcom,sm8150-ufshc`, dos entradas `reg`, `reg-names = "std", "ice"`, nueve `clock-names` y nueve `clocks`.
- `arch/arm64/boot/dts/qcom/sm8150-xiaomi-raphael.dts`: habilita `&ufs_mem_hc`, conecta VCC/VCCQ/VCCQ2, mantiene reset GPIO 175 y declara `qcom,no-runtime-pm`.
- El binding `Documentation/devicetree/bindings/ufs/qcom,ufs.yaml` de esa rama exige para SM8150 nueve clocks, nueve nombres, al menos dos registros, dos nombres de registro y `reg-names`.

Referencias fijadas a la rama/HEAD consultada:
- DTS SoC: https://github.com/GengWei1997/linux/blob/8611da353242a435dacb39444c8d5912eac1d27b/arch/arm64/boot/dts/qcom/sm8150.dtsi
- DTS Raphael: https://github.com/GengWei1997/linux/blob/8611da353242a435dacb39444c8d5912eac1d27b/arch/arm64/boot/dts/qcom/sm8150-xiaomi-raphael.dts
- Binding UFS: https://github.com/GengWei1997/linux/blob/8611da353242a435dacb39444c8d5912eac1d27b/Documentation/devicetree/bindings/ufs/qcom,ufs.yaml

La rama v7.3 actual, por tanto, presenta un nodo UFS completo respecto a esas cardinalidades. Esto es un contraste favorable con el error de cardinalidad del DTB v7.2, pero **no demuestra por sí solo que el error v7.2 se haya corregido entre versiones**: falta el árbol exacto `raphael-7.2` y no se ha ejecutado el validador sobre el DTB v7.3.

La propia descripción Raphael v7.3 documenta una limitación adicional: el autor indica que el dispositivo UFS pierde funcionalidad cuando el PHY QMP se apaga durante runtime PM; por ello mantiene clock gating, clock scaling y runtime autosuspend desactivados hasta que el PHY pueda recalibrarse en cada encendido. Es una nota de ingeniería del árbol downstream, no una prueba independiente ni una validación sobre nuestro dispositivo.

### 17.4. Pinctrl: dos causas diferentes en la comparación disponible

En el DTS Raphael v7.3 consultado, las propiedades `tp_active`, `tp_int_suspend` y `tp_reset_suspend` que aparecían en el registro v7.2 ya no aparecen en el bloque `&tlmm` de esa rama. No puede afirmarse que se eliminaran como corrección específica sin recuperar el commit v7.2 y su historial.

Sí se observa que el grupo `wcd-intr-default-state` conserva:

```dts
pins = "gpio123";
function = "gpio";
drive-strength = <2>;
bias-pull-down;
input-enable;
```

El binding compartido `pinctrl/qcom,tlmm-common.yaml` declara expresamente `input-enable: false`, porque el estado de entrada es el comportamiento predeterminado y no debe codificarse como propiedad activa en ese esquema.

Referencias:
- DTS Raphael: https://github.com/GengWei1997/linux/blob/8611da353242a435dacb39444c8d5912eac1d27b/arch/arm64/boot/dts/qcom/sm8150-xiaomi-raphael.dts
- Binding TLMM común: https://github.com/GengWei1997/linux/blob/8611da353242a435dacb39444c8d5912eac1d27b/Documentation/devicetree/bindings/pinctrl/qcom,tlmm-common.yaml
- Binding SM8150: https://github.com/GengWei1997/linux/blob/8611da353242a435dacb39444c8d5912eac1d27b/Documentation/devicetree/bindings/pinctrl/qcom,sm8150-pinctrl.yaml

**Resultado:** la discrepancia `input-enable` no parece ser simplemente un desfase histórico de v7.2: persiste en la rama downstream v7.3 consultada frente al binding común que acompaña a esa misma rama. Es una incompatibilidad de esquema concreta; el significado eléctrico pretendido (entrada por defecto) puede conservarse omitiendo la propiedad, pero no se modifica el DTS distribuido ni se propone un parche sin comprobar el árbol exacto del build y ejecutar validación.

### 17.5. Estado de correlación

| Hallazgo v7.2 | Evidencia downstream v7.3 | Estado |
|---|---|---|
| UFS: cardinalidad de recursos | DTS base declara 2 reg + 2 reg-names y 9 clocks/nombres, como exige el binding | Contraste favorable; corrección entre versiones no demostrada |
| UFS runtime/PHY | Raphael v7.3 desactiva runtime PM por un problema documentado de recuperación del PHY | Riesgo técnico explícito en el árbol posterior |
| Pinctrl `tp_*` | No aparecen en el bloque TLMM de Raphael v7.3 | Ausencia observada; causa/historial no demostrado |
| Pinctrl `input-enable` | Persiste en WCD interrupt state, mientras TLMM common lo declara falso | Incompatibilidad de esquema que persiste en v7.3 |

### 17.6. Siguiente paso seguro

Para cerrar la correlación v7.2 se necesita recuperar una copia verificable de la fuente exacta solicitada por el build histórico (`GengWei1997/linux`, rama `raphael-7.2`, commit indicado por el build). Las referencias públicas actuales no bastan. Si el usuario conserva una copia local del repositorio clonado por el workflow, un bundle Git o el árbol fuente usado para generar el DEB, se podrá validar su HEAD y comparar directamente UFS/pinctrl.

Hasta entonces, usar v7.3 como contraste, no como sustituto. No se ha modificado ningún DTS/DTB, no se instaló ningún paquete Raphael, no se montó ni ejecutó rootfs y el teléfono no se modificó.
