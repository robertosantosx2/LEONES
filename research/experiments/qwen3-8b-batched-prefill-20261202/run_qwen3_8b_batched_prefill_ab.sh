#!/usr/bin/env bash
# Qwen3-8B Q8_0: upstream #80 batched prefill (32 tokens) vs token-wise.
# Same binary, model, prompts, context, threads and CPU affinity; paired A/B.
set -Eeuo pipefail

UPSTREAM_COMMIT="3acd9ddcb2a930165bd14ff3a8e678315a519977" # merge commit #80
UPSTREAM_URL="https://github.com/alesha-pro/llm.asm.git"
MODEL="${QWEN3_8B_ASMBIN:-$HOME/models/qwen3-8b-q8_0.asmbin}"
EXPECTED_MODEL_SHA="7ec60f1784797259fad13e13339f342a9fb84881cc9dd6ac4513b7777d0a5c5f"
EXPECTED_MODEL_BYTES=8713535680
CONTEXT=2048
THREADS=4
PAIRS=10
WARMUPS=2
TIMEOUT_SECONDS=900
MIN_MEM_KB=6291456
MIN_SWAP_KB=$((8 * 1024 * 1024))
MIN_RUNTIME_MEM_KB=$((2 * 1024 * 1024))
MIN_RUNTIME_SWAP_KB=$((2 * 1024 * 1024))
PROMPT1="¿Cómo optimizarías la ejecución de un LLM de 8.000 millones de parámetros utilizando exclusivamente CPU? Analiza cuantización, SIMD, AVX2/AVX-VNNI, paralelización, jerarquía de caché, ancho de banda de memoria, KV-cache y optimizaciones del runtime. Distingue las mejoras de prefill de las de generación y propón una configuración práctica para un Intel Core i7-12650H con 16 GB de RAM."
PROMPT2="A partir de tu análisis, diseña un plan de optimización experimental para Qwen3-8B ejecutándose exclusivamente en CPU. Prioriza las mejoras medibles, establece un orden de pruebas y define qué métricas debemos registrar para demostrar que cada optimización funciona. No presupongas que disponemos de GPU."

