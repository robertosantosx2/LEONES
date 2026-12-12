# Thermal and frequency observations — second Qwen3-4B KVM campaign

Date: 2026-12-12. Source: host snapshots captured immediately before/after each run by the benchmark runner; these are point-in-time observations, not time series.

## Observed maxima and notable snapshots

- Intel coretemp package maximum in the supplied telemetry: 95 °C.
- Highest individual core shown: Core 8 at 95 °C.
- ACPI thermal zone (acpitz-acpi-0) reached 97 °C. This is a separate sensor and must not be equated directly with the coretemp package reading.
- At the end of round 3 / 8-thread run (16:51:37), coretemp package and Core 8 were 95 °C; ACPI zone was 74 °C.
- After round 3 / 2-thread run (16:38:08), coretemp package was 85 °C and ACPI zone was 97 °C. The following 4-thread pre-run snapshot still showed 85 °C package / 97 °C ACPI, while the post-run snapshot was 54 °C package / 78 °C ACPI. This abrupt sensor change warrants caution when interpreting the ACPI zone.
- Fan sensor reported approximately 3555–3609 RPM in the supplied snapshots.
- NVMe composite temperature remained approximately 32.9–38.9 °C.
- Instantaneous scaling_cur_freq snapshots varied widely, with active logical CPUs observed around 2.7–4.35 GHz in some samples. These are not per-run average frequencies.

## Interpretation limits

- The run order was fixed within each round: 2 → 4 → 8 vCPU. It was not randomized, and no controlled cool-down interval was enforced between runs.
- The 95 °C reading was captured in the post-run snapshot; it does not establish that the CPU remained at that temperature throughout inference.
- The available data does not include therm_throt, core_throttle, package power-limit counters, or continuous temperature/frequency traces. Therefore thermal throttling cannot be confirmed or ruled out.
- The thermal readings and run-order design are potential confounders, especially for the last runs. Treat the performance comparison as preliminary.
- No BIOS, driver, or power-profile changes were made as part of this campaign.
