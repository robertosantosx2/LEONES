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

La release `latest` fue publicada el 2026-07-14 y recibió assets 7.2 el 2026-08-19; `kernel-v7.2` fue publicada el 2026-08-19. El nombre `latest` no debe interpretarse como mantenimiento activo ni como garantía de que sus binarios sean la última versión de Linux disponible. SHA-256 de GitHub para los assets 7.2: Debian Server `5ef250ada76f7c133370bf2d3c180e5e1cac40d48e67c3b1c7f35ae80489f1c5`; Debian GNOME `65340f394d41d5edccd158280e47937f3b43f9c744b5a46a02242a83bafbcdc8`; Debian Phosh `3e0470e65e6b47935fa94ae9d9b22180548cd701913a54dbe8c1debdf3169230`. Kernel image DEB `e864b459f5cedc23e754b53cbd815243e8fbcf987751995bdbb3e14d520e6de6`; firmware DEB `54e4886099c5d0a2b3fe8e93808817f6c2c9a4436ba7ebc324cc8502f1fa5b4f`; headers DEB `89f8562f637e95b557cf822ccca2f7d16f75884c1d30e2c2cbb1343e59f0ddd2`; ALSA DEB `f3d4ca05d01a7358f29b6c496d1520e647470ca8772588bcfabaf073ac3093da`. Son los digest publicados por la API de GitHub para los assets, no una verificación local de descargas.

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

## 10. Auditoría ampliada de scripts y workflow

Se fijó el árbol upstream `master` en commit `d84e159c8bdebd0eae5938b466fa7a08ab4a089c` (2026-08-19), que es el último commit de la rama observada.

Hallazgos estáticos adicionales:

- `scripts/12-create-users.sh` establece por defecto `ROOT_PASS=1234` y `USER_PASS=1234`, habilita `PermitRootLogin yes` y `PasswordAuthentication yes`. No es aceptable arrancar esta imagen conectada sin modificar estas políticas y credenciales.
- `.github/workflows/build-system.yml` interpola varios valores de `workflow_dispatch` directamente dentro de bloques `run:` y comandos `curl`. Requiere validación estricta de allowlist y paso mediante variables de entorno; no reutilizar el workflow en un fork expuesto sin corregirlo.
- Las descargas de paquetes kernel usan `curl -sL`, sin `--fail`, sin comprobación de tamaño ni SHA-256 antes de instalar. La verificación posterior de `rootfs.7z` no autentica los paquetes de entrada.
- El job de build usa `continue-on-error: true`; una conclusión global verde puede coexistir con una variante fallida. Hay que inspeccionar cada job y sus artefactos.
- El workflow asigna `contents: write` a nivel de workflow aunque el job principal de build no necesita publicar directamente. Revisar mínimo privilegio y separar publicación.
- `raphael-kernel_build.sh` clona `GengWei1997/linux` por una rama construida a partir del argumento, aplica un parche y descarga `uefi-raphael.config` desde otra rama sin fijar commit ni verificar hash. La build no es reproducible con la información actual.
- `scripts/12-create-users.sh` también activa SSH por contraseña para root. El primer arranque debe considerarse aislado hasta que se endurezca SSH.
- `scripts/13-config-power.sh` enmascara sleep/suspend/hibernate en las variantes de escritorio. Esto puede impedir suspensión real y afectar autonomía/temperatura; medir antes de usar como móvil cotidiano.
- `scripts/07-config-locale.sh` fuerza `Asia/Shanghai` y `zh_CN.UTF-8`; LEONES debe preparar un override de `Europe/Madrid` y locale elegido, no asumir que las variables declaradas en build config cambian esos valores.
- `scripts/11-config-fstab.sh` presupone etiquetas de partición `linux` y `esp`; no aporta un mapa de particiones verificado para el SKU real del teléfono.
- `scripts/17-cleanup.sh` renombra los kernel/initramfs de forma genérica con glob y tolera fallos. Debe validarse que exactamente un kernel y un initramfs fueron producidos antes de crear la imagen final.

La revisión detecta riesgos de seguridad y reproducibilidad, pero no demuestra que todos se exploten en la imagen ya publicada. La prioridad es inspeccionar el rootfs sin ejecutarlo y determinar qué configuraciones se materializaron realmente.

## 11. Dependencia UEFI: Project-Aloha

