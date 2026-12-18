# Roadmap Mobile-Home-Servers

## Checkpoint documental — 2026-12-18

- [x] Observatorio/feed, HTML autónomo y prospección GitHub/Reddit (#460).
- [x] Arquitectura rootless-first, seguridad, tiers y límites Android (#468).
- [x] Matriz preliminar de candidatos A30s, S6 Edge+ y Mi 9T Pro (#469).
- [x] Protocolo G0-G5, métricas y artefactos de validación (#470).
- [x] Revisión inicial de cinco proyectos externos, con límites de licencia y evidencia (#471).
- [x] Herramientas ADB read-only y muestreo acotado de métricas (#473).
- [x] Perfil de servicio rootless A30s sobre el PRoot ya existente (#474).
- [x] Perfil de servicio rootless S6 Edge+ / SM-G928F (#475).

Este checkpoint cierra arquitectura, instrumental y planes de prueba. **No cierra la validación física**: ningún teléfono está aceptado como servidor 24/7.

## Próxima ejecución — A30s primero

- [ ] G0: ejecutar auditoría ADB de solo lectura y revisar batería, temperatura, RAM y almacenamiento.
- [ ] G1: verificar SSH/SFTP y transferencia ida/vuelta con SHA-256, reutilizando Termux/PRoot ya instalados.
- [ ] G2: probar HTTP temporal desde Debian PRoot solo si Python ya está disponible; comprobar acceso LAN y detener el proceso al terminar.
- [ ] G3: smoke de 30 minutos con muestreo; después 8 horas si no hay anomalías.
- [ ] G4: pantalla apagada/Doze, reconexión Wi-Fi, muerte/reinicio del proceso y tres ciclos de reinicio supervisados.
- [ ] G5: 24 horas solo después de superar los gates anteriores y confirmar seguridad térmica/energética.

## Segunda campaña — S6 Edge+ (SM-G928F)

- [ ] Revalidar G0 actual; los datos históricos de memoria/temperatura no sustituyen la lectura presente.
- [ ] Ejecutar SSH/SFTP + checksum y HTTP temporal en Termux, sin instalar paquetes en preflight.
- [ ] Medir pantalla apagada/Doze, reconexión Wi-Fi, recuperación y estabilidad 8/24 horas.
- [ ] Tratar el kernel 3.10.108 y el estado de batería como riesgos a medir, no como conclusiones anticipadas.

## Mi 9T Pro — diferido y protegido

- [ ] Mantener el expediente raphael y la campaña Linux 7.3 separados de Mobile-Home-Servers.
- [ ] No reinstalar Termux: fue desinstalado en la limpieza del 2026-12-17.
- [ ] No root, unlock, recovery, flash, ROM, kernel ni firmware sin autorización explícita y plan de recuperación.
- [ ] Reabrir campaña rootless solo tras autorización del usuario para reinstalar el entorno.

## Operación y servicios adicionales

- [ ] Tras aceptar SSH/SFTP + HTTP, seleccionar un solo servicio de mayor estado (MQTT, Node-RED o Syncthing) y validar su perfil por separado.
- [ ] Definir backup/restore, actualización, rollback, monitorización y recuperación de red.
- [ ] Auditar scripts y dependencias externos antes de reutilizarlos.

## Medición y comparación

- [ ] Campaña sostenida de 8 h y luego 24 h para cada perfil elegido, conservando fallos e interrupciones.
- [ ] Medición energética calibrada si se pretenden publicar W o Wh.
- [ ] Comparativa con Raspberry Pi/x86 bajo el mismo servicio, dataset, red y cliente.
- [ ] Publicar PASS/FAIL/INCONCLUSIVE con entorno, versiones, comandos, hashes y artefactos.

## Integraciones

- [ ] Mobile-LLMs-ARM: compartir identidad/hardware sin mezclar inferencia con server suitability.
- [ ] NEPENTHES: reutilizar métricas tras una campaña reproducible.
- [ ] REDIL: definir contrato de nodo y health checks solo después de aceptar un perfil físico.
- [ ] Atlas: mantener descubrimiento y curación separados de recomendación o aprobación.

## Riesgos y límites

- Android puede terminar procesos; wake locks y exclusiones de batería no demuestran uptime.
- PRoot no es un kernel ni un contenedor completo; Docker no se presupone.
- Root/chroot y Linux nativo requieren evaluación y autorización separadas.
- No usar baterías dañadas/hinchadas; detener una prueba ante temperatura o comportamiento anormal.
- Los scripts ADB de este proyecto son read-only y muestrean desde el host; no sustituyen la observación manual de la salud física de la batería.
