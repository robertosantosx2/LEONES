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
