# Mobile-Home-Servers — smartphones como servidores domésticos

Estado: arquitectura y protocolos documentados; perfiles de prueba por dispositivo definidos; aceptación física de servicios aún pendiente.

- [Observatorio](../../../web/mobile-home-servers.html) · [Feed](../../../web/data/mobile-home-servers.json) · [Roadmap](ROADMAP.md)
- Complemento de [Mobile-LLMs-ARM](../Mobile-LLMs-ARM/README.md).

## Documentación de ingeniería

- [Arquitectura de despliegue y seguridad](ARCHITECTURE.md): tiers Android/Termux, PRoot, root/chroot y Linux nativo; baseline rootless-first.
- [Matriz de dispositivos](DEVICE-MATRIX.md): A30s, S6 Edge+ y Mi 9T Pro, con separación de evidencias de hardware y de servidor.
- [Protocolo de validación](VALIDATION-PROTOCOL.md): gates G0-G5, métricas, artefactos y criterios de aceptación.
- [Revisión de fuentes externas (2026-12-18)](SOURCE-REVIEW-2026-12-18.md): candidatos, licencias visibles, límites y prioridades de auditoría.
- [Prueba de servicio A30s](DEVICE-TRIAL-A30S.md): reutiliza el Debian 13.8 PRoot ya instalado; no repite bootstrap.
- [Prueba de servicio S6 Edge+](DEVICE-TRIAL-S6-EDGE-PLUS.md): perfil rootless Termux para el SM-G928F exacto.
- [Herramientas ADB de solo lectura](../../../scripts/mobile-home-servers/README.md): inventario y muestreo acotado de métricas desde el host.

## Estado de campañas — 2026-12-18

| Dispositivo | Estado observado | Próximo paso |
|---|---|---|
| Samsung Galaxy A30s SM-A307FN | Termux + SSH y Debian 13.8 ARM64 PRoot observados; sin prueba de servicio LAN o persistencia | Ejecutar G0-G2 del perfil A30s |
| Samsung Galaxy S6 Edge+ SM-G928F | LineageOS 21, Termux + SSH observados; sin prueba de servicio LAN o persistencia | Ejecutar G0-G2 del perfil S6 |
| Xiaomi Mi 9T Pro raphael | Termux fue desinstalado en la limpieza documentada del 2026-12-17 | Diferido; no reinstalar sin autorización explícita |

Las herramientas ADB solo realizan inventario y muestreo desde el host; no instalan ni cambian el dispositivo. No se ha certificado ningún móvil como servidor 24/7.

## Arquitecturas

1. Termux sin root, userland adaptado sobre Android.
2. PRoot-Distro (Debian/Ubuntu/Alpine), userland sin kernel propio.
3. Root + chroot, mayor control y superficie de riesgo; requiere aprobación y recuperación específicas.
4. Linux nativo, mainline o vendor + compatibilidad según dispositivo.
5. postmarketOS, Mobian, Droidian y Ubuntu Touch: validar soporte por variante.

La ruta por defecto es Android + Termux sin root. PRoot es opcional y no equivale a un contenedor con kernel propio. Docker, systemd y persistencia 24/7 no se presuponen.

## Stack Termux de laboratorio

Los comandos de instalación siguientes son referencias de bootstrap, no una instrucción para ejecutarlos sobre dispositivos ya preparados:

```bash
pkg update && pkg upgrade -y
pkg install openssh tmux git curl wget rsync python nodejs cronie termux-services proot-distro -y
passwd
sshd # puerto habitual 8022
```

Debian PRoot:
```bash
proot-distro install debian
proot-distro login debian
apt update && apt install nginx python3 git curl wget tmux -y
```

Usar SSH por claves, cuenta restringida y acceso remoto preferiblemente mediante Tailscale/WireGuard; evitar exponer administración a Internet. Inspeccionar y fijar por commit los scripts externos antes de ejecutarlos.

Servicios potenciales: SSH/tmux/cron/runit, rsync/SFTP, web estática, Nginx/Caddy, FastAPI/Node, MQTT/Mosquitto, Node-RED, Syncthing, backup, ntfy, sensores y edge workloads ligeros. Cada servicio necesita su propio perfil de aceptación.

## Riesgos

Android puede suspender procesos, restringir batería o cambiar networking; PRoot no ofrece kernel/namespace completo. Evaluar temperatura, uptime, storage, USB/red, batería y carga continua. Nunca usar baterías dañadas/hinchadas. No modificar bootloader, ROM, kernel, particiones o firmware como requisito del camino rootless.

## Evidencia

Estados: discovered, pending_review, source_verified, tested, measured, accepted, rejected/archived. Registrar modelo/variante, SoC, RAM, sistema/kernel, runtime, servicios, red, uptime, energía, térmica, protocolo y artefactos. No confundir datos de terceros con mediciones LEONES.

## Fuentes

https://termux.dev/ · https://wiki.termux.com/wiki/Main_Page · https://github.com/termux/proot-distro · https://andronix.app/ · https://postmarketos.org/ · https://mobian.org/ · https://droidian.org/ · https://ubuntu-touch.io/ · https://github.com/romit07/android-home-server · https://github.com/handriss/mobile-home-server · https://github.com/fbratten/android-termux-home-server · https://github.com/myselfshravan/droidvm
