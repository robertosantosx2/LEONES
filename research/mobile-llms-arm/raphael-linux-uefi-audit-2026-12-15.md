# Xiaomi Mi 9T Pro — auditoría de linux-xiaomi-raphael-uefi

**Fecha:** 2026-12-15  
**Proyecto:** LEONES / Mobile-LLMs-ARM  
**Dispositivo objetivo:** Xiaomi Mi 9T Pro, codename `raphael`, Snapdragon 855 / SM8150, Adreno 640, 6 GB RAM declarados.  
**Estado LEONES:** `DISCOVERED` → `SOURCE_VERIFIED` (auditoría documental parcial); **no instalado, no reproducido, no medido ni aceptado**.

## 1. Decisión ejecutiva

Se incorpora `GengWei1997/linux-xiaomi-raphael-uefi` como candidato prioritario de investigación Linux nativo para el Mi 9T Pro. Ofrece imágenes Debian Trixie y Ubuntu Resolute en variantes Server, GNOME y Phosh, además de paquetes de kernel, firmware y ALSA específicos de Raphael.

**No se autoriza el flasheo en esta gate.** El repositorio está archivado y en solo lectura desde el 2026-11-06. Su guía de instalación requiere modificar la tabla de particiones, crear particiones ESP/Linux, sustituir la imagen de arranque y escribir el rootfs. Además, el propio README reconoce que la guía de particionado/instalación está incompleta. La campaña vigente del Mi 9T Pro exige Android sin root y prohíbe modificar bootloader, recovery, particiones, kernel, ROM o firmware. Esta investigación no cambia esa restricción.

## 2. Fuente primaria y procedencia

- Repositorio: https://github.com/GengWei1997/linux-xiaomi-raphael-uefi
- Rama observada: `master`.
- Estado GitHub: archivado el 2026-11-06; repositorio de solo lectura.
- Actividad declarada: 15 commits en el repositorio al auditar la página.
- Release de kernel: https://github.com/GengWei1997/linux-xiaomi-raphael-uefi/releases/tag/kernel-v7.2
- Release de imágenes: https://github.com/GengWei1997/linux-xiaomi-raphael-uefi/releases/tag/latest
- README: https://github.com/GengWei1997/linux-xiaomi-raphael-uefi/blob/master/README.md

La release `kernel-v7.2` fue publicada el 2026-08-19. La release `latest` contiene imágenes rootfs etiquetadas 7.1 y 7.2; el nombre `latest` no debe interpretarse como mantenimiento activo ni como garantía de que sus binarios sean la última versión de Linux disponible.

**Licencia:** no se identificó un archivo LICENSE en la raíz del repositorio durante la inspección. No redistribuir código, imágenes, firmware ni paquetes derivados desde LEONES hasta aclarar la licencia y las obligaciones de cada componente.

## 3. Sistemas e imágenes publicadas

El README enumera:

| Variante | Base | Interfaz | Uso propuesto |
|---|---|---|---|
| `debian-server` | Debian Trixie | Ninguna | Nodo headless/SSH |
| `debian-gnome` | Debian Trixie | GNOME | Escritorio Linux |
| `debian-phosh` | Debian Trixie | Phosh | Interfaz móvil |
| `ubuntu-server` | Ubuntu Resolute | Ninguna | Nodo headless/SSH |
| `ubuntu-gnome` | Ubuntu Resolute | GNOME | Escritorio Linux |
| `ubuntu-phosh` | Ubuntu Resolute | Phosh | Interfaz móvil |

En la release `latest` se observan assets Debian Trixie 7.2 para GNOME y Phosh, además de otros artefactos. Las imágenes GNOME/Phosh rondan 1,6–2,1 GB comprimidas según el asset. No descargar ni instalar hasta disponer de espacio medido, hashes comprobados y una ruta de recuperación revisada.

### Enlaces directos de referencia

