# Xiaomi Mi 9T Pro / raphael — expediente de estado físico, Android y Debian

**Fecha de consolidación:** 2026-12-17  
**Proyecto:** LEONES / Mobile-LLMs-ARM  
**Ficha canónica:** [hardware/XIAOMI-MI-9T-PRO-6GB.md](../../hardware/XIAOMI-MI-9T-PRO-6GB.md)  
**Estado general:** identidad y estado Android/bootloader confirmados; respaldo compartido verificado; firmware EEA objetivo descargado e íntegro; no se ha desbloqueado ni flasheado el teléfono.

## 1. Identidad exacta y software de fábrica

| Campo | Valor | Evidencia / estado |
|---|---|---|
| Modelo comercial | Xiaomi Mi 9T Pro | Confirmado por el usuario y ADB |
| Modelo físico | `M1903F11G` | Confirmado por el usuario |
| Codename | `raphael` | ADB y Fastboot |
| Plataforma | Qualcomm SM8150 / Snapdragon 855 | Identificación del dispositivo |
| GPU | Adreno 640 | Especificación de plataforma; no implica aceleración Linux validada |
| Variante regional | EEA / Europa | `ro.product.mod_device=raphael_eea_global` |
| MIUI instalado | `V12.0.5.0.QFKEUXM` | `ro.build.version.incremental` |
| Android | 10 | Inventario anterior |
| Parche de seguridad | 2021-04-01 | Propiedad Android capturada |
| Cifrado | `ro.crypto.state=encrypted`, `ro.crypto.type=file` | Lectura Android |
| Producto Fastboot | `raphael` | `fastboot getvar product` |

No confundir esta variante EEA con la ROM/firmware Global MIXM, China o Rusia.

## 2. Bootloader, seguridad y vinculación Xiaomi

**Estado observado el 2026-12-17:**

- `fastboot getvar unlocked` → `no`.
- `ro.boot.flash.locked=1`; `ro.boot.vbmeta.device_state=locked`; `verifiedbootstate=green` en la lectura Android previa.
- `fastboot getvar all`: `secure:yes`, `anti:1`, variante `SDM UFS`.
- `fastboot flashing get_unlock_ability` → `1`. Esto indica que el dispositivo permite solicitar el desbloqueo; **no** significa que esté desbloqueado, que la cuenta esté vinculada o que Xiaomi haya concedido autorización.
- No se ha ejecutado `fastboot flashing unlock`, `fastboot oem unlock`, ni ningún comando de escritura.

La pantalla «Estado Mi Unlock» instruye insertar una SIM activa, desactivar Wi-Fi, activar datos móviles, comprobar Internet, iniciar sesión con la Cuenta Mi y pulsar «Añadir cuenta y dispositivo». La transcripción de la pantalla es evidencia de las instrucciones del fabricante, **no** evidencia de que la vinculación ya se haya completado. Pendiente: ejecutar la vinculación siguiendo esas instrucciones y archivar el mensaje exacto que devuelva el teléfono.

El desbloqueo del bootloader borra los datos del dispositivo. No hacerlo sin autorización explícita y sin revisar el respaldo. No volver a bloquear el bootloader mientras se use una ROM/kernel personalizado.

## 3. Firmware EEA requerido para la ruta LineageOS investigada

La guía oficial de LineageOS para `raphael` / Mi 9T Pro EEA consultada exige firmware `V12.5.1.0.RFKEUXM`. El firmware instalado en el teléfono es anterior (`V12.0.5.0.QFKEUXM`).

- Archivo objetivo: `miui_RAPHAELEEAGlobal_V12.5.1.0.RFKEUXM_dd92b7128a_11.0.zip`.
- Fuente de descarga Xiaomi: https://bn.d.miui.com/V12.5.1.0.RFKEUXM/miui_RAPHAELEEAGlobal_V12.5.1.0.RFKEUXM_dd92b7128a_11.0.zip
- MD5 publicado y verificado localmente: `dd92b7128adcd5f733abf6cb654e4713`.
- `unzip -tq`: sin errores de integridad.
- Descarga y extracción en MSI: `$HOME/firmware-raphael-eea/`; los componentes extraídos están bajo `extracted/firmware-update/`.
- Se encontraron 20 componentes de firmware: BTFM, NON-HLOS, abl, aop, cmnlib, cmnlib64, devcfg, dspso, dtbo, hyp, imagefv, km4, logo, qupv3fw, storsec, tz, uefi_sec, vbmeta, xbl y xbl_config.

**Límite:** descargar, verificar y extraer no equivale a instalar. No se ha flasheado ningún componente. No flashear indiscriminadamente los 20 archivos ni inferir particiones/sufijos A/B sin procedimiento oficial específico y revisión previa. La ruta LineageOS no es requisito para Debian PRoot.

