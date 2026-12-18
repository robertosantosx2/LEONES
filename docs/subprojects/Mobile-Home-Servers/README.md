# Mobile-Home-Servers — smartphones como servidores domésticos

Estado: investigación y prospección diaria; arquitectura y gates documentados; validación física de servicios pendiente.

- [Observatorio](../../../web/mobile-home-servers.html) · [Feed](../../../web/data/mobile-home-servers.json) · [Roadmap](ROADMAP.md)
- Complemento de [Mobile-LLMs-ARM](../Mobile-LLMs-ARM/README.md).

## Documentación de ingeniería

- [Arquitectura de despliegue y seguridad](ARCHITECTURE.md): tiers Android/Termux, PRoot, root/chroot y Linux nativo; baseline rootless-first.
- [Matriz de dispositivos](DEVICE-MATRIX.md): A30s, S6 Edge+ y Mi 9T Pro, con separación de evidencias de hardware y de servidor.
- [Protocolo de validación](VALIDATION-PROTOCOL.md): gates G0-G5, métricas, artefactos y criterios de aceptación.
- [Revisión de fuentes externas (2026-12-18)](SOURCE-REVIEW-2026-12-18.md): candidatos, licencias visibles, límites y prioridades de auditoría.

## Arquitecturas

1. Termux sin root, userland adaptado sobre Android.
2. PRoot-Distro (Debian/Ubuntu/Alpine), userland sin kernel propio.
3. Root + chroot, mayor control y superficie de riesgo; requiere aprobación y recuperación específicas.
4. Linux nativo, mainline o vendor + compatibilidad según dispositivo.
5. postmarketOS, Mobian, Droidian y Ubuntu Touch: validar soporte por variante.

La ruta por defecto es Android + Termux sin root. PRoot es opcional y no equivale a un contenedor con kernel propio. Docker, systemd y persistencia 24/7 no se presuponen.

## Stack Termux de laboratorio

```bash
pkg update && pkg upgrade -y
pkg install openssh tmux git curl wget rsync python nodejs cronie termux-services proot-distro -y
passwd
sshd # puerto habitual 8022
ip addr show wlan0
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
