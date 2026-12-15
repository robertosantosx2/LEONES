# Raphael Linux 7.3 — auditoría de build, configuración y procedencia Debian

**Fecha:** 2026-12-16  
**Estado:** `HISTORICAL_CI_BUILD_FOUND / CURRENT_REPRODUCIBILITY_UNRESOLVED`  
**Método:** revisión de repositorios, commits, release, workflow y logs públicos de GitHub. Sin MSI ni teléfono.

## 1. Repositorio de empaquetado y ejecución histórica

Repositorio: [GengWei1997/kernel-deb](https://github.com/GengWei1997/kernel-deb)  
Rama: [`7.3`](https://github.com/GengWei1997/kernel-deb/tree/7.3)  
HEAD observado: [`28408edb7e26a7a7797db98de7f1fe4fbd6a1c2c`](https://github.com/GengWei1997/kernel-deb/commit/28408edb7e26a7a7797db98de7f1fe4fbd6a1c2c)

GitHub registra un workflow manual de compilación completado con éxito:
- Run #111: [38729836106](https://github.com/GengWei1997/kernel-deb/actions/runs/38729836106)
- Commit del repositorio de empaquetado: `28408edb7e26a7a7797db98de7f1fe4fbd6a1c2c`
- Job `build-kernel`: success
- Artifact `kernel-packages-v7.3`: 324.111.797 bytes
- La ejecución publicó/actualizó los cuatro paquetes Debian en la release `kernel-v7.3`.

El log demuestra que el fragmento `raphael.config` se fusionó con la configuración base y que se generaron paquetes. No registra el SHA exacto del repositorio de kernel que fue clonado. Por tanto, el run es evidencia de una build histórica exitosa, pero no es una receta reproducible que identifique la fuente exacta.

## 2. Discrepancia de nombre de rama en el workflow actual

El workflow `.github/workflows/编译kernel.yml` usa `kernel_version=7.3` por defecto y llama a:

```sh
bash raphael-kernel_build.sh 7.3
```

El script `raphael-kernel_build.sh` construye la referencia así:

```sh
git clone https://github.com/GengWei1997/linux.git --branch raphael-$1 --depth 1 linux
```

Con el input `7.3`, el script solicita `raphael-7.3`. Sin embargo, las referencias visibles actualmente en `GengWei1997/linux` son `master` y `raphael-v7.3.0`; no aparece `raphael-7.3`.

La build histórica #111 terminó en success, pero eso no demuestra que la referencia que solicita el script siga existiendo hoy ni fija el SHA que usó aquella ejecución. El flujo actual no debe declararse reproducible hasta corregir la selección de referencia y registrar el SHA resuelto en el log y en el manifiesto de artefactos.

## 3. Diferencia entre la configuración de empaquetado y la configuración del kernel

El repositorio `kernel-deb` contiene `raphael.config` (1.632 líneas) con fragmentos y opciones de varias plataformas, no un fragmento mínimo aislado para Raphael. Entre otros, incluye secciones para Xiaomi Pad 5, POCO X3 Pro, OnePlus 7 Pro y Google Pixel 4.

En ese fichero se observan:
- `CONFIG_DRM_PANEL_SAMSUNG_AMS639RQ08=m`
- `CONFIG_SND_SOC_TFA9872=m`
- `CONFIG_TOUCHSCREEN_GOODIX_GTX8=m`
- `CONFIG_QCOM_Q6V5_ADSP=n`

En cambio, la configuración específica del árbol `GengWei1997/linux:raphael-v7.3.0` (`arch/arm64/configs/sm8150-xiaomi-raphael.config`, 407 líneas) declara:
- `CONFIG_DRM_PANEL_SAMSUNG_EA8076=y`
- `CONFIG_SND_SOC_TFA9874=m`
- `CONFIG_TOUCHSCREEN_GOODIX_GTX8=m`

El DTS final de esa rama utiliza `samsung,ea8076` y `nxp,tfa9874`, y habilita el nodo ADSP. La configuración de empaquetado, por tanto, no coincide con los símbolos específicos de panel/amplificador del árbol Raphael actual; además, `QCOM_Q6V5_ADSP=n` debe reconciliarse con el nodo ADSP habilitado.

El log de la ejecución #111 confirma que el fragmento `raphael.config` redefinió AMS639RQ08 y TFA9872. Esto es evidencia de qué opciones introdujo el fragmento en aquella ejecución, no evidencia de que el kernel resultante tuviera un panel o amplificador funcional. Se requiere comparar el `.config` final del artefacto con el DTS y con los drivers compilados.

## 4. Línea temporal y procedencia

- Release `kernel-v7.3`: publicada el 2026-10-09; sus assets fueron actualizados el 2026-10-15.
- Run #111 de `kernel-deb`: 2026-10-15.
- Repositorio actual `GengWei1997/linux`: GitHub registra creación el 2026-11-06.
- HEAD actual de `raphael-v7.3.0`: commit `8611da353242a435dacb39444c8d5912eac1d27b`, fechado 2026-11-10.

La fuente actual no puede atribuirse automáticamente a los paquetes publicados en octubre. El historial/log de la build no conserva el SHA de kernel que fue compilado; la relación entre el artefacto de octubre y la rama visible en noviembre queda sin resolver. Solicitar o recuperar el commit exacto, la configuración final y los manifiestos de esa build antes de tratar esos DEB como producto reproducible de la rama actual.

El HEAD actual del kernel fork aparece sin firma verificada y GitHub no devuelve Check Runs para ese SHA. El run #111 pertenece al repositorio de empaquetado y no certifica el commit actual de kernel.

## 5. Digests de los paquetes publicados

GitHub publica estos digests SHA-256 en los assets de la release:
- `linux-image-xiaomi-raphael.deb`: `81219dccedfdc346911aeaae2e9b60e8fd9b8c13368910df316bcbd582f90787`
- `linux-headers-xiaomi-raphael.deb`: `8aa4a03b256204efec24a053664bcd92d5f3404df18e99fa7922a33e747efc3c`
- `firmware-xiaomi-raphael.deb`: `84aa7b61efd2e2e4ee20db54f491b80afccfbb78ca165e78a4c6a451868a849d`
- `alsa-xiaomi-raphael.deb`: `58d5f60ae6ac23daa9e3f8f520e27c9e4cc95da16cc76fa327bb46ff76646c1a`

Fuente: [release kernel-v7.3](https://github.com/GengWei1997/kernel-deb/releases/tag/kernel-v7.3).

Los digests permiten verificar integridad de los bytes descargados, no identidad del autor, firma, procedencia de la fuente ni reproducibilidad. No se encontró una atestación criptográfica de build vinculada al SHA del kernel.

## 6. Warnings no fatales del run #111

El log contiene, entre otros:
- redefiniciones de `NLS_ASCII` y `FB_EFI` al procesar la configuración;
- advertencia de `dpkg-architecture` por diferencia entre `aarch64-linux-gnu` y `aarch64-unknown-linux-gnu`;
- variable `data` sin usar en `sound/soc/qcom/sm8150.c`;
- advertencia de reapertura del pipe de jobserver.

El job terminó en success. Estos warnings deben conservarse y clasificarse; no convierten por sí solos el build en fallido, pero tampoco deben desaparecer del expediente.

## 7. Acciones necesarias para reproducibilidad

1. Fijar `KERNEL_REPOSITORY`, `KERNEL_REF` y `KERNEL_SHA`; no derivar el ref con concatenación de texto.
2. Hacer que el script imprima `git remote -v`, `git rev-parse HEAD`, `git describe --always --dirty` y estado del árbol.
3. Usar un fragmento de configuración único y específico de Raphael, alineado con los compatibles del DTS final.
4. Archivar el `.config` final y el resultado de `scripts/diffconfig` frente a la base.
5. Validar que el panel EA8076, TFA9874, Goodix GTX8, ADSP, UFS y Type-C están habilitados con los símbolos esperados.
6. Registrar hashes de kernel, DTB, módulos, firmware y paquetes; adjuntar SBOM/manifiesto y atestación cuando sea posible.
7. Repetir la build en CI desde un SHA fijado y comparar hashes/metadata de los artefactos.
8. No publicar una nueva release hasta que la procedencia y la configuración final estén reconciliadas.

## 8. Referencias primarias

- [Workflow kernel-deb 7.3](https://github.com/GengWei1997/kernel-deb/blob/7.3/.github/workflows/%E7%BC%96%E8%AF%91kernel.yml)
- [Script de empaquetado](https://github.com/GengWei1997/kernel-deb/blob/7.3/raphael-kernel_build.sh)
- [Fragmento de empaquetado raphael.config](https://github.com/GengWei1997/kernel-deb/blob/7.3/raphael.config)
- [Configuración del árbol kernel Raphael](https://github.com/GengWei1997/linux/blob/raphael-v7.3.0/arch/arm64/configs/sm8150-xiaomi-raphael.config)
- [DTS Raphael](https://github.com/GengWei1997/linux/blob/raphael-v7.3.0/arch/arm64/boot/dts/qcom/sm8150-xiaomi-raphael.dts)
- [Run #111 y logs](https://github.com/GengWei1997/kernel-deb/actions/runs/38729836106)
- [Release y digests](https://github.com/GengWei1997/kernel-deb/releases/tag/kernel-v7.3)
- [HEAD de kernel Raphael](https://github.com/GengWei1997/linux/commit/8611da353242a435dacb39444c8d5912eac1d27b)

**Conclusión:** existe una build Debian histórica exitosa y una rama Raphael v7.3 técnicamente extensa, pero no se ha demostrado que los paquetes de octubre procedan del HEAD actual. La configuración del empaquetado difiere de la configuración específica del árbol actual. La prioridad es cerrar esta brecha de procedencia/configuración, no instalar los DEB ni asumir que su éxito histórico valida el port actual.
