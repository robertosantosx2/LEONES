# Raphael Linux — actualización a la última revisión estable 7.3.9

**Fecha de auditoría:** 2026-12-16  
**Objetivo:** usar una base estable mantenida, sin perder los 65 commits específicos de Raphael.  
**Estado:** `STABLE_TARGET_IDENTIFIED / PATCH_REBASE_CI_RUNNING`.

## 1. La base correcta ya no es v7.3.0

El árbol Raphael encontrado originalmente está basado en el tag mainline Linux v7.3 (commit `c03c1a14507dfaf8b856c2608f9ac216021fc222`). La rama `raphael-v7.3.0` añade 65 commits específicos del dispositivo.

Sin embargo, la última revisión estable publicada de la serie es **Linux 7.3.9**, fechada el 14 de diciembre de 2026:
- Tag estable: [v7.3.9 en kernel.googlesource](https://kernel.googlesource.com/pub/scm/linux/kernel/git/stable/linux-stable.git/+/refs/tags/v7.3.9)
- Commit: `d88db0afbbce4f1e9d73fcd16ec4ed872b6a5bc5`
- Anuncio de Greg Kroah-Hartman: [Linux 7.3.9](https://lwn.net/Articles/1113855/)
- Página oficial de releases: [kernel.org](https://www.kernel.org/)

El anuncio de 7.3.9 indica que los usuarios de la serie 7.3 deben actualizar. Por tanto, **v7.3.9 pasa a ser la base objetivo del port**, y v7.3.0 queda únicamente como ancestro del patch stack downstream.

## 2. Estrategia de integración

No se sustituirán los cambios Raphael por un checkout limpio de v7.3.9, porque el tag estable upstream no contiene el soporte específico del dispositivo.

La integración que estamos probando en GitHub Actions es:

1. Obtener la rama Raphael en el SHA fijado `8611da353242a435dacb39444c8d5912eac1d27b`.
2. Comprobar que el ancestro del patch stack es el commit v7.3 `c03c1a14507dfaf8b856c2608f9ac216021fc222`.
3. Obtener el tag estable v7.3.9 y verificar que resuelve al SHA `d88db0afbbce4f1e9d73fcd16ec4ed872b6a5bc5`.
4. Reaplicar/rebasar los 65 commits Raphael sobre v7.3.9.
5. Si hay conflictos, detener CI y resolverlos explícitamente; no elegir automáticamente `ours` o `theirs`.
6. Solo si el rebase termina limpio, compilar el DTB y el kernel con la configuración Raphael y archivar el SHA integrado.

## 3. Zonas de solapamiento identificadas

La comparación de cambios entre v7.3 y v7.3.9 y la comparación de los 65 commits Raphael muestran, entre los primeros 300 paths devueltos por la API de comparación, dos ficheros comunes:

- `Documentation/devicetree/bindings/sound/qcom,sm8250.yaml`: el patch Raphael añade una compatibilidad; la revisión estable también modifica el schema.
- `arch/arm64/boot/dts/qcom/sm8150.dtsi`: Raphael añade cambios extensos de plataforma; la revisión estable modifica una línea del fichero.

La lista de ficheros del endpoint de comparación está limitada a 300 entradas, por lo que este solapamiento es una pista de revisión, no una prueba completa de ausencia de conflictos. El rebase real en CI es la autoridad.

## 4. Cambios en los gates

Los PRs de CI se han actualizado para:
- aumentar la profundidad del checkout y conservar los 65 commits;
- obtener el tag estable desde el repositorio oficial stable;
- verificar el SHA exacto de v7.3.9;
- rebasar el patch stack antes de compilar;
- registrar el SHA upstream estable, SHA Raphael original y SHA resultante del rebase.

PRs:
- [#390 — DT validation sobre v7.3.9](https://github.com/robertosantosx2/LEONES/pull/390)
- [#392 — cross-build ARM64 sobre v7.3.9](https://github.com/robertosantosx2/LEONES/pull/392)

## 5. Criterio de aceptación

La base de desarrollo no se considerará actualizada hasta que:
- el rebase de los 65 commits finalice sin conflictos no resueltos;
- el DTS Raphael compile;
- los schemas relevantes pasen `dt_binding_check`;
- el DTB generado pase `dt-validate`;
- la compilación ARM64 produzca Image.gz, DTB y módulos;
- la configuración final mantenga EA8076, TFA9874 y Goodix GTX8 según el DTS/driver actual.

El resultado de CI no acredita funcionamiento en el teléfono. El MSI y el dispositivo siguen reservados para las pruebas que no pueden hacerse en GitHub.

## 6. Fuentes

- [Linux v7.3 upstream commit](https://github.com/torvalds/linux/commit/c03c1a14507dfaf8b856c2608f9ac216021fc222)
- [Raphael source HEAD](https://github.com/GengWei1997/linux/commit/8611da353242a435dacb39444c8d5912eac1d27b)
- [Comparación v7.3 → Raphael](https://github.com/GengWei1997/linux/compare/c03c1a14507dfaf8b856c2608f9ac216021fc222...8611da353242a435dacb39444c8d5912eac1d27b)
- [Stable v7.3.9 commit](https://github.com/gregkh/linux/commit/d88db0afbbce4f1e9d73fcd16ec4ed872b6a5bc5)
- [Stable v7.3.9 tag](https://kernel.googlesource.com/pub/scm/linux/kernel/git/stable/linux-stable.git/+/refs/tags/v7.3.9)
- [Release announcement](https://lwn.net/Articles/1113855/)

**Decisión:** Linux 7.3.9 es la base de mantenimiento objetivo. La rama Raphael basada en v7.3.0 solo se conserva como patch stack que debe rebasarse y validarse.
