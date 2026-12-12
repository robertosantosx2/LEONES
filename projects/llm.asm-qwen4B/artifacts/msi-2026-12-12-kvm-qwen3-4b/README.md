# Qwen3-4B real-model bare-metal/KVM benchmark — 2026-12-12

## Purpose
Archive the real-model UEFI-to-kernel and inference validation on the MSI, followed by a nine-run thread-count comparison.

## Environment and identity
- Host: MSI Thin 15 B12UC; Intel Core i7-12650H; 16 logical CPUs; 16 GB RAM.
- Guest: QEMU/KVM with OVMF, `-cpu host -m 8G`; 2, 4 or 8 guest vCPUs.
- Runtime: llm.asm UEFI loader + bare-metal kernel; Qwen3-4B Q8_0 ASMBIN v2.
- Model: 4,284,422,336 bytes; SHA-256 `8d93d50192f834d592b3ac97ad333472d054b38aee9d609356eb57dd050bf7bc`.
- Header: dim 2560, hidden_dim 9728, 36 layers, 32 query heads, 8 KV heads, head_dim 128, vocab 151936, max_seq 4096.
- Context: 1024.

## Protocol
- Three interleaved rounds: 2 → 4 → 8 guest vCPUs.
- Each run loaded the real model from the FAT32 ESP, reached the interactive kernel prompt, set `/max 32`, and sent `Hola`.
- Prompt token count: 13. Generation ended after 13 tokens (EOS).
- Captured prefill/decode throughput, then `/status`; `/halt` requested clean shutdown.
- Acceptance: matching SMP count, `ready=true`, context 28/1024, and QEMU exit 0.
- Raw values and run order are in `benchmark-9.tsv`; timestamps/status are in `benchmark-9.state`.

## Results
| vCPUs | Prefill mean | Decode mean |
|---:|---:|---:|
| 2 | 17.843 tok/s | 7.803 tok/s |
| 4 | 24.663 tok/s | 9.017 tok/s |
| 8 | 23.227 tok/s | 8.907 tok/s |

Four vCPUs gave the highest mean in this test: +38.2% prefill and +15.5% decode versus two vCPUs. Eight vCPUs were below four in both means.

## Interpretation
This is a preliminary microbenchmark, not a definitive optimum. It has only three repetitions per setting, a short 13-token prompt, and 13 generated tokens. Prefill showed notable run-to-run spread. It is not representative of long prompts, large contexts, long generation, thermal steady state, or native (non-virtualized) boot. No GPU/CUDA backend was involved.

The separate real-model boot/inference smoke runs also established successful model loading and end-to-end inference under KVM. The earlier TCG run was not used for performance conclusions.

## Next experiment
Run a controlled second campaign with materially longer prompts and output, retaining the 2/4/8-vCPU comparison, warm-up, repeated interleaved rounds, fixed sampling, and temperature/frequency telemetry. Report prefill and decode separately; do not merge these KVM results with native Linux CPU or TCG measurements.

## Related work
- llm.asm PR #181: https://github.com/alesha-pro/llm.asm/pull/181
- LEONES Qwen3-4B research PR #291: https://github.com/robertosantosx2/LEONES/pull/291

The 4.28 GB model file and VM disk images remain outside Git. Their identities/configuration are recorded above.


## Second campaign: longer prompt and 128-token generation

Executed 2026-12-12 15:50:35–16:51:37 +01:00. Same model, KVM setup, context 1024, 2/4/8 guest vCPUs and three rounds. The exact prompt is 729 bytes / 181 tokens; SHA-256: 7dfe8b334270df3ae7fa8d05676658ed028144c2adb2af9660669d06d34a7e7f. All nine runs generated 128 tokens. Each reported ready=true, the expected SMP count, context 309/1024, and QEMU exit 0 after /halt.

Raw measurements: benchmark-long-9.tsv. Exact prompt: prompt.txt. Digest: prompt.sha256. Thermal observations: thermal-summary.md.

| vCPUs | Prefill mean ± sample SD | Decode mean ± sample SD |
|---:|---:|---:|
| 2 | 16.09 ± 0.91 tok/s | 7.37 ± 0.04 tok/s |
| 4 | 21.50 ± 1.79 tok/s | **9.58 ± 0.14 tok/s** |
| 8 | **22.74 ± 1.25 tok/s** | 9.19 ± 0.48 tok/s |

Compared with 2 vCPUs, 4 vCPUs improved mean prefill by 33.6% and decode by 30.1%. Eight vCPUs improved prefill by 41.3% and decode by 24.8%. Compared with 4 vCPUs, 8 vCPUs improved prefill by only 5.8% and reduced decode by 4.1%. Four vCPUs are the best balanced result in this workload; eight vCPUs have the highest mean prefill.

Thermal snapshots reached 95 °C on coretemp package/Core 8 and 97 °C on a separate ACPI thermal zone. The readings are point-in-time snapshots, not continuous traces. Runs were ordered 2→4→8 without controlled cool-down; thermal/frequency effects are potential confounders. No throttling counters were captured, so throttling cannot be confirmed or ruled out. See thermal-summary.md.

This remains preliminary (n=3, one 181-token prompt and 128 generated tokens), under KVM-accelerated virtualization. It is not native UEFI boot, Linux-host inference, GPU inference, or Hugging Face parity validation.
