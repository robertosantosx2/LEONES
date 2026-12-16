#!/usr/bin/env python3
"""Apply reviewed Raphael-specific DT binding and DTS corrections to a rebased kernel tree."""
from pathlib import Path
import sys

root = Path(sys.argv[1] if len(sys.argv) > 1 else "kernel").resolve()

def edit(rel, old, new, *, count=1):
    path = root / rel
    text = path.read_text()
    actual = text.count(old)
    if actual != count:
        raise SystemExit(f"{rel}: expected {count} occurrence(s), found {actual}: {old[:100]!r}")
    path.write_text(text.replace(old, new, count))
    print(f"PATCHED {rel}: {count} replacement(s)")

# SMP2P node names are constrained by qcom,smp2p.yaml; qcom,entry-name
# remains the firmware-facing identifier and is deliberately unchanged.
edit(
    "arch/arm64/boot/dts/qcom/sm8150.dtsi",
    "ipa_smp2p_out: ipa {",
    "ipa_smp2p_out: ipa-ap-to-modem {",
)
edit(
    "arch/arm64/boot/dts/qcom/sm8150.dtsi",
    "ipa_smp2p_in: ipa-in {",
    "ipa_smp2p_in: ipa-modem-to-ap {",
)

# PMIC child nodes with reg=<0x1000> must use a unit-address node name.
edit(
    "arch/arm64/boot/dts/qcom/pm8150b.dtsi",
    "pm8150b_charger: qcom,pm8150b-charger {",
    "pm8150b_charger: charger@1000 {",
)

# SM8150 TLMM schema rejects input-enable; GPIO direction is selected by
# the consumer's GPIO request, while bias and drive strength remain described.
board = "arch/arm64/boot/dts/qcom/sm8150-xiaomi-raphael.dts"
for label in ("wcd_intr_default: wcd-intr-default-state", "spkr_int_default: spkr-int-default-state"):
    path = root / board
    text = path.read_text()
    start = text.index(label)
    end = text.index("\n\t};", start)
    block = text[start:end]
    if block.count("\n\t\tinput-enable;") != 1:
        raise SystemExit(f"{board}: expected one input-enable in {label}")
    block = block.replace("\n\t\tinput-enable;", "")
    path.write_text(text[:start] + block + text[end:])
    print(f"PATCHED {board}: removed input-enable from {label}")

# WCD9340 is a SLIMbus peripheral with one-cell address and size fields.
edit(
    board,
    "\t\twcd9340: codec@1,0 {\n\t\t\tcompatible = \"slim217,250\";\n\t\t\treg = <1 0>;",
    "\t\twcd9340: codec@1,0 {\n\t\t\tcompatible = \"slim217,250\";\n\t\t\treg = <1 0>;\n\t\t\t#address-cells = <1>;\n\t\t\t#size-cells = <1>;",
)

# The standard fixed-regulator binding calls this startup-delay-us.
edit(board, "\t\tstart-delay-us = <4000>;", "\t\tstartup-delay-us = <4000>;")

# The Goodix binding must explicitly type vendor properties. The delay
# properties are scalar microsecond values, not arrays.
goodix = "Documentation/devicetree/bindings/input/touchscreen/goodix,gt9886.yaml"
edit(
    goodix,
    "  goodix,avdd-name:\n    description: |",
    "  goodix,avdd-name:\n    allOf:\n      - $ref: /schemas/types.yaml#/definitions/string\n    description: |",
)
edit(
    goodix,
    "  goodix,power-on-delay-us:\n    $ref: /schemas/types.yaml#/definitions/uint32\n    description: Delay after enabling the rails, in microseconds.",
    "  goodix,power-on-delay-us:\n    allOf:\n      - $ref: /schemas/types.yaml#/definitions/uint32\n    description: Delay after enabling the rails, in microseconds.",
)
edit(
    goodix,
    "  goodix,power-off-delay-us:\n    $ref: /schemas/types.yaml#/definitions/uint32\n    description: Delay after disabling the rails, in microseconds.",
    "  goodix,power-off-delay-us:\n    allOf:\n      - $ref: /schemas/types.yaml#/definitions/uint32\n    description: Delay after disabling the rails, in microseconds.",
)

# Qualcomm charging-profile extensions are consumed from monitored-battery.
# Keep them explicitly typed while retaining the generic simple-battery binding.
battery = "Documentation/devicetree/bindings/power/supply/battery.yaml"
battery_anchor = "  constant-charge-voltage-max-microvolt:\n"
battery_props = """  qcom,charge-pump-fcc-ua:
    description: Maximum charge current while the SMB1390 charge pump carries the battery charge, in microamps.
    allOf:
      - $ref: /schemas/types.yaml#/definitions/uint32

  qcom,jeita-fcc-ranges:
    description: Triplets of low/high battery temperature in decidegrees Celsius and charge current in microamps.
    allOf:
      - $ref: /schemas/types.yaml#/definitions/uint32-array
    minItems: 3
    maxItems: 30

  qcom,jeita-fv-ranges:
    description: Triplets of low/high battery temperature in decidegrees Celsius and float voltage in microvolts.
    allOf:
      - $ref: /schemas/types.yaml#/definitions/uint32-array
    minItems: 3
    maxItems: 30

  qcom,step-chg-ranges:
    description: Triplets of low/high battery voltage in microvolts and charge current in microamps.
    allOf:
      - $ref: /schemas/types.yaml#/definitions/uint32-array
    minItems: 3
    maxItems: 30

"""
edit(battery, battery_anchor, battery_props + battery_anchor)

