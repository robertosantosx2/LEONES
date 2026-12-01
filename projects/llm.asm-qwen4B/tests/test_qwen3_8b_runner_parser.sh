#!/usr/bin/env bash
set -Eeuo pipefail

ROOT="$(cd -- "$(dirname -- "${BASH_SOURCE[0]}")/../../../../.." && pwd)"
RUNNER="$ROOT/projects/llm.asm-qwen4B/tools/run_qwen3_8b_avx2_vnni_ab_10x512_msi.sh"
FIXTURE="$(mktemp)"
trap 'rm -f "$FIXTURE"' EXIT

bash -n "$RUNNER"

cat > "$FIXTURE" <<'LOG'
asm-llm> PROMPT_TOKENS: 130
asm-llm> GEN_TOKENS: 512
asm-llm> prefill: 130 tok in 25502.20 ms (5.10 tok/s)
asm-llm> decode: 512 tok in 110165.45 ms (4.64 tok/s)
asm-llm> PROMPT_TOKENS: 84
asm-llm> GEN_TOKENS: 512
asm-llm> prefill: 84 tok in 16797.08 ms (5.00 tok/s)
asm-llm> decode: 512 tok in 114284.30 ms (4.47 tok/s)
LOG

mapfile -t prompt_counts < <(sed -n 's/.*PROMPT_TOKENS:[[:space:]]*//p' "$FIXTURE" | awk -F, '{gsub(/[[:space:]]/,""); print NF}')
mapfile -t gen_counts < <(sed -n 's/.*GEN_TOKENS:[[:space:]]*//p' "$FIXTURE" | awk -F, '{gsub(/[[:space:]]/,""); print NF}')
[[ "${#prompt_counts[@]}" -eq 2 && "${#gen_counts[@]}" -eq 2 ]]
[[ "${prompt_counts[0]}" == 130 && "${prompt_counts[1]}" == 84 ]]
[[ "${gen_counts[0]}" == 512 && "${gen_counts[1]}" == 512 ]]

mapfile -t prefill_ms < <(sed -nE 's/.*prefill: [0-9]+ tok in ([0-9.]+) ms.*/\1/p' "$FIXTURE")
mapfile -t decode_ms < <(sed -nE 's/.*decode *: [0-9]+ tok in ([0-9.]+) ms.*/\1/p' "$FIXTURE")
[[ "${#prefill_ms[@]}" -eq 2 && "${#decode_ms[@]}" -eq 2 ]]
[[ "${prefill_ms[0]}" == 25502.20 && "${prefill_ms[1]}" == 16797.08 ]]
[[ "${decode_ms[0]}" == 110165.45 && "${decode_ms[1]}" == 114284.30 ]]

echo "PASS: bash syntax; interactive marker parser; prompt=130,84; generation=512,512; prefill/decode metrics=2+2"