Referencias:
- Guía oficial: https://lineageos.github.io/lineage_wiki/devices/raphael/install/variant1/
- Página de dispositivo: https://lineageos.github.io/lineage_wiki/devices/raphael/
- Descargas: https://download.lineageos.org/devices/raphael

## 4. Respaldo de datos compartidos del teléfono

**Destino local MSI:** `/home/ssantos/Android-Backup-raphael-20261217`  
**Tamaño aproximado:** 252 MiB.  
**Integridad:** manifiesto SHA-256 regenerado excluyendo el propio archivo `SHA256SUMS`; la verificación completa terminó con todos los archivos `OK`.

Contenido copiado mediante ADB:
- `DCIM`
- `Pictures`
- `Movies`
- `Download`
- `MIUI/Gallery`
- `MIUI/backup` (vacío salvo metadatos mínimos)

El respaldo **no** es una imagen completa de Android ni incluye datos privados de aplicaciones, bases de datos internas, credenciales o una copia completa de WhatsApp. No asumir respaldo en nube. No se ha hecho una copia integral de las aplicaciones.

## 5. Limpieza Android solicitada y verificada

El usuario confirmó expresamente los siguientes borrados el 2026-12-17:

| Elemento | Resultado |
|---|---|
| `/storage/emulated/0/Music` | Eliminado; la carpeta completa (~17,5 GiB) dejó de existir |
| WhatsApp y datos locales | Paquetes de usuario y carpetas locales eliminados; no quedan paquetes WhatsApp instalados |
| Telegram y datos locales | Paquetes de usuario y carpetas locales eliminados; no quedan paquetes Telegram instalados |
| Termux (`com.termux`) | Desinstalado para usuario 0; datos Android residuales eliminados |
| Termux:API (`com.termux.api`) | Desinstalado para usuario 0 |
| Google Maps (`com.google.android.apps.maps`) | Desinstalado para usuario 0 |
| Navegador Xiaomi (`com.mi.globalbrowser`) | Deshabilitado para usuario 0; no eliminado de la imagen de sistema |
| Google Authenticator | Se conserva instalado; el usuario confirmó que las cuentas ya se transfirieron y cerró esa fase |

La eliminación de WhatsApp se realizó sin copia de seguridad local conocida; no prometer recuperación de chats. Los chats ordinarios de Telegram pueden permanecer en la nube, según el tipo de conversación. No eliminar más aplicaciones ni datos sin orden explícita.

**Nota histórica:** los experimentos Termux/llama.cpp documentados en noviembre de 2026 ocurrieron antes de esta limpieza. Sus resultados históricos no significan que Termux siga instalado.

## 6. Capacidad de almacenamiento y límites del host

Inventario Android posterior a la limpieza:
- `/sdcard/Android/data`: aproximadamente 795 MiB.
- `/sdcard/Android/obb`: residual mínimo.
- Cachés de Galería Xiaomi: aproximadamente 662 MiB, mayoritariamente `gallery_disk_cache/small_size` y `full_size`; se identificaron como caché, no como originales personales. No se copiaron ni se borraron.
- DCIM, Pictures, Movies, Download y MIUI se respaldaron según el apartado anterior.

MSI (`ssantos-msi`): Ubuntu 26.04.1 LTS, ADB y Fastboot 34.0.5 Debian. En la última revisión del 2026-12-17 quedaban aproximadamente 35 GB libres en `/` (97% ocupado), RAM disponible alrededor de 949 MiB y swap 32 GiB parcialmente usada. Revisar espacio y memoria antes de operaciones grandes; no borrar datos del host sin autorización.

## 7. Rutas Debian evaluadas

### Debian PRoot dentro de Android — viable sin desbloquear

Es la ruta de menor riesgo para obtener un entorno de usuario Debian mientras Android sigue siendo el sistema principal:
- No requiere desbloquear bootloader ni root.
- APT y paquetes de usuario Debian, shells, Python, compiladores, Git y servicios de usuario compatibles.
- Comparte el kernel Android; no instala un kernel Debian ni reemplaza Android.
- Hay límites de Android/PRoot: aislamiento y namespaces incompletos, systemd y servicios privilegiados no equivalentes a una instalación Debian convencional, restricciones de procesos/red/energía y acceso al hardware.

Termux fue eliminado por petición del usuario. Su eventual reinstalación para alojar PRoot aún no se ha solicitado ni realizado. No se ha instalado Debian PRoot.

### Debian chroot

Normalmente necesita root para un chroot convencional y no proporciona por sí mismo un kernel Debian. No es la ruta inicial seleccionada.

### Debian nativo / kernel propio