# The PM8150B driver consumes three named IRQs and an optional DP/DM regulator.
charger_schema = "Documentation/devicetree/bindings/power/supply/qcom,pm8150b-charger.yaml"
edit(
    charger_schema,
    "  interrupts:\n    maxItems: 2\n",
    "  interrupts:\n    maxItems: 3\n",
)
edit(
    charger_schema,
    "  interrupt-names:\n    items:\n      - const: usbin-plugin\n      - const: chg-state-change\n",
    "  interrupt-names:\n    minItems: 2\n    maxItems: 3\n    uniqueItems: true\n    items:\n      enum: [ usbin-plugin, chg-state-change, usbin-src-change ]\n",
)
edit(
    charger_schema,
    "  charge-pump-supply:\n",
    "  dpdm-supply:\n    description: Regulator used to float the USB D+/D- pair during BC1.2 and QC source detection.\n\n  charge-pump-supply:\n",
)


# Register the Raphael-specific PM8150B charger and haptics bindings with
# the SPMI PMIC schema. A schema file that is not reachable from this parent
# binding is never selected by dt-validate, even when it is built separately.
spmi_schema = "Documentation/devicetree/bindings/mfd/qcom,spmi-pmic.yaml"
edit(
    spmi_schema,
    '  "^charger@[0-9a-f]+$":\n    type: object\n    oneOf:\n      - $ref: /schemas/power/supply/qcom,pm8916-lbc.yaml#',
    '  "^charger@[0-9a-f]+$":\n    type: object\n    oneOf:\n      - $ref: /schemas/power/supply/qcom,pm8150b-charger.yaml#\n      - $ref: /schemas/power/supply/qcom,pm8916-lbc.yaml#',
)
edit(
    spmi_schema,
    '  "^haptics@[0-9a-f]+$":\n    type: object\n    $ref: /schemas/input/qcom,spmi-haptics.yaml#',
    '  "^haptics@[0-9a-f]+$":\n    type: object\n    oneOf:\n      - $ref: /schemas/input/qcom,pm8150b-haptics.yaml#\n      - $ref: /schemas/input/qcom,spmi-haptics.yaml#',
)

# The Raphael PM8150B H-bridge driver is not the PMIH0108 LRA device covered
# by qcom,spmi-haptics.yaml. Describe only the properties actually consumed
# by qcom-pm8150b-haptics.c; do not falsify its compatible to reuse another
# device's binding.
haptics_schema = root / "Documentation/devicetree/bindings/input/qcom,pm8150b-haptics.yaml"
haptics_schema.write_text("""# SPDX-License-Identifier: GPL-2.0-only OR BSD-2-Clause
%YAML 1.2
---
$id: http://devicetree.org/schemas/input/qcom,pm8150b-haptics.yaml#
$schema: http://devicetree.org/meta-schemas/core.yaml#

title: Qualcomm PM8150B haptics controller

maintainers:
  - GengWei1997 <gw19970326@gmail.com>

description: |
  The PM8150B H-bridge drives an ERM vibration actuator. The Linux driver
  accesses the block through the parent SPMI PMIC regmap and exposes force
  feedback rumble. Only the register base and optional drive parameters
  consumed by the driver are described here.

properties:
  compatible:
    const: qcom,pm8150b-haptics

  reg:
    maxItems: 1
    description: Base address of the PM8150B haptics register block.

  qcom,vmax-microvolt:
    description: Maximum actuator drive voltage in microvolts.
    minimum: 1000
    maximum: 3596000

  qcom,play-rate-us:
    description: Waveform play period in microseconds.
    minimum: 5
    maximum: 20475
    multipleOf: 5

required:
  - compatible
  - reg

additionalProperties: false
""")
print("CREATED PM8150B haptics binding; wired charger and haptics schemas into SPMI parent")

# Ensure the intended integration state is still present after the edits.
dtsi = (root / "arch/arm64/boot/dts/qcom/sm8150.dtsi").read_text()
assert "ipa_smp2p_out: ipa-ap-to-modem {" in dtsi
assert "ipa_smp2p_in: ipa-modem-to-ap {" in dtsi
pmic = (root / "arch/arm64/boot/dts/qcom/pm8150b.dtsi").read_text()
assert "pm8150b_charger: charger@1000 {" in pmic
board_text = (root / board).read_text()
assert "startup-delay-us = <4000>;" in board_text
assert "start-delay-us = <4000>;" not in board_text
print("RAPHAEL_STABLE_DTB_FIXES=PASS")