need_commands() {
  local cmd
  for cmd in git make nasm ld objcopy python3 sha256sum stat awk sed grep timeout taskset setsid nohup nice ionice; do
    command -v "$cmd" >/dev/null 2>&1 || { echo "ERROR: falta el comando $cmd" >&2; exit 2; }
  done
  [[ -x /usr/bin/time ]] || { echo "ERROR: falta /usr/bin/time" >&2; exit 2; }
}
check_resources() {
  local mem swap
  mem="$(awk '/^MemAvailable:/ {print $2}' /proc/meminfo)"
  swap="$(awk '/^SwapFree:/ {print $2}' /proc/meminfo)"
  (( mem >= MIN_MEM_KB )) || { echo "BLOCKED: MemAvailable < 6 GiB ($mem KiB)" >&2; return 1; }
  (( swap >= MIN_SWAP_KB )) || { echo "BLOCKED: SwapFree < 8 GiB ($swap KiB)" >&2; return 1; }
  printf '%s %s\n' "$mem" "$swap"
}
validate_model() {
  [[ -s "$MODEL" ]] || { echo "ERROR: no existe el modelo: $MODEL" >&2; return 1; }
  [[ "$(stat -c '%s' "$MODEL")" == "$EXPECTED_MODEL_BYTES" ]] || { echo "ERROR: tamaño ASMBIN inesperado" >&2; return 1; }
  [[ "$(sha256sum "$MODEL" | awk '{print $1}')" == "$EXPECTED_MODEL_SHA" ]] || { echo "ERROR: SHA-256 del modelo no coincide" >&2; return 1; }
  echo "MODEL_VALIDATION=PASS"
}
parse_marker_counts() {
  local marker="$1" file="$2"
  awk -v marker="$marker" '
    index($0, marker) {
      value = substr($0, index($0, marker) + length(marker))
      sub(/^[[:space:]]*/, "", value); sub(/[[:space:]]*$/, "", value)
      if (value ~ /^[0-9]+$/) { print value; next }
      if (value ~ /^[0-9]+(,[0-9]+)+$/) { n=split(value, ids, ","); print n; next }
      exit 2
    }
  ' "$file"
}
worker() {
  WORKER_JOB="$1"
  local job="$WORKER_JOB"
  finish() {
    local rc=$?
    trap - EXIT
    {
      echo "STATUS=$([[ $rc -eq 0 ]] && echo PASS || echo FAIL)"
      echo "EXIT_CODE=$rc"
      echo "UPSTREAM_COMMIT=$UPSTREAM_COMMIT"
      echo "MODEL_SHA256=$EXPECTED_MODEL_SHA"
      echo "ENDED_UTC=$(date -u +%FT%TZ)"
    } >> "$WORKER_JOB/run.state"
    (cd "$WORKER_JOB" && find . -type f ! -name SHA256SUMS -print0 | sort -z | xargs -0 sha256sum > SHA256SUMS) || true
    exit "$rc"
  }
  trap finish EXIT
  ulimit -c 0
  export CUDA_VISIBLE_DEVICES="" NVIDIA_VISIBLE_DEVICES=void
  export OPENBLAS_NUM_THREADS=1 OMP_NUM_THREADS=1 MKL_NUM_THREADS=1
  local src="$job/source" bin="$job/bin/asm-llm" round first second
  mkdir -p "$src" "$job/bin" "$job/runs"
  printf '%s\n%s\n/quit\n' "$PROMPT1" "$PROMPT2" > "$job/chat.input"
  sha256sum "$job/chat.input" > "$job/chat.input.sha256"

  echo "===== FETCH EXACT UPSTREAM #80 MERGE COMMIT ====="
  git init -q "$src"
  git -C "$src" remote add origin "$UPSTREAM_URL"
  git -C "$src" fetch --no-tags --depth=1 origin "$UPSTREAM_COMMIT"
  git -C "$src" checkout --detach -q FETCH_HEAD
  [[ "$(git -C "$src" rev-parse HEAD)" == "$UPSTREAM_COMMIT" ]]
  echo "===== BUILD FAST_Q8=1 ====="
  make -C "$src" inference FAST_Q8=1
  [[ -x "$src/build/asm-llm" ]] || { echo "ERROR: no se generó build/asm-llm" >&2; return 10; }
  cp "$src/build/asm-llm" "$bin"
  sha256sum "$bin" | tee "$job/binary.sha256"
  "$bin" --help > "$job/help.txt" 2>&1 || true
  grep -q -- '--no-batch' "$job/help.txt" || { echo "ERROR: el binario no reconoce --no-batch" >&2; return 11; }

  printf 'round\tvariant\tprompt1_tokens\tprompt2_tokens\telapsed_s\trss_kb\tmajor_faults\tminor_faults\tswapin_pages\tswapout_pages\tprefill1_ms\tprefill1_tps\tprefill2_ms\tprefill2_tps\n' > "$job/results.tsv"
  run_one() {
    local round variant measured dir
    round="$1"
    variant="$2"
    measured="$3"
    dir="$job/runs/$round-$variant"
    local args=() rc time_values rss elapsed major minor exit_code swap_before swap_after swapin swapout
    local -a prompts prefill_ms prefill_tps
    mkdir -p "$dir"
    read -r mem_kb swap_kb < <(awk '/^MemAvailable:/ {m=$2} /^SwapFree:/ {s=$2} END {print m,s}' /proc/meminfo)
    (( mem_kb >= MIN_RUNTIME_MEM_KB && swap_kb >= MIN_RUNTIME_SWAP_KB )) || {
      echo "BLOCKED: runtime resource floor MemAvailable=$mem_kb SwapFree=$swap_kb" >&2; return 19;
    }
    [[ "$variant" == "tokenwise" ]] && args+=(--no-batch)
    swap_before="$(awk '/^pswpin / {i=$2} /^pswpout / {o=$2} END {print i+0, o+0}' /proc/vmstat)"
    echo "RUN_BEGIN round=$round variant=$variant measured=$measured"
    set +e
    /usr/bin/time -f 'RSS=%M ELAPSED=%e MAJOR=%F MINOR=%R EXIT=%x' -o "$dir/time.txt" \
      timeout "$TIMEOUT_SECONDS" taskset -c 4-7 "$bin" -m "$MODEL" -n 1 -c "$CONTEXT" -t "$THREADS" --chat --print-tokens "${args[@]}" \
      < "$job/chat.input" > "$dir/chat.stdout" 2> "$dir/chat.stderr"
    rc=$?
    set -e
    [[ "$rc" -eq 0 ]] || { echo "ERROR: $round/$variant exited $rc" >&2; tail -50 "$dir/chat.stderr" >&2; return 20; }
    mapfile -t prompts < <(parse_marker_counts PROMPT_TOKENS: "$dir/chat.stderr")
    (( ${#prompts[@]} == 2 )) || { echo "ERROR: faltan marcadores PROMPT_TOKENS" >&2; return 21; }
    [[ "${prompts[0]}" == 130 && "${prompts[1]}" == 84 ]] || { echo "ERROR: recuento de tokens cambió: ${prompts[*]}" >&2; return 22; }
    mapfile -t prefill_ms < <(sed -nE 's/.*prefill: [0-9]+ tok in ([0-9.]+) ms.*/\1/p' "$dir/chat.stderr")
    mapfile -t prefill_tps < <(sed -nE 's/.*prefill: [0-9]+ tok in [0-9.]+ ms \(([0-9.]+) tok\/s\).*/\1/p' "$dir/chat.stderr")
    (( ${#prefill_ms[@]} == 2 && ${#prefill_tps[@]} == 2 )) || { echo "ERROR: faltan métricas prefill" >&2; grep -E 'prefill|PROMPT_TOKENS' "$dir/chat.stderr" >&2; return 23; }
    time_values="$(sed -nE 's/.*RSS=([0-9]+) ELAPSED=([0-9.]+) MAJOR=([0-9]+) MINOR=([0-9]+) EXIT=([0-9]+).*/\1 \2 \3 \4 \5/p' "$dir/time.txt" | tail -n1)"
    [[ -n "$time_values" ]] || { echo "ERROR: no se pudo leer /usr/bin/time" >&2; return 24; }
    read -r rss elapsed major minor exit_code <<< "$time_values"
    swap_after="$(awk '/^pswpin / {i=$2} /^pswpout / {o=$2} END {print i+0, o+0}' /proc/vmstat)"
    read -r swapin swapout < <(python3 - "$swap_before" "$swap_after" <<'PY'
import sys
a=list(map(int,sys.argv[1].split())); b=list(map(int,sys.argv[2].split()))
print(max(0,b[0]-a[0]),max(0,b[1]-a[1]))
PY
)
    [[ "$exit_code" == 0 ]] || { echo "ERROR: timed exit=$exit_code" >&2; return 25; }
    if [[ "$measured" == yes ]]; then
      printf '%s\t%s\t%s\t%s\t%s\t%s\t%s\t%s\t%s\t%s\t%s\t%s\t%s\t%s\n' \
        "$round" "$variant" "${prompts[0]}" "${prompts[1]}" "$elapsed" "$rss" "$major" "$minor" "$swapin" "$swapout" \
        "${prefill_ms[0]}" "${prefill_tps[0]}" "${prefill_ms[1]}" "${prefill_tps[1]}" >> "$job/results.tsv"
    fi
    echo "RUN_PASS round=$round variant=$variant measured=$measured elapsed=$elapsed rss_kb=$rss prefill_tps=${prefill_tps[*]}"
    read -r mem_kb swap_kb < <(awk '/^MemAvailable:/ {m=$2} /^SwapFree:/ {s=$2} END {print m,s}' /proc/meminfo)
    (( mem_kb >= MIN_RUNTIME_MEM_KB && swap_kb >= MIN_RUNTIME_SWAP_KB )) || { echo "BLOCKED: recursos por debajo del mínimo" >&2; return 26; }
    [[ "$(sha256sum "$MODEL" | awk '{print $1}')" == "$EXPECTED_MODEL_SHA" ]] || { echo "ERROR: cambió el SHA del modelo" >&2; return 27; }
  }

  echo "===== WARMUPS (NO SE INCLUYEN EN ESTADÍSTICAS) ====="
  run_one WARMUP batch32 no
  run_one WARMUP tokenwise no
  echo "===== $PAIRS PAREJAS A/B ====="
  for round in $(seq -w 1 "$PAIRS"); do
    if (( 10#$round % 2 == 1 )); then first=batch32; second=tokenwise; else first=tokenwise; second=batch32; fi
    run_one "ROUND-$round" "$first" yes
    run_one "ROUND-$round" "$second" yes
  done
  python3 - "$job/results.tsv" "$job/summary.txt" <<'PY'
import csv, math, statistics, sys
rows=list(csv.DictReader(open(sys.argv[1], newline="", encoding="utf-8"), delimiter="\t"))
assert len(rows)==20, f"expected 20 measured rows, got {len(rows)}"
by={}
for r in rows: by.setdefault(r["round"],{})[r["variant"]]=r
pairs=sorted(by)
assert len(pairs)==10
def pf(r): return float(r["prefill1_ms"])+float(r["prefill2_ms"])
def ci(x):
    m=statistics.mean(x); s=statistics.stdev(x); d=2.262157*s/math.sqrt(len(x))
    return m,m-d,m+d
lines=["STATUS=ANALYSIS_PASS","UPSTREAM_COMMIT=3acd9ddcb2a930165bd14ff3a8e678315a519977",
       "MODEL_SHA256=7ec60f1784797259fad13e13339f342a9fb84881cc9dd6ac4513b7777d0a5c5f",
       "CONTEXT=2048","THREADS=4","CPU_AFFINITY=4-7","FAST_Q8=1","BATCH_TOKENS=32",
       "PROMPT_TOKENS_PER_RUN=214","PAIRS=10","MEASURED_RUNS=20","WARMUPS=2"]
for variant in ("batch32","tokenwise"):
    rs=[r for r in rows if r["variant"]==variant]
    total_ms=sum(pf(r) for r in rs)
    lines += [f"{variant.upper()}_AGG_PREFILL_TOKENS_PER_SECOND={214*len(rs)/(total_ms/1000):.4f}",
              f"{variant.upper()}_MEDIAN_PREFILL_MS_PER_RUN={statistics.median(pf(r) for r in rs):.3f}",
              f"{variant.upper()}_MAX_ELAPSED_S={max(float(r['elapsed_s']) for r in rs):.3f}",
              f"{variant.upper()}_MAX_RSS_KB={max(int(r['rss_kb']) for r in rs)}",
              f"{variant.upper()}_SWAPIN_PAGES={sum(int(r['swapin_pages']) for r in rs)}",
              f"{variant.upper()}_SWAPOUT_PAGES={sum(int(r['swapout_pages']) for r in rs)}"]
diff=[pf(by[k]["tokenwise"])-pf(by[k]["batch32"]) for k in pairs]
m,lo,hi=ci(diff)
batch_tps=214*10/sum(pf(r) for r in rows if r["variant"]=="batch32")*1000
token_tps=214*10/sum(pf(r) for r in rows if r["variant"]=="tokenwise")*1000
speedup=(batch_tps/token_tps-1)*100
if lo>0:
    interpretation="PAIRED_95CI_EXCLUDES_ZERO_BATCH32_FASTER"
elif hi<0:
    interpretation="PAIRED_95CI_EXCLUDES_ZERO_TOKENWISE_FASTER"
else:
    interpretation="PAIRED_95CI_INCLUDES_ZERO_NO_CONCLUSIVE_DIFFERENCE"
lines += [f"BATCH32_PREFILL_SPEEDUP_PERCENT={speedup:.3f}",
          f"TOKENWISE_MINUS_BATCH32_PREFILL_MS_MEAN={m:.3f}",
          f"TOKENWISE_MINUS_BATCH32_PREFILL_MS_PAIRED_95CI={lo:.3f},{hi:.3f}",
          f"PAIRS_FAVORING_BATCH32={sum(x>0 for x in diff)}",
          f"PAIRS_FAVORING_TOKENWISE={sum(x<0 for x in diff)}",
          "P_VALUE=NOT_COMPUTED",
          f"INTERPRETATION={interpretation}"]
open(sys.argv[2],"w",encoding="utf-8").write("\n".join(lines)+"\n")
print("\n".join(lines))
PY
  echo "CAMPAIGN_COMPLETE job=$job"
}

if [[ "${1:-}" == "--worker" ]]; then worker "$2"; exit $?; fi
need_commands
taskset -c 4-7 true || { echo "ERROR: CPUs 4-7 no disponibles" >&2; exit 2; }
read -r MEM_AVAILABLE_KB SWAP_FREE_KB < <(check_resources)
validate_model
TAG="qwen3-8b-batched-prefill-10pairs-ctx2048-$(date +%Y%m%d-%H%M%S)"
JOB="$HOME/.local/state/$TAG"
[[ ! -e "$JOB" ]] || { echo "ERROR: existe JOB $JOB" >&2; exit 2; }
mkdir -p "$JOB"
cp "$(realpath "$0")" "$JOB/runner.sh"
{
  echo "STATUS=RUNNING"; echo "MODEL=$MODEL"; echo "MODEL_SHA256=$EXPECTED_MODEL_SHA"
  echo "MODEL_BYTES=$EXPECTED_MODEL_BYTES"; echo "UPSTREAM_COMMIT=$UPSTREAM_COMMIT"
  echo "CONTEXT=$CONTEXT"; echo "THREADS=$THREADS"; echo "CPU_AFFINITY=4-7"
  echo "PAIRS=$PAIRS"; echo "WARMUPS=$WARMUPS"; echo "FAST_Q8=1"
  echo "MEM_AVAILABLE_KB=$MEM_AVAILABLE_KB"; echo "SWAP_FREE_KB=$SWAP_FREE_KB"
  echo "STARTED_UTC=$(date -u +%FT%TZ)"
} > "$JOB/run.state"
: > "$JOB/run.log"
nohup setsid nice -n 10 ionice -c 2 -n 7 bash "$JOB/runner.sh" --worker "$JOB" > "$JOB/run.log" 2>&1 < /dev/null &
PID=$!
echo "$PID" > "$JOB/run.pid"
printf 'PID=%s\nJOB=%s\nLOG=%s\nSTATE=%s\n' "$PID" "$JOB" "$JOB/run.log" "$JOB/run.state"
