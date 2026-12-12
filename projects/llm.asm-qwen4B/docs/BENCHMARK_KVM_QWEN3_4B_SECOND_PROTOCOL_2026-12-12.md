# Qwen3-4B second KVM benchmark — protocol proposal

**Target date:** 2026-12-12  
**Model:** Qwen3-4B Q8_0 ASMBIN v2, SHA-256 `8d93d50192f834d592b3ac97ad333472d054b38aee9d609356eb57dd050bf7bc`  
**Runtime:** OVMF + llm.asm bare-metal kernel under QEMU/KVM on MSI; context 1024.

## Motivation
The first nine-run campaign used a 13-token prompt and only 13 generated tokens (EOS). It is useful for a short-turn comparison, but too small to characterize prefill under meaningful input or sustained decode. This second campaign must increase prompt and generation lengths while keeping the 2/4/8-vCPU comparison.

## Proposed workload
- One controlled prompt of approximately 150–180 tokens, kept below the 1024-byte serial REPL line limit (the current kernel uses `LINE_BUF_SIZE=1024`).
- Ask for a structured multi-item continuation so greedy decoding is less likely to stop immediately at EOS.
- `/max 128` for generation, record the actual generated token count; do not assume all 128 are produced.
- Fixed greedy sampling, fixed context 1024 and identical prompt bytes in every run.
- Run 2, 4 and 8 vCPUs in interleaved order for three rounds (nine independent boots), matching the first campaign's ordering.

## Measurements and acceptance
Record separately:
- Actual prompt tokens, prefill milliseconds and tok/s.
- Actual generated tokens, decode milliseconds and tok/s.
- Requested/online vCPU count and `/status`.
- QEMU exit code and clean `/halt`.
- Host CPU frequency/temperature before and after each run where available.

A run is valid only if model loading completes, the expected SMP count is online, inference completes, `/status` returns `ready=true`, and QEMU exits 0 after `/halt`. Keep failed attempts and logs; never silently replace a failed row.

## Controls
- Use KVM, `-cpu host -m 8G`; do not compare TCG values with KVM.
- Use isolated OVMF vars copies and the already verified per-thread ESPs.
- Do not modify the original model or the original ESP.
- Do not run competing model workloads during the campaign.
- Allow the machine to cool to a consistent idle state before starting; monitor thermal/frequency data without changing BIOS or driver settings.
- Keep the same host power profile for all nine runs.

## Reporting
Publish raw per-run rows, timestamps, state, complete logs, exact prompt text and SHA-256 of the prompt. Report arithmetic mean, standard deviation, min/max, and percentage scaling for prefill and decode separately. If the run-to-run spread is large, add repetitions before drawing conclusions.

This is a KVM virtualized bare-metal-kernel benchmark, not native UEFI boot, Linux-host inference, GPU inference, or Hugging Face parity validation.
