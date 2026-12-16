# Raphael Linux 7.3.9 — Device Tree schema correction series

**Date:** 2026-12-16  
**Target:** rebased Raphael kernel on stable v7.3.9.  
**Status:** initial schema fixes integrated; PM8150B parent-binding dispatch under strict CI rerun.

## Why this series exists

The first DTB compile succeeded, but the validator exposed schema and DTS mismatches that a successful `dt-validate` process exit did not report as a non-zero status. The validation workflow is being tightened to parse `--json-output` and fail on any error-level diagnostic.

The corrections are deliberately narrow and preserve hardware intent:

1. Rename the two MPSS SMP2P child nodes to names accepted by `qcom,smp2p.yaml`, keeping firmware-facing `qcom,entry-name` values unchanged.
2. Rename the PM8150B charger child to `charger@1000`, matching its register address.
3. Align the charger binding with the driver: three named interrupts and optional `dpdm-supply`.
4. Add explicit schema types for Goodix AVDD name and scalar power delays.
5. Extend `battery.yaml` for the four Qualcomm charging-profile properties already consumed by the PM8150B driver.
6. Remove unsupported TLMM `input-enable` properties while preserving GPIO function, bias and drive strength.
7. Add required SLIMbus address/size cells to the WCD9340 codec node.
8. Rename the fixed regulator delay property to the standard `startup-delay-us`.
9. Include the PM8150B haptics binding in the selected schema set so the DTB is checked against its actual compatible.

## Driver-backed evidence

The Raphael PM8150B charger driver:
- looks up the optional `dpdm` regulator;
- registers `usbin-plugin`, `usbin-src-change` and `chg-state-change` IRQ handlers by name;
- reads `qcom,jeita-fcc-ranges`, `qcom,jeita-fv-ranges`, `qcom,step-chg-ranges` and `qcom,charge-pump-fcc-ua` from the monitored battery node.

These properties therefore remain in the DT; the schema is corrected to describe what the driver actually consumes rather than deleting safety-related charging data.

## Validation policy

- `dt_binding_check` must validate each touched binding and its examples.
- `dt-validate --json-output` must report zero error-level diagnostics for the Raphael DTB.
- Warnings are retained in the artifact for review; they are not silently discarded.
- No claim of hardware functionality follows from schema validation alone.

The integration script is idempotence-guarded: it requires each expected source anchor exactly once and fails if the rebased tree differs unexpectedly.


## Follow-up — preserve DTB cell decoding and compatible specificity

The first strict DTB pass showed that generic JSON Schema `type: string/integer/array` declarations do not decode raw DTB property cells. The follow-up uses the kernel `types.yaml` references inside `allOf` for string, uint32 and uint32-array properties. The charger `dpdm-supply` follows the same phandle convention as `charge-pump-supply` and therefore has no array constraint.

The validator also uses `dt-validate -c` (`--compatible-match`) so a node with a Raphael-specific compatible is checked against its most-specific binding rather than also being rejected by a broader PMIC fallback schema.


## PM8150B dispatch correction — 2026-12-16

The first strict DTB run compiled the board DTB and selected binding schemas but reported eight error-level diagnostics. The SPMI PMIC parent schema did not route the charger to `qcom,pm8150b-charger.yaml`, and routed PM8150B H-bridge haptics through the unrelated PMIH0108 binding. PR #405 added the standard `status` property to both specific schemas; PR #407 adds the missing parent-schema references and reruns strict validation.

Acceptance remains conditional on zero error-level diagnostics. No warning suppression or compatible substitution is used.
