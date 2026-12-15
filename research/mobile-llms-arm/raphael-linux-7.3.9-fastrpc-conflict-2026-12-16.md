# Raphael Linux 7.3.9 — conflicto FastRPC y aplazamiento seguro de SLPI

**Fecha:** 2026-12-16  
**Estado:** `FAST RPC REBASE CONFLICT ANALYZED / SLPI DEFERRED IN BASELINE`  
**Área:** Qualcomm FastRPC, ADSP Audio PD y SDSP/SLPI Sensors PD.

## 1. Conflicto observado en CI

Al rebasar la rama Raphael sobre Linux 7.3.9, el proceso aplica 34 de los 65 commits y se detiene al aplicar:

- [`31ca223` — use the remote heap for the sensors PD](https://github.com/GengWei1997/linux/commit/31ca22377e36a2924f3582d265434c18bb6ac734)
- Fichero en conflicto: `drivers/misc/fastrpc.c`

El conflicto no es cosmético. La rama stable ya ha evolucionado el soporte de Audio PD y usa `remote_heap_addr`, `remote_heap_size` y `audio_init_mem` para conservar el heap del ADSP. El patch Raphael de SLPI introduce campos y lógica sobre la misma estructura y las mismas rutas de asignación/liberación.

## 2. Cambios upstream que hay que preservar

En Linux 7.3.9:
- `fastrpc_init_reserved_mem()` trata SDSP y ADSP como dominios con región reservada.
- El ADSP guarda `remote_heap_addr` y `remote_heap_size` para el Audio PD estático.
- `fastrpc_init_create_static_process()` reutiliza el heap de Audio PD entre reinicios del daemon.
- `fastrpc_rpmsg_remove()` devuelve a HLOS la región que el ADSP había recibido.

Referencias:
- [FastRPC v7.3.9](https://github.com/gregkh/linux/blob/v7.3.9/drivers/misc/fastrpc.c)
- [Commit stable: initial Audio PD memory pool](https://github.com/gregkh/linux/commit/ab99eaafb0c4b412cfeb895a8cf091626e2bbd86)
- [Commit stable: allocate Audio PD reserved memory in probe](https://github.com/gregkh/linux/commit/827cf4797be48722c06d25771d32a42e1cecfad2)

No se deben eliminar los campos ni la devolución de memoria del ADSP para hacer pasar el rebase.

## 3. Qué aportan los commits Raphael

### 3.1 `31ca223`

- cambia `fastrpc_get_args()` para que Sensors PD use el remote heap aunque exista SID;
- añade la región compartida `fastrpc_mem` y los VMIDs del SDSP en `sm8150.dtsi`;
- habilita `remoteproc_slpi` y fija el firmware `slpi_rp.mbn`;
- asigna la región reservada a los VMIDs en probe y añade una ruta de devolución en remove.

### 3.2 `440c036`

[Commit `440c036` — assign the sensors remote heap only once per boot](https://github.com/GengWei1997/linux/commit/440c0363cb92e1f3b443f2cd629fab06078836e8)

- reconoce que el firmware SM8150 rechaza reasignaciones posteriores con `-EINVAL`;
- conserva la asignación del SDSP a través de reinicios de SLPI;
- deja de devolver la región a HLOS al desmontar el canal;
- elimina los campos `remote_heap_addr/size` que había añadido el commit anterior.

Aplicar `440c036` literalmente sobre v7.3.9 sería incorrecto porque esos campos siguen siendo necesarios para el Audio PD upstream.

## 4. Decisión para la primera integración estable

**Aplazar SLPI/Sensors PD en el baseline v7.3.9.**

La integración CI excluirá explícitamente los commits:
- `31ca22377e36a2924f3582d265434c18bb6ac734`
- `440c0363cb92e1f3b443f2cd629fab06078836e8`

Resultado esperado: excluir explícitamente esos dos commits del patch stack de 65 entradas y rebasar las 63 restantes. Git puede omitir además commits que ya estén presentes en v7.3.9. Se preserva el soporte upstream de Audio PD y `remoteproc_slpi` queda deshabilitado. No se anunciará soporte de acelerómetro, giroscopio, proximidad ni luz a través de SLPI.

Esto es una reducción de alcance intencional para obtener una base estable y comprobable, no una resolución silenciosa del conflicto.

## 5. Trabajo posterior para recuperar sensores

Portar la funcionalidad sobre el helper stable, en una serie independiente:
1. mantener intactos los campos y el ciclo de vida del heap ADSP;
2. cambiar `fastrpc_get_args()` para usar remote heap cuando `pd == SENSORS_PD`;
3. añadir un estado de asignación SDSP independiente del heap ADSP;
4. tratar la asignación única por boot sin interferir con el ADSP;
5. no devolver a HLOS el heap SDSP que TrustZone conserva a través de un remoteproc restart;
6. validar errores SCM, re-probe, restart de SLPI, concurrencia y ausencia de regresiones de Audio PD.

La solución deberá tener pruebas de compilación y pruebas específicas del ciclo de vida remoto. No se debe activar SLPI en DTS antes de integrar esa implementación.

## 6. Efecto sobre la matriz de aceptación

- ADSP/Audio PD: conservar la implementación stable y validar por separado.
- SDSP/SLPI: `DEFERRED`, no funcional en el primer baseline.
- Sensores servidos por SLPI: no soportados hasta completar la serie FastRPC.
- El resto de los 63 commits continúa en la vía de rebase/DT/build.

## 7. CI y trazabilidad

Los PRs #390 y #392 se actualizarán para eliminar esos dos commits mediante un rebase interactivo explícito y registrar sus SHA en el manifiesto. El workflow fallará ante cualquier conflicto inesperado; no utilizará resolución global `ours`/`theirs`.

- [PR #390 — DT validation](https://github.com/robertosantosx2/LEONES/pull/390)
- [PR #392 — ARM64 cross-build](https://github.com/robertosantosx2/LEONES/pull/392)

**Límite:** no se ha probado SLPI ni ningún sensor en el teléfono. Esta decisión evita introducir un cambio de memoria compartida no validado en el kernel base.


## Addendum — ADSP DTS conflict after deferring SLPI

Dropping commit `31ca223` also removes the SLPI-related comment context expected by the later [`40c9b32` — start the ADSP](https://github.com/GengWei1997/linux/commit/40c9b32b9cce96b8e0fe609c5ccfe17d3435aed1) patch. The stable rebase therefore has a second, DTS-only conflict.

The GitHub workflow resolves that one deliberately:
- preserve the rebased Raphael DTS as the base;
- enable `remoteproc_adsp` with `qcom/sm8150/Xiaomi/raphael/adsp.mbn`;
- keep `remoteproc_slpi` disabled and document the deferral;
- omit the `fastrpc_mem` reservation because the Sensors PD FastRPC implementation is deferred.

This retains the ADSP needed for audio without enabling SLPI against an incompatible FastRPC heap implementation. The workflow asserts the ADSP/SLPI states and absence of the unused reserved heap before continuing.
