# Raphael Linux 7.3 — auditoría de Device Tree y bindings

**Fecha:** 2026-12-16  
**Base examinada:** Linux v7.3 upstream y `GengWei1997/linux:raphael-v7.3.0`  
**Estado:** `STATIC_DT_REVIEW / GITHUB_ACTIONS_STRICT_SCHEMA_GATE_PENDING`  
**Límite:** inspección de fuentes GitHub. No se ejecutó `dtc`, `dt-validate`, `dtbs_check` ni una compilación local; no hay prueba física.

## 1. Diferencias importantes frente a Linux v7.3 upstream

En el tag upstream `v7.3`:

- `Documentation/devicetree/bindings/arm/qcom.yaml` contiene la familia SM8150, pero no enumera `xiaomi,raphael`.
- `Documentation/devicetree/bindings/input/touchscreen/goodix.yaml` no enumera `goodix,gt9886`; cubre compatibles GT9xx distintos.
- No existe `arch/arm64/boot/dts/qcom/sm8150-xiaomi-raphael.dts` en el árbol upstream v7.3 consultado.

Fuentes upstream fijadas:
- [qcom.yaml v7.3](https://github.com/torvalds/linux/blob/v7.3/Documentation/devicetree/bindings/arm/qcom.yaml)
- [goodix.yaml v7.3](https://github.com/torvalds/linux/blob/v7.3/Documentation/devicetree/bindings/input/touchscreen/goodix.yaml)
- [Makefile QCOM v7.3](https://github.com/torvalds/linux/blob/v7.3/arch/arm64/boot/dts/qcom/Makefile)

Esto es ausencia de integración upstream en el tag, no evidencia de que el hardware sea incompatible.

## 2. Cobertura añadida en la rama Raphael

La rama `raphael-v7.3.0` incorpora:
- [Binding de placa Raphael](https://github.com/GengWei1997/linux/commit/54c8bb11860cc2cbf2695201a3f497f1dc0d27de), que añade `xiaomi,raphael` al esquema Qualcomm.
- [Binding Goodix GT9886](https://github.com/GengWei1997/linux/blob/raphael-v7.3.0/Documentation/devicetree/bindings/input/touchscreen/goodix,gt9886.yaml).
- [Driver GTx8](https://github.com/GengWei1997/linux/tree/raphael-v7.3.0/drivers/input/touchscreen/goodix_gtx8).
- [DTS de Raphael](https://github.com/GengWei1997/linux/blob/raphael-v7.3.0/arch/arm64/boot/dts/qcom/sm8150-xiaomi-raphael.dts), incluido en el Makefile de QCOM.
- Extensiones de binding para RPMh `qcom,no-readback`, UFS `qcom,no-runtime-pm`, cargador PM8150B, SMB1390, TFA9874, panel EA8076 y haptics PM8150B.

Commits relevantes:
- [4bdd2ef — RPMh no-readback binding](https://github.com/GengWei1997/linux/commit/4bdd2efe5d0d3bdd59bad11d0e6d3409eeed18c7)
- [a522897 — UFS no-runtime-pm binding](https://github.com/GengWei1997/linux/commit/a522897362787c0ae643e05372a0238939297225)
- [b8f906e — PM8150B charger binding](https://github.com/GengWei1997/linux/commit/b8f906e4f494166edd9141c1fef59581a463b6fb)
- [9f5390d — EA8076 panel binding](https://github.com/GengWei1997/linux/commit/9f5390d13a566d126619b0afc7fb6854765d0715)
- [81fe6be — SMB1390 binding](https://github.com/GengWei1997/linux/commit/81fe6be856f9b66284f33d60f19bd9fad4ef7dc5)
- [714208c — PM8150B charging tables binding](https://github.com/GengWei1997/linux/commit/714208c8b9093b7da82e2d984312769d8b3a793c)

## 3. Configuración DTS observada en el HEAD

El DTS final declara:
- raíz `compatible = "xiaomi,raphael", "qcom,sm8150"`;
- UFS habilitado y `qcom,no-runtime-pm`;
- Goodix GT9886 en I²C, con IRQ, reset, GPIO/supply y configuración de panel;
- MDSS/DSI y panel Samsung EA8076;
- GPU/GMU Adreno 640 habilitados;
- Wi-Fi WCN3990 habilitado, Bluetooth WCN3990 y servicios remoteproc declarados;
- PM8150B Type-C con roles de datos y potencia duales;
- cargador PM8150B, batería y charge pump SMB1390;
- audio SM8150 y amplificador TFA9874.

El segundo wrapper DWC3 que referencia USB2+USB3 PHY permanece deshabilitado. El controlador DWC3 activo usa USB2 PHY y `maximum-speed = "high-speed"`. Por tanto, la descripción final no permite anunciar USB SuperSpeed en el conector Raphael. El rol Type-C dual y la velocidad del enlace son propiedades distintas.

## 4. Hallazgos que requieren validación formal

### 4.1 No asumir que los bindings nuevos son upstream

Los schemas nuevos existen en el fork, no en el tag v7.3 de Linus. Si el objetivo es mantenibilidad upstream, los bindings y drivers deberán prepararse como series independientes y revisarse contra las convenciones del subsistema correspondiente. No se debe presentar la mera existencia del YAML como aceptación por los mantenedores.

### 4.2 Revalidar todo el árbol

El informe 7.2 ya documenta discrepancias en UFS, pinctrl, SDAM, cargador PM8150B, APR/Q6AFE, WCD934X, SoundWire, WCN3990 e inline crypto. El port v7.3 cambia DTS, schemas y drivers, por lo que el log 7.2 no es un resultado válido para v7.3.

La revisión comparativa posterior encontró:
- el bloque UFS de la rama v7.3 añade dos regiones `reg`, `reg-names = "std", "ice"` y nueve clocks/nombres, en línea con el binding usado por esa rama;
- desaparecen las propiedades táctiles `tp_active`, `tp_int_suspend` y `tp_reset_suspend` detectadas en el bloque TLMM de 7.2;
- persiste una discrepancia: `wcd-intr-default-state` declara `input-enable`, mientras el schema TLMM de esa misma rama marca esa propiedad como no permitida.

Son resultados de inspección de fuente; requieren ejecución de `dt_binding_check`, `dtbs_check` y validación del DTB generado antes de considerarse resueltos.

### 4.3 Revisión de propiedades no estándar

Inspeccionar especialmente:
- propiedades de Goodix GTx8 y su correspondencia exacta con el driver;
- GPIO de rails táctiles, polaridad y secuencia de reset;
- endpoint DSI/panel EA8076, supplies, reset y secuencia de encendido;
- `qcom,no-readback` y `qcom,no-runtime-pm` frente a los drivers modificados;
- Type-C dual-role, VBUS, PD PHY y DWC3 role switch;
- clocks, resets, IOMMU, OPP y power domains de GPU/GMU;
- nodos ADSP/MPSS/SLPI/CDSP frente a firmware y opciones Kconfig;
- UFS, ICE y regiones de memoria reservada.

## 5. Criterio de aceptación DT

No aceptar el Device Tree hasta disponer de:
1. `dt_binding_check` limpio o excepciones justificadas y acotadas;
2. `dtbs_check` para el DTS Raphael sin errores no explicados;
3. compilación del DTB objetivo;
4. inventario de warnings de `dtc` y resolución explícita;
5. correspondencia entre compatibles, drivers, Kconfig, firmware y propiedades;
6. diff revisado contra upstream v7.3 y contra la fuente de hardware disponible.

## 6. Fuentes

- [Linux v7.3 qcom.yaml](https://github.com/torvalds/linux/blob/v7.3/Documentation/devicetree/bindings/arm/qcom.yaml)
- [Linux v7.3 goodix.yaml](https://github.com/torvalds/linux/blob/v7.3/Documentation/devicetree/bindings/input/touchscreen/goodix.yaml)
- [Rama Raphael](https://github.com/GengWei1997/linux/tree/raphael-v7.3.0)
- [DTS Raphael](https://github.com/GengWei1997/linux/blob/raphael-v7.3.0/arch/arm64/boot/dts/qcom/sm8150-xiaomi-raphael.dts)
- [Schema Goodix GT9886](https://github.com/GengWei1997/linux/blob/raphael-v7.3.0/Documentation/devicetree/bindings/input/touchscreen/goodix,gt9886.yaml)
- [Driver Goodix GTX8](https://github.com/GengWei1997/linux/tree/raphael-v7.3.0/drivers/input/touchscreen/goodix_gtx8)
- [Informe de auditoría 7.2 y clasificación de dt-validate](raphael-linux-7.2-offline-kernel-audit-2026-12-15.md)

**Estado final:** cobertura de fuente DTS identificada; validación formal de v7.3 pendiente. Ningún hardware ni partición del Xiaomi ha sido modificado.


## GitHub Actions update — 2026-12-16

The first strict stable-v7.3.9 workflow run (#16, commit `bd07abd74da57eee66f1626332a8655c2546d993`) completed the pinned-source rebase, DTB compilation and all selected `dt_binding_check` targets. The strict `dt-validate -c --json-output` stage then reported eight error-level diagnostics: the SPMI parent schema did not dispatch the PM8150B charger to its dedicated binding, and it routed the PM8150B H-bridge through the unrelated PMIH0108 haptics binding.

The standard `status` properties were added to the PM8150B-specific schemas in merged PR #405. PR #407 adds the missing SPMI parent-schema references and reruns the strict gate. Until that rerun passes, this audit remains a static/source review plus a failed first schema gate; it is not a clean DTB acceptance.
