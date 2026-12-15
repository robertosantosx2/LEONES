# Raphael Linux 7.3 — trazabilidad de la fuente y alcance del port

**Fecha:** 2026-12-16  
**Dispositivo:** Xiaomi Mi 9T Pro / Redmi K20 Pro, `raphael`, Qualcomm SM8150 / Snapdragon 855  
**Estado:** `SOURCE_LINEAGE_VERIFIED / STATIC_REVIEW_REQUIRED`  
**Alcance:** investigación GitHub-only. No se ha compilado, arrancado ni instalado el kernel; no se ha modificado el teléfono.

## 1. Decisión técnica

La base preferente para continuar el port es la rama pública `raphael-v7.3.0` del fork de kernel de GengWei1997, no el árbol experimental 7.2 del paquete Debian anterior ni un port nuevo desde cero.

- Upstream Linux tag: [v7.3](https://github.com/torvalds/linux/tree/v7.3)
- Commit de Linux 7.3: [`c03c1a14507dfaf8b856c2608f9ac216021fc222`](https://github.com/torvalds/linux/commit/c03c1a14507dfaf8b856c2608f9ac216021fc222)
- Rama Raphael: [`GengWei1997/linux:raphael-v7.3.0`](https://github.com/GengWei1997/linux/tree/raphael-v7.3.0)
- HEAD observado: [`8611da353242a435dacb39444c8d5912eac1d27b`](https://github.com/GengWei1997/linux/commit/8611da353242a435dacb39444c8d5912eac1d27b)

La comparación GitHub del commit upstream con ese HEAD devuelve **65 commits por delante, 0 por detrás**, 76 ficheros afectados, 17.355 adiciones y 99 eliminaciones. Es un port sustancial, no una pequeña colección de ajustes DTS.

## 2. Grupos de cambios observados

| Área | Cambios identificados en la rama |
|---|---|
| Identidad y Device Tree | Binding de placa Raphael, DTS de 1.503 líneas, inclusión en Makefile y ajustes SM8150/PM8150 |
| Táctil | Binding `goodix,gt9886`, driver Goodix GTx8 y nodo GT9886 |
| Almacenamiento | UFS Qualcomm, `qcom,no-runtime-pm`, ajustes de clocks y PHY |
| Regulación y energía | RPMh sin readback, cargador PM8150B, fuel gauge, SMB1390 y tablas de carga |
| Pantalla y GPU | Panel Samsung EA8076, DPU/DSI, Adreno 640/GMU y ajustes de memoria GPU |
| Audio | Máquina SM8150, WCD934X, TFA9874 y SLIMbus |
| Radio y DSP | WCN3990, ath10k SNOC/QMI, IPA v4.1, QRTR, FastRPC y remoteproc |
| Otros | Haptics PM8150B, flash LED, RTC/SDAM y UART de depuración |

Commits de referencia:
- [54c8bb1 — binding de placa Raphael](https://github.com/GengWei1997/linux/commit/54c8bb11860cc2cbf2695201a3f497f1dc0d27de)
- [f5c6866 — DTS Raphael](https://github.com/GengWei1997/linux/commit/f5c6866d052e11bf125afcd363f6bf47de24673b)
- [b976dd8 — binding Goodix GTx8](https://github.com/GengWei1997/linux/commit/b976dd896a6bb8f185b0890bacc10b83b3628d46)
- [1f4b18d — driver Goodix GTx8](https://github.com/GengWei1997/linux/commit/1f4b18d298cc52f7a97c814e37b98ada66e7ad84)
- [d859b53 — nodo GT9886](https://github.com/GengWei1997/linux/commit/d859b530871607526d938a1a2b48421fe4d190a1)
- [310d9d5 — display Raphael](https://github.com/GengWei1997/linux/commit/310d9d5062ce0883681fec36cf485bf81fed252e)
- [571e3b4 — Adreno 640](https://github.com/GengWei1997/linux/commit/571e3b4b80597f6f6c8c1b826b3911062d42adda)
- [a0bece1 — audio Raphael](https://github.com/GengWei1997/linux/commit/a0bece167685450d31084c12eea70621c69f507f)
- [307ac7f — modem/Wi-Fi/Bluetooth](https://github.com/GengWei1997/linux/commit/307ac7f419a97517f57e8da0f8d1b16d0c10bebe)

## 3. Qué significa — y qué no significa — esta comparación

La relación de commits demuestra que la rama parte exactamente del commit de Linux 7.3 indicado y que su historial añade los cambios descritos. No demuestra que todos los parches sean correctos, que hayan pasado revisión upstream, que compilen en una configuración limpia o que funcionen en el teléfono.

El commit HEAD observado no tiene firma verificada en GitHub y el endpoint de Check Runs devuelve cero ejecuciones para ese SHA. Por tanto:
- no hay CI verificable asociada al HEAD actual;
- la compilación Debian histórica no sustituye una validación reproducible del SHA actual;
- no se debe promover el árbol a `BUILD_VERIFIED`, `BOOTED`, `COMPATIBLE` ni `ACCEPTED`.

## 4. Deuda de revisión del árbol

1. Revisar los 65 commits por subsistema, distinguiendo cambios locales de posibles regresiones respecto a v7.3.
2. Revisar drivers nuevos y modificados: Goodix GTX8, EA8076, TFA9874, PM8150B charger, SMB1390, UFS, FastRPC, ath10k SNOC y audio SM8150.
3. Revisar que los comentarios del DTS describan el estado final. La cabecera del DTS conserva una descripción inicial que dice que GPU, remoteprocs y WLAN se dejan deshabilitados, mientras que el árbol final habilita GPU/GMU, ADSP, MPSS, SLPI y WCN3990; CDSP permanece deshabilitado.
4. Fijar SHA, toolchain, configuración y artefactos en una receta CI propia antes de aceptar la rama como base de desarrollo.
5. No cherry-pickear el conjunto completo a ciegas: conservar la rama como referencia y seleccionar los cambios mediante revisión por capas.

## 5. Fuentes

- [Comparación v7.3 upstream → Raphael HEAD](https://github.com/GengWei1997/linux/compare/c03c1a14507dfaf8b856c2608f9ac216021fc222...8611da353242a435dacb39444c8d5912eac1d27b)
- [Rama Raphael](https://github.com/GengWei1997/linux/tree/raphael-v7.3.0)
- [DTS Raphael](https://github.com/GengWei1997/linux/blob/raphael-v7.3.0/arch/arm64/boot/dts/qcom/sm8150-xiaomi-raphael.dts)
- [Config Raphael del árbol de kernel](https://github.com/GengWei1997/linux/blob/raphael-v7.3.0/arch/arm64/configs/sm8150-xiaomi-raphael.config)
- [Run de compilación Debian #111](https://github.com/GengWei1997/kernel-deb/actions/runs/38729836106)

## 6. Gate siguiente

Mantener esta rama como fuente de referencia, completar revisión estática y reproducibilidad en GitHub Actions, y solo después decidir si el MSI es necesario para la primera compilación nativa/validación fuera de CI. No se autoriza ninguna operación de escritura o arranque en el teléfono.
