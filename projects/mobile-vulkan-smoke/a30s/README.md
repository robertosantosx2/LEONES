# A30s Vulkan compute smoke test

This is a minimal, read-only Android ARM64 executable for the Samsung Galaxy A30s / Mali-G71. It validates more than Vulkan enumeration: it creates a compute pipeline, dispatches a deterministic shader over a storage buffer, reads the buffer back and checks every element plus a checksum.

## Expected result

For 256 input values `i`, the shader writes `3*i+7`. The expected checksum is **99712**.

A successful device run prints:

```text
device=Mali-G71
apiVersion=1.1.131
dispatch=4x1x1 localSize=64 elements=256
checksum=99712
A30S_VULKAN_COMPUTE_SMOKE: PASS
```

The exact queue flags and family index are printed by the executable. The API version line reflects the actual device properties, not a hardcoded expectation.

## Build on GitHub Actions

The companion workflow cross-compiles the executable for `arm64-v8a` with the Android NDK and compiles `compute.comp` to SPIR-V with glslang. It publishes both as a workflow artifact; it does not execute the binary on hosted CI.

## Run on the phone

After downloading and extracting the workflow artifact on the MSI:

```bash
adb push a30s-vulkan-compute-smoke /data/local/tmp/
adb push a30s-compute.spv /data/local/tmp/
adb shell chmod 755 /data/local/tmp/a30s-vulkan-compute-smoke
adb shell /data/local/tmp/a30s-vulkan-compute-smoke /data/local/tmp/a30s-compute.spv
```

No root, package installation, bootloader unlock, flashing or system modification is required. The executable only creates temporary Vulkan objects and a small host-visible storage buffer, then releases them.

## Interpretation

- `PASS`: the application created a Vulkan compute pipeline, submitted a dispatch, read back the result and verified all 256 outputs.
- `FAIL`: the first failing Vulkan operation or output mismatch is reported.
- A successful smoke test is **not** an LLM benchmark and does not establish useful inference throughput, sustained thermal performance or power efficiency.
