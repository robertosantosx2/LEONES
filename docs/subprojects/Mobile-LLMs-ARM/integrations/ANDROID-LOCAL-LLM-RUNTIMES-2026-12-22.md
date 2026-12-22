# Android local LLM runtimes — comparative research and device fit

**Date:** 2026-12-22  
**Project:** LEONES / Mobile-LLMs-ARM  
**Status:** `SOURCE_VERIFIED` for repository identity and metadata; `PENDING_REVIEW` for code-level compatibility; `PENDING_DEVICE_VALIDATION` for all physical-device claims.  
**Scope:** Android-native/offline inference, Snapdragon 855 (Xiaomi Mi 9T Pro), Pixel 9a, Samsung A30s and Galaxy S6 edge+.

> This is a source-selection report, not a benchmark. README claims, repository metadata and Reddit anecdotes are not LEONES measurements. No APK was installed and no device was modified.

## 1. Executive decision

Prioritize three independent lines:

1. **llama.cpp-based Android baseline:** inspect PocketLLM and AiPaca for a practical APK/local-server route. Keep `tensai-app/llama.kt` as the embedded Kotlin/JNI option already selected in the 2026-11-26 LEONES review.
2. **TensorFold Android / LocalFrontier:** inspect its application and engine architecture for expert streaming, model storage and Vulkan. Do not treat it as compatible with the Mi 9T Pro: published target devices are substantially newer and have more memory.
3. **mLLM:** retain as a research reference for mobile kernels and multimodal inference, not as the first path to run an existing GGUF.

**First device target:** Xiaomi Mi 9T Pro (Snapdragon 855, 6 GB RAM, Android 10). Begin with compact models and CPU. GPU acceleration is a separate capability gate. Do not assume Vulkan 1.2, OpenCL or Hexagon support from SoC branding alone.

## 2. Candidate repository inventory

Repository metadata checked through GitHub on 2026-12-22:

| Project | Repository | Declared license | Observed update | Role / assessment |
|---|---|---|---|---|
| PocketLLM | https://github.com/Kimi-syl/PocketLLM | GitHub API: NOASSERTION | 2026-12-05 | Android GGUF/llama.cpp app and OpenAI-compatible local server. Inspect license file and native build before reuse. Candidate for app-level smoke test. |
| AiPaca | https://github.com/dojekon/AIPaca | GPL-3.0 | 2026-12-19 | Android local inference app. Useful packaging/service/API reference; review GPL obligations and actual backend support. |
| llama.kt | https://github.com/tensai-app/llama.kt | Apache-2.0 | 2026-11-09 | Kotlin/JNI library based on llama.cpp. Best conceptual fit for embedding inference in an existing Android app. Existing LEONES source review remains the detailed baseline. |
| mLLM | https://github.com/UbiquitousLearning/mLLM | MIT | 2026-12-16 | Mobile multimodal runtime. Research kernels/backends and supported model formats; not a drop-in GGUF app. |
| TensorFold Android / LocalFrontier | https://github.com/ThinkOffApp/tensorfold-android | AGPL-3.0 (app; repository description says engine Apache-2.0) | 2026-12-22 | Offline voice/text app advertising Qwen4-35B-A3B on modern GPU/Vulkan phones. High-value architecture reference, not a fit proven for 6 GB Snapdragon 855. Verify component-level licenses before reuse. |
| TensorFold upstream | https://github.com/ashhart/TensorFold | See repository license | — | Upstream engine. Issue #6714 discusses Android/iPhone expert and PLE streaming from flash. Open research discussion, not proof of merged or device-ready support. |

### Corrections and confidence

- The earlier quick comparison's license/API compatibility table was too definitive. This report uses GitHub API metadata where available and marks unknowns explicitly.
- PocketLLM reports `NOASSERTION` in GitHub API; do not assume MIT or another permissive license until the repository's license file is inspected.
- TensorFold Android / LocalFrontier is a separate application repository from `ashhart/TensorFold`. They must not be conflated.
- A project compiling for Android or supporting ARM64 does not establish compatibility with Android 10, Snapdragon 855, Adreno 640, or this phone's memory constraints.
- Reddit reports are anecdotal, configuration-specific and not comparable benchmarks.

## 3. Device fit

| Device | Known user-device baseline | Initial objective | Main blockers |
|---|---|---|---|
| Xiaomi Mi 9T Pro | Snapdragon 855 / Adreno 640 / 6 GB / Android 10 | Compact GGUF CPU inference; then investigate Adreno backend | Memory headroom, thermal limits, exact Vulkan/OpenCL driver capabilities, Android packaging |
| Pixel 9a | Tensor G4 / 8 GB | Modern Android runtime and compact-to-mid-size model experiments | 8 GB remains below 10–12 GB claims for large MoE; exact runtime/backend compatibility |
| Samsung Galaxy A30s | Exynos 7904 / 4 GB | Small CPU models; preserve existing Vulkan research separately | RAM and comparatively weak CPU/GPU |
| Samsung Galaxy S6 edge+ | Exynos 7420 / 4 GB | Legacy ARM CPU/runtime compatibility experiment | Old ISA/platform, RAM and thermal constraints |

