# nvdriver — auditoría estática de GA107 y kernel

**Fecha:** 2026-11-30  
**Submódulo auditado:** `QuixiAI/nvdriver`  
**Commit upstream fijado:** `4472b75ccd698fb96b6a3077d283e5a18cd63610`  
**Alcance:** lectura de código y documentación en GitHub. Sin build, carga de módulo ni acceso al hardware MSI.

## Dictamen ejecutivo

**NO-GO para compilación/carga en el MSI como driver sustituto o prueba de CUDA.**  
**GO limitado** para continuar revisión documental, análisis estático y preparar una futura compilación aislada que no instale ni cargue el módulo.

La tabla de productos reconoce el PCI ID `10de:25a2` como NVIDIA GeForce RTX 3050 Laptop GPU y lo asigna a `Route::BothGsp`. La matriz clasifica Ampere/GA107 como GSP-RM con HAL/MMU conectados y verificados offline, pero explícitamente no probados en silicio físico. El ledger upstream indica `completion_proven: false`, y limita la validación física reportada a GV100/V100. Esto no demuestra soporte operativo de la RTX 3050 Laptop GA107M.

## Evidencia primaria del código

### 1. Identificación de GPU: reconocida, no validada

- `src/nvidia/src/hardware/generated.rs`: contiene `Product { device: 0x25a2, ..., name: "NVIDIA GeForce RTX 3050 Laptop GPU", route: Route::BothGsp }`.
- `docs/PARITY_AND_UNLOCKS.md`: Ampere `0x17`, GA102–GA107, GSP-RM y MMU V2; estado indicado: wired/Unicorn-verified offline, *untested on physical silicon*.
- La misma matriz solo marca validación física live para GV100 (8× V100-SXM2-32GB).

Interpretación: existe una ruta de selección por familia y una entrada de producto. No hay prueba de arranque, inicialización completa, estabilidad, rendimiento ni CUDA sobre GA107M/SM86.

### 2. Bloqueo funcional explícito en el driver PCI

En `kernel-open/nvidia/pci_driver.c`:

- `nv_rs_probe()` comprueba el parámetro `pci_target` y la admisión del producto.
- Abre una lease PCI y lee registros BAR0 `BOOT0`, `BOOT1` y `BOOT42`.
- Crea el objeto de ownership y registra nodos auxiliares/RM API y hwmon.
- El propio mensaje final del probe es: **“Rust PCI/DMA preparation complete; engine initialization and CUDA unavailable”**.

Por tanto, el probe no equivale a inicialización completa de motores ni a una GPU CUDA utilizable.

### 3. Superficie de vinculación PCI: precaución importante

La tabla `nv_rs_ids` usa vendor NVIDIA `0x10de`, `PCI_ANY_ID` y clase display. No se publica `MODULE_DEVICE_TABLE`, evitando autoload por esa tabla. Además, `pci_target` está vacío por defecto y el código devuelve `-ENODEV` si no coincide.

El código admite explícitamente `pci_target=*` o una lista de BDF. **No utilizar `pci_target=*` en el MSI.** Puede hacer que este driver compita por dispositivos NVIDIA de clase display que actualmente gestiona el driver de producción. Cualquier ensayo futuro debe limitarse a un BDF exacto y solo después de disponer de aislamiento/rollback probado; aun así, no se recomienda enlazarlo al GPU principal del portátil.

### 4. Build y requisitos de kernel

- `Cargo.toml`: Rust edition 2021, `rust-version = "1.100"`.
- `rust-toolchain.toml`: toolchain `1.100.0`, target `x86_64-unknown-none`; kernels con `CONFIG_X86_KERNEL_IBT=y` requieren nightly por `-Z cf-protection=branch`.
- `utils.mk`: toma por defecto headers/output de `/lib/modules/$(uname -r)/build` y auto-detecta IBT en `.config`.
- `docs/KERNEL_COMPAT.md`: documenta guards y patrones para Linux 5.15–7.3+, con fronteras para `vm_flags` (6.3), PCI IRQ (6.10), namespace DMA_BUF (6.13) y hrtimer (6.15).

