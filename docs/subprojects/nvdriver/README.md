# nvdriver — driver NVIDIA experimental para Linux

**Estado LEONES:** submódulo incorporado; revisión documental inicial. No compilado, instalado ni cargado.

## Procedencia y pin

- **Upstream:** https://github.com/QuixiAI/nvdriver
- **Submódulo:** [`subprojects/nvdriver`](../../../subprojects/nvdriver)
- **Rama upstream:** `master`
- **Commit fijado:** [`4472b75ccd698fb96b6a3077d283e5a18cd63610`](https://github.com/QuixiAI/nvdriver/commit/4472b75ccd698fb96b6a3077d283e5a18cd63610)
- **Commit upstream consultado:** 2026-11-30; tree completo, no truncado.
- **Tamaño observado del árbol:** 7.570 entradas (7.044 blobs), aproximadamente 458 MB de contenido lógico.

El pin conserva una revisión reproducible. Para actualizarlo se debe revisar el diff upstream y proponer un cambio explícito del gitlink; no se sigue automáticamente `master`.

## Qué declara upstream

El proyecto se presenta como un driver Linux NVIDIA de reemplazo, `#![no_std]` Rust con shim C de kernel, con objetivo de compatibilidad con userspace NVIDIA y soporte de distintas generaciones GPU. Su README declara validaciones físicas principalmente sobre 8× Tesla V100 y soporte offline para otras arquitecturas.

Estas son **declaraciones de upstream**, no verificaciones de LEONES. En particular, el soporte listado para Ampere/RTX 30 no demuestra que una RTX 3050 Laptop (GA107M, SM86) pueda arrancar o funcionar con este módulo en el kernel instalado.

## Alcance e invariantes LEONES

1. Mantener el código y el historial upstream dentro del submódulo; no copiarlo ni relicenciarlo en el repositorio principal.
2. El driver instalado actualmente permanece intacto. Este cambio no modifica paquetes, módulos, initramfs, Secure Boot, configuración del sistema ni estado del dispositivo.
3. No ejecutar `install.sh`, `make modules`, `modprobe`, `rmmod`, DKMS, PCI reset/rebind ni scripts de hardware como parte de esta incorporación.
4. Cualquier build local o prueba física requiere una gate específica, revisión de compatibilidad con kernel/GPU, plan de rollback y autorización humana previa.
5. Los resultados se clasificarán por separado: inspección documental, análisis estático, build, tests offline, CI y validación física.

## Licencia y procedencia

La API de GitHub no declara una licencia SPDX para el repositorio y no se encontró un `LICENSE` en la raíz del árbol inspeccionado. `NOTICE.txt` identifica datos derivados del paquete NVIDIA 580.178.04 y la licencia de metadatos de GPU en `licenses/supported-gpus.txt`; también menciona avisos de copyright de cabeceras NVIDIA en el árbol de evidencias. Esto **no equivale a una licencia global clara del proyecto**.

Por tanto, el submódulo conserva upstream sin asumir una licencia para LEONES. Antes de redistribuir/copiar archivos o publicar derivados se requiere aclaración de licencia y revisión de los avisos aplicables.

## Primera gate — incorporación documental

- [x] Verificar repositorio, rama y commit upstream.
- [x] Inspeccionar árbol Git recursivo completo y ausencia de submódulos anidados.
- [x] Registrar procedencia, pin, tamaño, límites de evidencia y estado de licencia.
- [x] Añadir submódulo y documentación navegable en LEONES.
- [ ] Revisar arquitectura, dependencias, ABI de kernel, compatibilidad y superficie de seguridad.
- [ ] Proponer una gate separada para build offline/CI; MSI solo si es imprescindible y autorizado.

**Aceptación de esta fase:** incorporación documental y pin reproducible. No implica compatibilidad, seguridad demostrada, build exitoso, funcionamiento de hardware ni aceptación de producción.
