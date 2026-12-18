# Samsung Galaxy A30s — Debian PRoot userspace and LLM CPU baseline (2026-12-18)

**Device:** Samsung Galaxy A30s `SM-A307FN` / `a30seea`  
**Campaign:** Mobile-LLMs-ARM / A30S-LLM-01  
**Evidence class:** `device_observed` for the Debian userspace setup; `not_tested` for LLM inference and performance.

## 1. Objective

Establish a reversible ARM64 Linux userspace on the A30s while keeping the Android installation, bootloader, kernel, recovery, partitions, ROM and firmware unchanged. The first inference gate is a CPU-only `llama.cpp` run with a small GGUF model and a fixed 1,024-token context.

This is a PRoot userspace, not a native Debian boot, VM, container with a separate kernel, or Linux kernel installation.

## 2. Host and access path

- Android app environment: Termux `0.118.3`, `aarch64`.
- Remote administration: SSH from the MSI Ubuntu host to the phone's Termux SSH service on TCP port `8022`.
- PRoot manager: `proot-distro 5.11.0`.
- Debian guest userspace: Debian GNU/Linux `13.8` (Trixie), `arm64`.
- The Debian environment reports kernel `6.17.0-PRoot-Distro`; this is the PRoot-visible kernel identity and must not be reported as the handset's physical Android kernel.
- Storage observed inside the environment: approximately 110 GB total with roughly 66–70.6 GB available in the recorded sessions. Available space is time-dependent.

The SSH address used in the session is deliberately omitted from this public device report.

## 3. Installed baseline tools

The Debian userspace has the following command-line tools available:

- Git `2.47.3`
- curl `8.14.1`
- wget
- procps
- iproute2
- nano

This confirms a usable Debian ARM64 userspace and remote administration path. It does not establish that Debian has direct access to Android kernel facilities, Vulkan devices, privileged interfaces, or hardware telemetry.

## 4. A30S-LLM-01 — controlled CPU inference experiment

The first target experiment is:

| Parameter | Planned value |
|---|---|
| Runtime | llama.cpp, CPU backend |
| Model | Qwen3-0.6B-Instruct, GGUF Q4 |
| Context | 1,024 tokens |
| Device architecture | ARM64 / aarch64 |
| Execution environment | Debian 13.8 under Termux/PRoot |
| Accelerator | CPU only; no Vulkan claim |
| Workload | Fixed Spanish prompt and fixed generation settings |

Record at minimum:

- llama.cpp upstream commit and build configuration;
- model filename, quantization and SHA-256;
- exact command line, thread count and context;
- model load time, prompt processing rate and generation tokens/s;
- peak resident memory and available memory before/after;
- wall-clock duration, exit status and complete stdout/stderr;
- battery/thermal readings where accessible, with source and sampling limits stated;
- repeat count and any failed or interrupted runs.

Do not combine this CPU result with the separate Android Vulkan compute smoke test. They exercise different paths and establish different properties.

## 5. Evidence status

| Gate | Status | What is established |
|---|---|---|
| Android identity / hardware inventory | `device_observed` | A30s identity and hardware dossier already archived |
| Vulkan compute smoke | `compute_execution_reproduced` | Separate physical Mali-G71 compute smoke test passed; not an LLM test |
| Termux + SSH administration | `device_observed` | Remote administration to the handset works |
| Debian 13.8 ARM64 PRoot | `device_observed` | Debian userspace starts and is accessible |
| Debian base tools | `device_observed` | Git, curl, wget, procps, iproute2 and nano available |
| llama.cpp ARM64 build | `pending` | No successful build result recorded in this checkpoint |
| Qwen3-0.6B CPU inference | `not_tested` | No inference result or tokens/s measurement recorded |
| Thermal / energy characterization | `not_tested` | No sustained measurement recorded |
| Vulkan LLM backend | `not_tested` | Vulkan smoke does not prove LLM backend compatibility |
| Native Linux boot | `out_of_scope` | No bootloader, kernel, recovery, ROM or firmware changes |

## 6. Next gates

1. Verify the MSI ARM64 cross-toolchain and CMake/Ninja prerequisites, without changing the phone.
2. Build or install a reproducible ARM64 `llama.cpp` CPU binary. Record the exact upstream commit and build flags.
3. Transfer the binary and the small GGUF model to Debian PRoot.
4. Run one bounded smoke inference with the fixed context and capture full logs.
5. Repeat under controlled conditions before calling the result a benchmark.
6. Only after the CPU baseline is sound, evaluate larger models and separate Vulkan/ExecuTorch/MLC feasibility.

## 7. Safety and interpretation

- Keep Android intact; no root, bootloader unlock, fastboot flashing, recovery, partition, kernel, ROM or firmware modification is part of this campaign.
- PRoot shares the Android host kernel and its constraints.
- Do not infer native Linux support from the Debian userspace.
- Do not infer GPU acceleration from the prior Vulkan compute smoke test.
- Do not publish tokens/s, thermal stability, power efficiency or model-quality claims until a physical inference run and its logs are archived.

## 8. Related evidence

- [A30s device research dossier](SAMSUNG-GALAXY-A30S-RESEARCH-2026-12-16.md)
- [Physical Mali-G71 Vulkan compute smoke report](SAMSUNG-A30S-VULKAN-COMPUTE-PHYSICAL-2026-12-16.md)
- [Physical CPU/memory/Vulkan inventory](SAMSUNG-A30S-VULKAN-HARDWARE-INVENTORY-2026-12-16.md)
- [LEONES PR #395 — original A30s archive](https://github.com/robertosantosx2/LEONES/pull/395)
