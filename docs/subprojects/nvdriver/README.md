# nvdriver — driver NVIDIA experimental para Linux

**Estado LEONES:** submódulo incorporado; auditoría estática inicial completada. No compilado, instalado ni cargado.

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

## Resultado de auditoría estática (2026-11-30)

**NO-GO para sustituir el driver actual, cargar el módulo en el MSI o esperar CUDA funcional.** La revisión del commit fijado encontró:

- La tabla de productos reconoce el PCI ID `10de:25a2` como RTX 3050 Laptop y lo enruta por `Route::BothGsp`; la matriz Ampere/GA107 declara verificación offline, no física.
- El probe PCI de `kernel-open/nvidia/pci_driver.c` termina sin inicializar motores. Existe una ruta opt-in de first-open mediante `runtime_engines=1`, pero el ledger upstream indica `completion_proven: false` y la validación física reportada se limita a GV100/V100; GA107/SM86 no está validado en silicio.
- La tabla PCI usa un selector amplio NVIDIA/display. `pci_target` vacío evita adquirir dispositivos por defecto, pero `pci_target=*` puede competir por GPUs que ya gestiona el driver de producción. **No habilitar `pci_target=*` en el MSI.**
- La ayuda del Makefile aún etiqueta el módulo como diagnóstico, aunque el código contiene una ruta runtime opt-in; esa ayuda no describe por sí sola todo el estado del proyecto. La documentación de guards de kernel (5.15–7.3+) no demuestra build contra el kernel concreto del MSI.

Informe completo, matriz de evidencia y próximos pasos: [GA107 y auditoría de kernel](GA107-KERNEL-AUDIT-2026-11-30.md).

## Alcance e invariantes LEONES

1. Mantener el código y el historial upstream dentro del submódulo; no copiarlo ni relicenciarlo en el repositorio principal.
2. El driver instalado actualmente permanece intacto. Este cambio no modifica paquetes, módulos, initramfs, Secure Boot, configuración del sistema ni estado del dispositivo.
3. No ejecutar `install.sh`, `make modules`, `modprobe`, `rmmod`, DKMS, PCI reset/rebind ni scripts de hardware como parte de esta incorporación o auditoría.
4. Cualquier build local o prueba física requiere una gate específica, revisión de compatibilidad con kernel/GPU, plan de rollback y autorización humana previa.
5. Los resultados se clasificarán por separado: inspección documental, análisis estático, build, tests offline, CI y validación física.

## Licencia y procedencia

La API de GitHub no declara una licencia SPDX para el repositorio y no se encontró un `LICENSE` en la raíz del árbol inspeccionado. `NOTICE.txt` identifica datos derivados del paquete NVIDIA 580.178.04 y la licencia de metadatos de GPU en `licenses/supported-gpus.txt`; también menciona avisos de copyright de cabeceras NVIDIA en el árbol de evidencias. Esto **no equivale a una licencia global clara del proyecto**.

Por tanto, el submódulo conserva upstream sin asumir una licencia para LEONES. Antes de redistribuir/copiar archivos o publicar derivados se requiere aclaración de licencia y revisión de los avisos aplicables.

## Fases y aceptación

- [x] Verificar repositorio, rama y commit upstream.
- [x] Inspeccionar árbol Git recursivo completo y ausencia de submódulos anidados.
- [x] Registrar procedencia, pin, tamaño, límites de evidencia y estado de licencia.
- [x] Añadir submódulo y documentación navegable en LEONES.
- [x] Revisar inicialmente PCI ID, ruta Ampere/GA107, probe, Makefile y guards de kernel.
- [ ] Completar revisión estática del camino GSP-RM/GA107, firmware, MMU, DMA, IRQ y estados de inicialización.
- [ ] Proponer una gate separada para build aislado/CI; MSI solo si es imprescindible y autorizado.
- [ ] Validación física en hardware dedicado/aislado, nunca sobre el GPU primario del MSI sin gate y rollback demostrados.

**Aceptación actual:** incorporación documental, pin reproducible y auditoría estática inicial. No implica compatibilidad, seguridad demostrada, build exitoso, funcionamiento de hardware ni aceptación de producción.