The Xiaomi is the best first target because LEONES already has physical inference evidence and device-specific protocols. Existing LFM2-700M and LFM2-2.6B CPU reports are exploratory baselines; reuse their evidence and do not represent them as new results from this research.

## 4. Reddit / community evidence

These discussions are leads for reproduction, not authoritative compatibility statements:

- Mi 9T Pro / 6 GB user report: https://www.reddit.com/r/LocalLLaMA/comments/1ernf4x/ — reported Gemma 2B use and approximate generation/prompt rates. Exact environment and reproducibility must be checked.
- Snapdragon 855 / 6 GB discussion: https://www.reddit.com/r/LocalLLaMA/comments/13xbd9i/ — user experience with a small model; anecdotal.
- Snapdragon 888 / Termux llama.cpp: https://www.reddit.com/r/LocalLLaMA/comments/1q2wvsj/ — useful build/runtime lead, but newer SoC and different memory profile.
- Android llama.cpp / Adreno build discussion: https://www.reddit.com/r/LocalLLaMA/comments/1o7p34f/for_those_building_llamacpp_for_android/ — useful troubleshooting lead, not proof for Adreno 640.
- Snapdragon Hexagon discussion: https://www.reddit.com/r/LocalLLaMA/comments/1t0k6fj/running_llamacpp_on_snapdragon_hexagon_npu_seems/ — investigate backend maturity and SoC support; do not infer Snapdragon 855 support.

## 5. Proposed architecture

Prefer a small Android host application with a replaceable inference backend:

- Kotlin UI and lifecycle/service management.
- JNI/native runtime for CPU inference (llama.cpp-based first).
- GGUF model manager with explicit model hashes and storage checks.
- Optional local OpenAI-compatible HTTP API, bound to loopback by default and protected if exposed.
- Backend capability discovery at runtime: ABI, CPU features, Android API, Vulkan device/API/extensions, OpenCL and vendor acceleration.
- Separate memory manager and telemetry for RSS/PSS, available RAM, temperature, throttling, TTFT, prompt throughput and decode throughput.
- No root, bootloader unlock, firmware flashing or system modification in the initial scope.

## 6. Work plan and acceptance gates

### G0 — Source and license review
- Inspect complete source trees, license files, submodules, native dependencies and build instructions for PocketLLM, AiPaca, llama.kt and TensorFold Android.
- Pin commits; record exact NDK/JDK/Gradle/SDK requirements.
- Determine whether model formats and architecture support match the intended GGUF models.
- Do not copy code until license compatibility and attribution are reviewed.

### G1 — Android build feasibility
- Build a minimal ARM64 APK on CI or development host.
- Confirm Android 10 installability and runtime permissions without root.
- Produce APK hash, build logs and dependency/SBOM inventory.

### G2 — Mi 9T Pro CPU smoke test
- Start with a small GGUF model (0.5B–1.5B class); choose exact model after license and memory review.
- Record model hash, quantization, context, threads, runtime commit and command/config.
- Validate load, one prompt, token streaming, cancellation and clean shutdown.
- Compare with existing LEONES LFM2 baselines only when protocols match.

### G3 — GPU capability gate
- Query actual Vulkan API version, extensions, driver and memory properties on device.
- Test Adreno backend independently; no assumption that Android 10 implies Vulkan 1.1 or 1.2 on every vendor driver.
- Do not enable experimental GPU path by default until correctness and stability pass.

### G4 — sustained benchmark
- NEPENTHES protocol: repeated runs, warm-up, TTFT, prefill/decode, RSS/PSS, temperature, throttling and energy where measurable.
- Keep exploratory and measured results separate.

### G5 — TensorFold streaming research
- Read upstream issue #6714 and current Android application implementation.
- Determine whether expert/PLE streaming reduces peak RAM enough for 6 GB and whether flash bandwidth/latency is acceptable.
- Treat Qwen4-35B-A3B on Mi 9T Pro as **unproven and unlikely under current published requirements** until a concrete memory budget and runnable prototype exist.

## 7. Immediate recommendation

Start with **PocketLLM vs llama.kt** as two separate prototypes:
- PocketLLM tests the fastest path to a working Android app and local API.
- llama.kt tests a clean embedded runtime suitable for integration with the existing Android/TensorFold direction.

Keep AiPaca as a GPL-3.0 reference/alternative, mLLM as a kernel research track, and TensorFold Android as the large-model streaming reference. No device installation or system change is authorized by this report.

## 8. Source links

- https://github.com/Kimi-syl/PocketLLM
- https://github.com/dojekon/AIPaca
- https://github.com/tensai-app/llama.kt
- https://github.com/UbiquitousLearning/mLLM
- https://github.com/ThinkOffApp/tensorfold-android
- https://github.com/ashhart/TensorFold/issues/6714
- https://www.reddit.com/r/LocalLLaMA/comments/1ernf4x/
- https://www.reddit.com/r/LocalLLaMA/comments/13xbd9i/
- https://www.reddit.com/r/LocalLLaMA/comments/1q2wvsj/
- https://www.reddit.com/r/LocalLLaMA/comments/1o7p34f/for_those_building_llamacpp_for_android/
- https://www.reddit.com/r/LocalLLaMA/comments/1t0k6fj/running_llamacpp_on_snapdragon_hexagon_npu_seems/