La imagen UEFI indicada por el README procede de [Project-Aloha/mu_aloha_platforms](https://github.com/Project-Aloha/mu_aloha_platforms), no del repositorio de rootfs.

Hallazgos relevantes:

- El repositorio está activo, con licencia declarada BSD-2-Clause, y recibió actividad/push el 2026-12-14.
- La rama `main` contiene un target específico `Platforms/SurfaceDuo1Pkg/Device/xiaomi-raphael`, con DTB Linux y Android, configuración de pantalla 1080×2340 y datos SMBIOS para Xiaomi K20 Pro / Raphael.
- El README lista Xiaomi K20 Pro (`xiaomi-raphael`) como target Snapdragon 855 con soporte DSDT.
- La release pública que contiene `xiaomi-raphael_NOSB.img` es `2402.86`, publicada el 2024-03-14. Ese binario no debe tratarse como equivalente a una build del código actual.
- La última ejecución de `Build UEFI for selected Device` visible en el historial consultado es de 2026-10-28; el commit actual de `main` observado es posterior. No se ha encontrado una imagen de Raphael de esa revisión actual en un artefacto verificable.
- El workflow `selected_device.yml` ofrece `xiaomi-raphael` como opción manual y llama a `build_device.yml`; el runner de compilación es Ubuntu x86_64. El README advierte expresamente que no se debe compilar UEFI desde el teléfono.

**Decisión:** separar el rootfs Debian del boot firmware. Para futuras pruebas, priorizar una build UEFI reproducible desde el código actual de Project-Aloha, fijada a un SHA y validada en CI; no flashear el asset binario de 2024 ni asumir que la imagen NOSB es segura/compatible con el estado actual del teléfono. La disponibilidad de Secure Boot off tampoco sustituye el análisis del boot chain y las implicaciones de desbloqueo.

Fuentes:
- [Project-Aloha/mu_aloha_platforms](https://github.com/Project-Aloha/mu_aloha_platforms)
- [Target xiaomi-raphael](https://github.com/Project-Aloha/mu_aloha_platforms/tree/main/Platforms/SurfaceDuo1Pkg/Device/xiaomi-raphael)
- [Workflow de compilación por dispositivo](https://github.com/Project-Aloha/mu_aloha_platforms/blob/main/.github/workflows/selected_device.yml)
- [Release histórica 2402.86](https://github.com/Project-Aloha/mu_aloha_platforms/releases/tag/2402.86)

## 13. Kernel package line alternativa: kernel-deb v7.3

La auditoría encontró un repositorio separado y no archivado, `GengWei1997/kernel-deb`, con release `kernel-v7.3` publicada el 2026-10-09. Publica los cuatro paquetes Raphael (imagen, headers, firmware y ALSA). SHA-256 publicados por GitHub:

- `linux-image-xiaomi-raphael.deb`: `81219dccedfdc346911aeaae2e9b60e8fd9b8c13368910df316bcbd582f90787`
- `linux-headers-xiaomi-raphael.deb`: `8aa4a03b256204efec24a053664bcd92d5f3404df18e99fa7922a33e747efc3c`
- `firmware-xiaomi-raphael.deb`: `84aa7b61efd2e2e4ee20db54f491b80afccfbb78ca165e78a4c6a451868a849d`
- `alsa-xiaomi-raphael.deb`: `58d5f60ae6ac23daa9e3f8f520e27c9e4cc95da16cc76fa327bb46ff76646c1a`

Enlaces:
- [Release kernel-v7.3](https://github.com/GengWei1997/kernel-deb/releases/tag/kernel-v7.3)
- [Repositorio kernel-deb](https://github.com/GengWei1997/kernel-deb)

El workflow de rootfs acepta un parámetro `kernel_repository`, por lo que técnicamente puede configurarse para descargar desde `GengWei1997/kernel-deb` con versión `7.3`. Sin embargo, la imagen rootfs preconstruida publicada en `linux-xiaomi-raphael-uefi` integra kernel 7.2. **No mezclar 7.2 rootfs con 7.3 kernel por defecto**: primero se deben inspeccionar los paquetes y verificar compatibilidad de ABI, módulos, firmware, initramfs, DTB y configuración GRUB. La opción de menor incertidumbre para la primera validación offline sigue siendo el conjunto rootfs/kernel 7.2 de la misma release; 7.3 queda como candidato de actualización separado.

## 14. Estado de ejecución y decisión actual

- Rootfs 7.2: assets y digest identificados; todavía no descargados ni verificados localmente.
- Kernel 7.3: paquete alternativo identificado; no se ha demostrado compatibilidad con el rootfs 7.2.
- UEFI: source target Raphael presente en Project-Aloha main; binario público de release es antiguo y no se ha localizado un artefacto reciente verificable de Raphael.
- Teléfono: no conectado, no modificado y no flasheado.
- Próxima tarea autorizada: preparar un manifiesto de artefactos y un plan de inspección offline en MSI. Antes de descargar, comprobar espacio libre y confirmar que el proceso solo lee/descomprime/inspecciona, sin ejecutar scripts del paquete ni de la imagen.

## 12. Fuentes

- Repositorio y README: https://github.com/GengWei1997/linux-xiaomi-raphael-uefi
- Release kernel-v7.2: https://github.com/GengWei1997/linux-xiaomi-raphael-uefi/releases/tag/kernel-v7.2
- Release rootfs: https://github.com/GengWei1997/linux-xiaomi-raphael-uefi/releases/tag/latest
- Mobile-LLMs-ARM: https://github.com/robertosantosx2/LEONES/tree/main/docs/subprojects/Mobile-LLMs-ARM
- Plan de pruebas Mi 9T Pro: https://github.com/robertosantosx2/LEONES/blob/main/docs/subprojects/Mobile-LLMs-ARM/devices/XIAOMI-MI-9T-PRO-TEST-PLAN.md
- Perfil de hardware Mi 9T Pro: https://github.com/robertosantosx2/LEONES/blob/main/hardware/XIAOMI-MI-9T-PRO-6GB.md