Esto es evidencia de compatibilidad de código fuente declarada por upstream, no evidencia de build contra el kernel exacto del MSI. Hace falta conocer `uname -r`, disponibilidad de headers y configuración IBT antes de siquiera planificar una compilación aislada.

### 5. Objetivo Makefile

El Makefile raíz declara el módulo implementado como `nvidia_rs` y el mensaje de ayuda lo describe como **diagnostic module (no GPU/CUDA support)**. La instalación exige `INSTALL_MOD_PATH` de staging y rechaza `/`, pero esa salvaguarda no hace segura una carga en hardware.

No ejecutar `install.sh`, `make modules`, `make modules_install`, `modprobe`, `rmmod`, DKMS, PCI reset/rebind ni scripts de hardware durante esta fase.

## Matriz de evidencia

| Área | Estado | Evidencia / límite |
|---|---|---|
| PCI ID RTX 3050 Laptop 10de:25a2 | Reconocido en código | Tabla generada de productos |
| Ruta Ampere / GA107 GSP-RM | Conectada, verificación offline | Matriz upstream; no silicio |
| SM86 / GA107M en hardware | No demostrado | Sin validación física upstream reportada |
| Inicialización completa de motores | No disponible en probe | Mensaje explícito en `pci_driver.c` |
| CUDA en esta etapa del módulo | No disponible | Mensaje explícito en `pci_driver.c` y Makefile |
| ABI/kernel MSI | Pendiente | Requiere versión/configuración/headers exactos |
| CI upstream / pruebas offline | No equivale a hardware | No eleva la clasificación a validado físicamente |
| Carga en MSI | Bloqueada | Riesgo de competir con el driver actual |

## Próximas fases seguras

1. **GitHub:** continuar inspección estática del camino GSP-RM Ampere/GA107, carga de firmware, MMU V2, BARs, DMA, interrupciones y estados de inicialización; registrar dependencias faltantes y puntos TODO/early-return.
2. **GitHub:** revisar workflows y scripts para separar tests host/Unicorn/QEMU de cualquier test que requiera privilegios, dispositivo PCI o módulo cargado.
3. **MSI, solo si resulta imprescindible:** primero recopilar versión exacta de kernel, headers disponibles y configuración IBT mediante lectura; no instalar, descargar ni modificar nada.
4. **Build aislado futuro:** únicamente en entorno desechable/VM o staging, sin `modules_install` al sistema ni carga de módulo. Requiere una gate separada y autorización explícita.
5. **Hardware futuro:** no usar el GPU primario del MSI como primer objetivo. Exigir dispositivo de prueba aislado, BDF específico, driver de producción recuperable y plan de rollback validado.

## Fuentes upstream

- [PCI probe y tabla de IDs](https://github.com/QuixiAI/nvdriver/blob/4472b75ccd698fb96b6a3077d283e5a18cd63610/kernel-open/nvidia/pci_driver.c)
- [Matriz de GPU y validación física](https://github.com/QuixiAI/nvdriver/blob/4472b75ccd698fb96b6a3077d283e5a18cd63610/docs/PARITY_AND_UNLOCKS.md)
- [Tabla de productos generada](https://github.com/QuixiAI/nvdriver/blob/4472b75ccd698fb96b6a3077d283e5a18cd63610/src/nvidia/src/hardware/generated.rs)
- [Makefile](https://github.com/QuixiAI/nvdriver/blob/4472b75ccd698fb96b6a3077d283e5a18cd63610/Makefile)
- [Compatibilidad de kernel](https://github.com/QuixiAI/nvdriver/blob/4472b75ccd698fb96b6a3077d283e5a18cd63610/docs/KERNEL_COMPAT.md)
- [Ledger de paridad](https://github.com/QuixiAI/nvdriver/blob/4472b75ccd698fb96b6a3077d283e5a18cd63610/reports/parity-ledger.json)

**Conclusión:** mantener nvdriver como referencia experimental fijada en LEONES. No cambiar el driver NVIDIA del MSI ni intentar CUDA con este módulo en su estado/documentación auditados.
