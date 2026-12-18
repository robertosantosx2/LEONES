# Roadmap Mobile-Home-Servers

## Checkpoint documental — 2026-12-18

- [x] Observatorio/feed, HTML autónomo y prospección GitHub/Reddit (#460).
- [x] Arquitectura rootless-first, seguridad, tiers y límites Android (#468).
- [x] Matriz preliminar de candidatos A30s, S6 Edge+ y Mi 9T Pro (#469).
- [x] Protocolo G0-G5, métricas y artefactos de validación (#470).
- [x] Revisión inicial de cinco proyectos externos, con límites de licencia y evidencia (#471).

Este checkpoint cierra la base documental, no la validación del hardware. Ningún móvil queda certificado como servidor 24/7.

## Siguiente fase — pruebas rootless controladas

- [ ] **G0 / A30s:** revalidar identidad, estado de batería, almacenamiento, Android y conectividad; no-root.
- [ ] **G1 / A30s:** Termux + SSH por clave + HTTP estático + transferencia con checksum.
- [ ] **G2 / A30s:** pantalla apagada, idle/Doze, Wi-Fi reconnect, proceso detenido y tres ciclos de reinicio.
- [ ] **G0-G2 / S6 Edge+:** repetir el mismo perfil; revisar batería y limitaciones del kernel 3.10.108.
- [ ] **Mi 9T Pro:** confirmar estado Android actual y aplicar el mismo perfil solo cuando el inventario esté actualizado.
- [ ] Guardar logs, environment.json, healthchecks, métricas y checksums por ejecución.

## Fase de servicios y operación

- [ ] Elegir un primer servicio doméstico de bajo riesgo (SSH/SFTP y web/API ligera).
- [ ] Evaluar MQTT/Node-RED y Syncthing por separado; no asumir que el éxito del perfil básico valida estos servicios.
- [ ] Definir backup, restore, actualizaciones, rollback, monitorización y recuperación tras pérdida de red.
- [ ] Auditar estáticamente scripts y dependencias de cada proyecto externo antes de reutilizarlos.

## Fase de medición y comparación

- [ ] Campaña sostenida de 8 h y posteriormente 24 h para el perfil seleccionado, con muestreo térmico, memoria, batería y disponibilidad.
- [ ] Medición energética calibrada si se pretende informar W o Wh.
- [ ] Comparativa con Raspberry Pi/x86 bajo el mismo servicio, dataset, red y cliente.
- [ ] Publicar resultados PASS/FAIL/INCONCLUSIVE y conservar también los fallos.

## Integraciones

- [ ] Mobile-LLMs-ARM: compartir identidad y hardware sin mezclar inferencia con server suitability.
- [ ] NEPENTHES: reutilizar protocolo de métricas si procede.
- [ ] REDIL: definir contrato de nodo y health checks solo después de aceptar un perfil físico.
- [ ] Atlas: mantener descubrimiento y curación separados de recomendación o aprobación.

## Riesgos y límites

- Android puede terminar procesos; wake locks y exclusiones de batería no demuestran uptime.
- PRoot no es un kernel ni un contenedor completo; Docker no se presupone.
- Root/chroot y Linux nativo requieren evaluación y autorización separadas.
- No usar baterías dañadas/hinchadas; detener una prueba ante temperatura o comportamiento anormal.
- No realizar unlock, root, recovery, particionado, kernel/ROM/firmware flashing dentro de esta hoja de ruta sin autorización explícita y recuperación verificada.