- [Debian GNOME 7.2 Trixie](https://github.com/GengWei1997/linux-xiaomi-raphael-uefi/releases/download/latest/rootfs-debian-gnome-7.2-trixie.7z)
- [Debian Phosh 7.2 Trixie](https://github.com/GengWei1997/linux-xiaomi-raphael-uefi/releases/download/latest/rootfs-debian-phosh-7.2-trixie-phosh-core.7z)
- [Release de imágenes y checksums](https://github.com/GengWei1997/linux-xiaomi-raphael-uefi/releases/tag/latest)
- [Release kernel-v7.2](https://github.com/GengWei1997/linux-xiaomi-raphael-uefi/releases/tag/kernel-v7.2)

Estos enlaces son referencias a los assets upstream, no una recomendación de flasheo.

## 4. Hardware declarado por el proyecto

El README declara soporte para:

| Subsistema | Estado upstream declarado | Observación LEONES |
|---|---|---|
| Pantalla / render GPU | Funciona | Falta prueba independiente de GPU y aceleración real |
| Wi-Fi 2,4/5 GHz | Funciona | Falta prueba en el terminal concreto |
| Bluetooth | Funciona | Falta prueba de audio/perfiles |
| Audio | Funciona | Paquete ALSA específico; falta validar micrófono, altavoz y routing |
| Táctil | Funciona | Falta prueba de gestos/suspensión |
| Linterna | Funciona | Falta prueba |
| Batería / RTC | Funciona | Falta caracterizar carga, descarga y sensores |
| USB NCM / OTG | Funciona | Potencial vía de acceso SSH por USB |
| Red celular | **Inconsistente / no aceptada** | Tabla principal marca ❌; FAQ menciona soporte parcial por operadores y otro operador pendiente. Tratar como no soportada hasta reproducir por variante y SIM |

El README contiene afirmaciones de compatibilidad que no equivalen a evidencia LEONES. La contradicción sobre conectividad celular se conserva como incertidumbre, no se resuelve por inferencia.

## 5. Arquitectura de arranque e instalación: riesgos

El procedimiento documentado exige, según README:

1. Bootloader desbloqueado y herramientas ADB/Fastboot.
2. Obtener `rootfs.img` y la imagen UEFI `xiaomi-raphael_NOSB.img`.
3. Crear/modificar particiones ESP y Linux.
4. Ajustar `grub.cfg` con versión de kernel, UUID y número de partición.
5. Montar ESP desde recovery y transferir los ficheros.
6. Escribir la imagen de arranque y la partición Linux mediante Fastboot.
7. Arrancar Linux y ejecutar `grub-install` y `grub-mkconfig`.

El propio README dice que la parte de particionado/instalación no está desarrollada en un tutorial completo. No existe en lo inspeccionado un runbook suficiente para identificar tamaños, límites, respaldo, restauración y recuperación ante bootloop. No ejecutar comandos Fastboot ni operaciones de particionado a partir de esa guía incompleta.

### Riesgo de credenciales

El README publica credenciales predeterminadas compartidas para los usuarios ordinario y root. Una imagen con credenciales conocidas no puede conectarse a una red no confiable tal cual. Antes de cualquier arranque conectado habría que comprobar el mecanismo de primer inicio, cambiar todas las credenciales, desactivar acceso remoto root si procede y restringir SSH a USB/loopback o LAN aislada con autenticación robusta.

### Integridad y cadena de suministro

- La release muestra hashes SHA-256 de algunos assets; deben cotejarse con el archivo descargado y registrarse en un manifiesto local.
- El workflow crea checksums para rootfs, pero la revisión documental no demuestra firma criptográfica de releases ni atestación del proceso de build.
- El workflow de construcción descarga paquetes kernel mediante `curl` y no se observó una verificación criptográfica de esos paquetes antes de usarlos.
- La build matrix usa inputs del workflow en comandos shell; requiere una revisión de inyección/quoting antes de reutilizar el workflow o hacer un fork ejecutable.
- El job de build declara `continue-on-error: true`, por lo que un resultado global del workflow debe inspeccionarse por job y no asumirse como build íntegra.
- La configuración del repositorio de kernel por defecto difiere entre el README y el valor fallback del workflow; hay que fijar explícitamente el repositorio correcto antes de reproducir una build.

Estos son hallazgos de revisión estática, no una auditoría de seguridad exhaustiva ni prueba de explotación.

## 6. Encaje en LEONES Mobile-LLMs-ARM

El candidato encaja con G4 — Linux móvil y embedded — y podría habilitar una ruta alternativa a Android para el Xiaomi:

- Debian Server como primer perfil potencial para nodo headless, SSH, Python, compilación ligera y servicios.
- Debian Phosh como perfil de interfaz móvil después de validar suspensión, consumo, táctil y conectividad.
- Debian GNOME como opción secundaria; su consumo de memoria puede reducir el margen para inferencia en un dispositivo de 6 GB.
- Ubuntu solo tras comprobar diferencias reales frente a Debian y procedencia de los assets.

No asumir que instalar Debian habilita automáticamente aceleración Adreno, Vulkan, OpenCL o Hexagon/HTP. La campaña Android ya observó que Vulkan desde Termux enumeraba `llvmpipe`, no Adreno; Linux nativo requerirá identificar el driver cargado, dispositivo DRM/KGSL, versión Mesa/Freedreno y una prueba real de cómputo/render.

La ruta de inferencia inicial debe ser ARM64 CPU/NEON. Medir GPU únicamente tras demostrar el backend y el dispositivo físico efectivo.

## 7. Gates propuestas (no autorizan modificación del teléfono)

### LNX-R0 — Auditoría estática completa (GitHub primero)
- Fijar SHA exacto de `master`, tags y releases.
- Inspeccionar todos los scripts de build, kernel, rootfs, particionado y boot.
- Revisar workflow, acciones externas, inputs, permisos, fuentes de toolchain y hashes.
- Determinar licencia de kernel, firmware, rootfs y artefactos.
- Comparar assets de release con hashes publicados y metadatos de build.
- Resultado: informe de seguridad/procedencia y lista de bloqueos.

### LNX-R1 — Validación offline de artefactos
- Descargar únicamente al MSI después de confirmar espacio y límites de almacenamiento.
- Verificar SHA-256 publicado, formato, tamaño, estructura de archivo y contenido sin ejecutar scripts.
- Inspeccionar paquetes Debian con herramientas de lectura; revisar kernel, DTB, módulos, firmware y configuración de arranque.
- No conectar el teléfono ni escribir particiones.
- Resultado: inventario de artefactos y manifiesto de hashes.

### LNX-R2 — Compatibilidad de hardware no destructiva
- Revisar si es posible una sesión live/arranque temporal sin escribir almacenamiento persistente; no asumir que el dispositivo/boot chain lo permite.
- Antes de cualquier prueba física, exigir autorización separada, inventario completo, respaldo verificado y plan probado de restauración.
- Si no existe un método temporal/reversible y recuperación fiable, detener la campaña.
- Resultado: decisión GO/NO-GO por variante de imagen.

### LNX-R3 — Benchmark Linux vs Android
Solo después de aprobación explícita y de un arranque Linux seguro:
- mismo modelo/hash, runtime/commit, prompt, contexto y número de hilos;
- TTFT, prefill, decode, RSS, memoria disponible, temperatura y throttling;
- duración y repeticiones;
- prueba de servicios SSH/USB y estabilidad;
- matriz de periféricos y aceleradores con evidencias.

No comparar resultados de distintas configuraciones como si fueran atribuibles únicamente al sistema operativo.

## 8. Criterio de promoción

Estado actual: **SOURCE_VERIFIED / STATIC_AUDIT_PARTIAL**.

No promover a `COMPATIBLE` hasta verificar procedencia/licencia, paquetes, arranque y compatibilidad por SKU. No promover a `REPRODUCED` sin arranque físico documentado. No promover a `MEASURED` sin protocolo NEPENTHES móvil y artefactos primarios. No promover a `ACCEPTED` sin revisión de LEONES y actualización de la autoridad de planificación correspondiente.

## 9. Relación con la campaña vigente del Xiaomi

La campaña del Mi 9T Pro sigue siendo Android sin root y no autoriza cambios de bootloader, recovery, particiones, kernel, ROM o firmware. Este dossier registra una línea Linux nativa exploratoria; no reemplaza ni modifica el plan vigente. Cualquier decisión de instalar o arrancar Linux en el teléfono requiere una autorización humana explícita y una gate de seguridad/reversión aprobada.

## 10. Fuentes

- Repositorio y README: https://github.com/GengWei1997/linux-xiaomi-raphael-uefi
- Release kernel-v7.2: https://github.com/GengWei1997/linux-xiaomi-raphael-uefi/releases/tag/kernel-v7.2
- Release rootfs: https://github.com/GengWei1997/linux-xiaomi-raphael-uefi/releases/tag/latest
- Mobile-LLMs-ARM: https://github.com/robertosantosx2/LEONES/tree/main/docs/subprojects/Mobile-LLMs-ARM
- Plan de pruebas Mi 9T Pro: https://github.com/robertosantosx2/LEONES/blob/main/docs/subprojects/Mobile-LLMs-ARM/devices/XIAOMI-MI-9T-PRO-TEST-PLAN.md
- Perfil de hardware Mi 9T Pro: https://github.com/robertosantosx2/LEONES/blob/main/hardware/XIAOMI-MI-9T-PRO-6GB.md
