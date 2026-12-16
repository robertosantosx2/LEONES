# Raphael Linux 7.3 — reconciliación de configuración y empaquetado

**Fecha:** 2026-12-16  
**Estado:** `STATIC_CONFIG_MISMATCH_FOUND / GITHUB_ACTIONS_KCONFIG_GATE_PASS`  
**Método:** revisión de fuentes fijadas en GitHub; la verificación Kconfig se ejecuta en GitHub Actions. No se usa el MSI ni se modifica el teléfono.

## Hallazgos

La rama `GengWei1997/linux:raphael-v7.3.0` fija el fragmento específico de placa en:

- `arch/arm64/configs/sm8150-xiaomi-raphael.config`
- Kernel source SHA: `8611da353242a435dacb39444c8d5912eac1d27b`

El repositorio de empaquetado `GengWei1997/kernel-deb`, commit `28408edb7e26a7a7797db98de7f1fe4fbd6a1c2c`, mantiene un `raphael.config` compartido entre varias plataformas. En su sección Raphael declara:

| Función | Fragmento del empaquetador | Fragmento específico Raphael |
|---|---|---|
| Panel | `CONFIG_DRM_PANEL_SAMSUNG_AMS639RQ08=m` | `CONFIG_DRM_PANEL_SAMSUNG_EA8076=y` |
| Amplificador | `CONFIG_SND_SOC_TFA9872=m` | `CONFIG_SND_SOC_TFA9874=m` |
| Goodix GTx8 | `CONFIG_TOUCHSCREEN_GOODIX_GTX8=m` | `CONFIG_TOUCHSCREEN_GOODIX_GTX8=m` |

El DTS de la rama actual declara `samsung,ea8076` y `nxp,tfa9874`. Por ello los símbolos AMS639RQ08/TFA9872 del fragmento antiguo no son una configuración coherente para el DTS actual. El símbolo Goodix sí coincide.

La ejecución correcta de CI (con el merge_config ejecutado desde el árbol kernel) confirmó los tres símbolos críticos:
- `CONFIG_DRM_PANEL_SAMSUNG_EA8076=y`
- `CONFIG_SND_SOC_TFA9874=m`
- `CONFIG_TOUCHSCREEN_GOODIX_GTX8=m`

También identificó cinco contradicciones adicionales entre el fragmento de placa y el fragmento genérico del empaquetador:

| Símbolo | Raphael | Empaquetador |
|---|---:|---:|
| `CONFIG_LEDS_CLASS_FLASH` | `m` | `y` |
| `CONFIG_LOCALVERSION` | `-raphael` | `-sm8150` |
| `CONFIG_QCOM_OCMEM` | `y` | `n` |
| `CONFIG_ZRAM` | `y` | `m` |
| `CONFIG_ZSMALLOC` | `y` | `m` |

La configuración específica de Raphael se mantiene como fuente canónica; no se deben importar esos cinco valores del fragmento genérico sin revisar su impacto.

## Problema adicional de selección de fuente

El script de empaquetado clona usando:

```sh
git clone https://github.com/GengWei1997/linux.git --branch raphael-$1 --depth 1 linux
```

Con el input `7.3`, el nombre solicitado es `raphael-7.3`. La fuente de referencia auditada es `raphael-v7.3.0`. La receta debe usar una referencia explícita y registrar el SHA resuelto; no debe inferir el nombre de rama concatenando la versión.

El script también copia el fragmento a `arch/arm64/configs/` y llama a `make ... defconfig raphael.config`. La receta canónica documentada por el propio fragmento del árbol Raphael usa tres pasos separados: `defconfig`, `scripts/kconfig/merge_config.sh` y `olddefconfig`. La ejecución CI de esta PR comprobará ese camino explícito en lugar de dar por válida la invocación histórica.

## Validación automatizada añadida

El workflow independiente `Raphael Linux v7.3 config reconciliation`:

1. Comprueba el SHA exacto del kernel fork.
2. Descarga el fragmento histórico de empaquetado desde un commit fijado.
3. Genera `.config` desde `defconfig`.
4. Fusiona el fragmento específico Raphael mediante `merge_config.sh` y ejecuta `olddefconfig`.
5. Verifica los símbolos críticos EA8076, TFA9874 y Goodix GTX8.
6. Publica el `.config`, el diff de configuración y una tabla de símbolos contradictorios como artefacto CI.

La comparación es informativa respecto al fragmento histórico del empaquetador; no modifica ni reescribe ese repositorio externo. Esta validación no compila el kernel ni demuestra funcionamiento en hardware.

## Fuentes

- [Kernel Raphael, configuración de placa](https://github.com/GengWei1997/linux/blob/8611da353242a435dacb39444c8d5912eac1d27b/arch/arm64/configs/sm8150-xiaomi-raphael.config)
- [Kernel Raphael, DTS](https://github.com/GengWei1997/linux/blob/8611da353242a435dacb39444c8d5912eac1d27b/arch/arm64/boot/dts/qcom/sm8150-xiaomi-raphael.dts)
- [Kernel-deb, fragmento histórico](https://github.com/GengWei1997/kernel-deb/blob/28408edb7e26a7a7797db98de7f1fe4fbd6a1c2c/raphael.config)
- [Kernel-deb, script de empaquetado](https://github.com/GengWei1997/kernel-deb/blob/28408edb7e26a7a7797db98de7f1fe4fbd6a1c2c/raphael-kernel_build.sh)
- [Auditoría de procedencia 7.3](raphael-linux-7.3-build-provenance-audit-2026-12-16.md)

## Límites

No se ha instalado ningún paquete Raphael, no se ha arrancado el kernel y no se ha modificado el teléfono. El estado de funcionalidad de cada subsistema sigue pendiente de pruebas físicas autorizadas por separado.


## Resultado del gate

La auditoría Kconfig de la rama fuente v7.3.0 pasa con el procedimiento correcto. La configuración integrada sobre stable v7.3.9 se valida además en el cross-build independiente [PR #392](https://github.com/robertosantosx2/LEONES/pull/392), que comprueba los símbolos de pantalla, audio, Goodix, remoteproc, FastRPC, UFS y Wi-Fi.


## Estado del baseline estable

La auditoría de fragmentos Kconfig se ejecutó en GitHub Actions sobre la fuente Raphael fijada y pasó en run #5. Este resultado valida la fusión y los símbolos críticos del fragmento de placa; no es una compilación del kernel ni una prueba de hardware. El cross-build sobre stable v7.3.9 se sigue registrando por separado en PR #392.