Requiere desbloqueo del bootloader en la ruta investigada y desarrollo/validación del arranque, kernel, Device Tree, firmware, almacenamiento y periféricos. Desbloquear es necesario para la ruta de instalación nativa considerada, pero no suficiente para garantizar que Debian arranque o que todo el hardware funcione.

No se ha instalado Debian nativo, no se ha modificado la tabla de particiones y no se ha arrancado ningún rootfs Debian en el teléfono.

## 8. Herramienta Linux de desbloqueo de terceros — auditoría, no ejecución

Se inspeccionó documentalmente MiForge/MiUnlockTool como posible alternativa Linux. No es herramienta oficial de Xiaomi ni se ha probado su compatibilidad con este teléfono. La revisión de código encontró que su flujo de desbloqueo obtiene datos de sesión/nonce y, tras preparar el token, ejecuta automáticamente `fastboot stage` y `fastboot oem unlock`, operaciones que pueden desbloquear y borrar datos.

**Decisión:** no ejecutar la herramienta tal cual ni introducir credenciales Xiaomi en ella sin auditar todas sus dependencias y el módulo de autenticación. No se ha instalado ni ejecutado MiUnlockTool. No se propone eludir autorización, controles o periodos de espera de Xiaomi. El usuario dispone de Linux; la disponibilidad de una herramienta oficial compatible con Linux no se ha establecido.

## 9. Estado del proyecto Linux 7.3 para Raphael

El objetivo del proyecto es Linux 7.3 funcional, estable, reproducible y mantenible. La base de mantenimiento registrada en LEONES es Linux 7.3.9. La investigación y CI en GitHub ya han cubierto procedencia del port, reconciliación Kconfig, Device Tree/bindings, cross-build ARM64 y empaquetado. Estos resultados no son una prueba de arranque físico.

Antecedentes ya archivados:
- Auditoría UEFI: [raphael-linux-uefi-audit-2026-12-15](raphael-linux-uefi-audit-2026-12-15.md).
- Auditoría offline del kernel/paquetes v7.2: [raphael-linux-7.2-offline-kernel-audit-2026-12-15](raphael-linux-7.2-offline-kernel-audit-2026-12-15.md).
- Trazabilidad de fuente v7.3: [raphael-linux-7.3-source-lineage-2026-12-16](raphael-linux-7.3-source-lineage-2026-12-16.md).
- Matriz de aceptación: [raphael-linux-7.3-acceptance-matrix-2026-12-16](raphael-linux-7.3-acceptance-matrix-2026-12-16.md).
- Handoff de preflight MSI: [raphael-linux-7.3-msi-handoff-2026-12-16](raphael-linux-7.3-msi-handoff-2026-12-16.md).
- PR #407 de CI Device Tree: https://github.com/robertosantosx2/LEONES/pull/407
- PR #392 de cross-build ARM64: https://github.com/robertosantosx2/LEONES/pull/392

**Estado físico:** no se ha desbloqueado el bootloader, no se ha flasheado kernel/DTB/firmware/recovery/ROM, no se ha arrancado Linux y no hay aceptación de hardware. Mantener todos los gates físicos pendientes hasta obtener evidencia reproducible con autorización explícita.

## 10. Acciones pendientes y restricciones

1. Si se desea un Debian utilizable sin desbloqueo, decidir explícitamente la reinstalación de Termux y preparar PRoot sin root, sin tocar particiones.
2. Si se desea Debian nativo, completar primero la vinculación de Cuenta Mi según la pantalla oficial, confirmar cualquier espera impuesta por Xiaomi y revisar el respaldo antes de desbloquear.
3. No ejecutar el desbloqueo hasta recibir autorización explícita; asumir borrado total.
4. Antes de cualquier flasheo, documentar mapa de particiones, slots, firmware exacto, recuperación y procedimiento de retorno. No flashear los 20 componentes por lote.
5. Continuar el kernel 7.3 desde GitHub y reservar MSI para validaciones imprescindibles de bajo impacto.
6. No borrar más datos ni desinstalar otras aplicaciones sin consentimiento explícito.

## 11. Fuentes oficiales y referencias

- LineageOS Raphael: https://lineageos.github.io/lineage_wiki/devices/raphael/
- Instalación variante Mi 9T Pro: https://lineageos.github.io/lineage_wiki/devices/raphael/install/variant1/
- Descargas LineageOS: https://download.lineageos.org/devices/raphael
- Firmware Xiaomi EEA: https://bn.d.miui.com/V12.5.1.0.RFKEUXM/miui_RAPHAELEEAGlobal_V12.5.1.0.RFKEUXM_dd92b7128a_11.0.zip
- Xiaomi Mi Unlock: https://unlock.update.miui.com
- MiForge/MiUnlockTool (tercero no oficial, solo auditado): https://github.com/MiForge/MiUnlockTool
