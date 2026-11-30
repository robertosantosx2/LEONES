#!/usr/bin/env bash
# Qwen3-8B CPU-only AVX2 vs AVX-VNNI campaign: 10 paired rounds, 2x512 tokens.
# ASMBIN byte-112 untied-LM-head contract is provisional and requires explicit opt-in.
set -Eeuo pipefail

BRANCH="research/llm-asm-qwen8b-2026-11-30"
UPSTREAM_COMMIT="48feccbfd57cb669440f31ff64958d95bb8b848e"
UPSTREAM_URL="https://github.com/alesha-pro/llm.asm.git"
REPO_URL="https://github.com/robertosantosx2/LEONES.git"
MODEL="${QWEN3_8B_ASMBIN:-$HOME/models/qwen3-8b-q8_0.asmbin}"
MANIFEST="$MODEL.manifest.json"
CONTEXT=2048
MAX_TOKENS=512
THREADS=4
PAIRS=10
TIMEOUT_SECONDS=1200
MIN_MEM_KB=5767168
MIN_SWAP_KB=$((8 * 1024 * 1024))
MIN_RUNTIME_MEM_KB=$((2 * 1024 * 1024))
MIN_RUNTIME_SWAP_KB=$((2 * 1024 * 1024))
EXPECTED_MODEL_SHA="7ec60f1784797259fad13e13339f342a9fb84881cc9dd6ac4513b7777d0a5c5f"
EXPECTED_MODEL_BYTES=8713535680
EXPECTED_VNNI_MATMUL_BLOB="32b3ff6346491cbb249daeea27d1da671a33bc32"
EXPECTED_VNNI_THREADS_BLOB="405329b6c197e1a9f287bfe34aed5b20b8a9a37f"
VNNI_MATMUL_PATH="projects/llm.asm-qwen4B/artifacts/msi-2026-11-29/avx-vnni-q8/integration/matmul.asm"
VNNI_THREADS_PATH="projects/llm.asm-qwen4B/artifacts/msi-2026-11-29/avx-vnni-q8/integration/threads.asm"
PROMPT1="¿Cómo optimizarías la ejecución de un LLM de 8.000 millones de parámetros utilizando exclusivamente CPU? Analiza cuantización, SIMD, AVX2/AVX-VNNI, paralelización, jerarquía de caché, ancho de banda de memoria, KV-cache y optimizaciones del runtime. Distingue las mejoras de prefill de las de generación y propón una configuración práctica para un Intel Core i7-12650H con 16 GB de RAM."
PROMPT2="A partir de tu análisis, diseña un plan de optimización experimental para Qwen3-8B ejecutándose exclusivamente en CPU. Prioriza las mejoras medibles, establece un orden de pruebas y define qué métricas debemos registrar para demostrar que cada optimización funciona. No presupongas que disponemos de GPU."

if [[ "${ALLOW_PROVISIONAL_LM_HEAD_CONTRACT:-0}" != "1" ]]; then
  echo "BLOCKED: set ALLOW_PROVISIONAL_LM_HEAD_CONTRACT=1 only if you accept the provisional byte-112 LM-head contract." >&2
  exit 3
fi
SCRIPT_PATH="$(realpath "$0")"

need_commands() {
  local cmd
  for cmd in git tar python3 sha256sum stat awk sed grep timeout taskset setsid nohup nice ionice make nasm gcc ld; do
    command -v "$cmd" >/dev/null 2>&1 || { echo "ERROR: missing command: $cmd" >&2; exit 2; }
  done
  [[ -x /usr/bin/time ]] || { echo "ERROR: /usr/bin/time missing" >&2; exit 2; }
}
check_resources() {
  local mem swap
  mem="$(awk '/^MemAvailable:/ {print $2}' /proc/meminfo)"
  swap="$(awk '/^SwapFree:/ {print $2}' /proc/meminfo)"
  (( mem >= MIN_MEM_KB )) || { echo "ERROR: require >=6 GiB MemAvailable; found $mem KiB" >&2; return 1; }
  (( swap >= MIN_SWAP_KB )) || { echo "ERROR: require >=8 GiB free swap; found $swap KiB" >&2; return 1; }
  printf '%s %s\n' "$mem" "$swap"
}
validate_model() {
  [[ -s "$MODEL" && -s "$MANIFEST" ]] || { echo "ERROR: ASMBIN or manifest missing" >&2; return 1; }
  [[ "$(stat -c '%s' "$MODEL")" == "$EXPECTED_MODEL_BYTES" ]] || { echo "ERROR: unexpected ASMBIN size" >&2; return 1; }
  [[ "$(sha256sum "$MODEL" | awk '{print $1}')" == "$EXPECTED_MODEL_SHA" ]] || { echo "ERROR: ASMBIN SHA-256 mismatch" >&2; return 1; }
  python3 - "$MODEL" "$MANIFEST" "$EXPECTED_MODEL_SHA" "$EXPECTED_MODEL_BYTES" <<'PY'
import hashlib, json, pathlib, sys
model = pathlib.Path(sys.argv[1])
manifest = json.loads(pathlib.Path(sys.argv[2]).read_text(encoding="utf-8"))
h = hashlib.sha256()
with model.open("rb") as f:
    for block in iter(lambda: f.read(4 * 1024 * 1024), b""):
        h.update(block)
assert h.hexdigest() == sys.argv[3]
assert model.stat().st_size == int(sys.argv[4])
assert manifest["format"] == "ASMBIN v2"
assert manifest["output"]["sha256"] == sys.argv[3]
assert manifest["output"]["bytes"] == int(sys.argv[4])
assert manifest["dimensions"]["off_lm_head"] > 0
assert manifest["dimensions"]["lm_head_bytes"] > 0
assert manifest["tokenizer_check"]["valid"] is True
print("ASMBIN v2 / tokenizer / independent LM-head manifest: PASS")
PY
}

worker() {
  local job="$1"
  local src="$job/leones-source"
  local leones_git="$job/leones-git"
  local upstream_git="$job/upstream-git"
  local project="$src/projects/llm.asm-qwen4B"
  local build_root="$job/build"
  local bins="$job/bin"
  local leones_commit=""
  finish() {
    local rc=$?
    trap - EXIT
    if (( rc == 0 )); then
      {
        echo "STATUS=PASS"; echo "EXIT_CODE=0"
        echo "LEONES_COMMIT=$leones_commit"; echo "UPSTREAM_COMMIT=$UPSTREAM_COMMIT"
        echo "MODEL_SHA256=$EXPECTED_MODEL_SHA"; echo "CONTEXT=$CONTEXT"
        echo "MAX_TOKENS_PER_TURN=$MAX_TOKENS"; echo "TURNS_PER_RUN=2"
        echo "PAIRS=$PAIRS"; echo "MEASURED_RUNS=$((PAIRS * 2))"; echo "WARMUPS=2"
        echo "THREADS=$THREADS"; echo "CPU_AFFINITY=4-7"; echo "FAST_Q8=1"
        echo "ENDED_UTC=$(date -u +%FT%TZ)"
      } >> "$job/run.state"
    else
      {
        echo "STATUS=FAIL"; echo "EXIT_CODE=$rc"
        echo "LEONES_COMMIT=${leones_commit:-unknown}"
        echo "UPSTREAM_COMMIT=$UPSTREAM_COMMIT"; echo "ENDED_UTC=$(date -u +%FT%TZ)"
      } >> "$job/run.state"
    fi
    if [[ -d "$job" ]]; then
      (cd "$job" && find . -type f ! -name SHA256SUMS -print0 | sort -z | xargs -0 sha256sum > SHA256SUMS)
    fi
    exit "$rc"
  }
  trap finish EXIT
  ulimit -c 0
  export CUDA_VISIBLE_DEVICES="" NVIDIA_VISIBLE_DEVICES=void
  export OPENBLAS_NUM_THREADS=1 OMP_NUM_THREADS=1 MKL_NUM_THREADS=1
  mkdir -p "$src" "$build_root" "$bins" "$job/runs"
  printf '%s\n%s\n/quit\n' "$PROMPT1" "$PROMPT2" > "$job/chat.input"
  sha256sum "$job/chat.input" | tee "$job/chat.input.sha256"

  echo "===== FETCH PINNED UPSTREAM AND LEONES BRANCH ====="
  git init -q "$upstream_git"
  git -C "$upstream_git" remote add origin "$UPSTREAM_URL"
  git -C "$upstream_git" fetch --no-tags --depth=1 origin "$UPSTREAM_COMMIT"
  git -C "$upstream_git" checkout --detach -q FETCH_HEAD
  [[ "$(git -C "$upstream_git" rev-parse HEAD)" == "$UPSTREAM_COMMIT" ]]
  git init -q "$leones_git"
  git -C "$leones_git" remote add origin "$REPO_URL"
  git -C "$leones_git" fetch --no-tags --depth=1 origin "$BRANCH"
  leones_commit="$(git -C "$leones_git" rev-parse FETCH_HEAD)"
  git -C "$leones_git" checkout --detach -q FETCH_HEAD
  git -C "$leones_git" archive "$leones_commit" projects/llm.asm-qwen4B | tar -x -C "$src"

  local matmul_blob threads_blob variant dir
  matmul_blob="$(git -C "$leones_git" rev-parse "$leones_commit:$VNNI_MATMUL_PATH")"
  threads_blob="$(git -C "$leones_git" rev-parse "$leones_commit:$VNNI_THREADS_PATH")"
  [[ "$matmul_blob" == "$EXPECTED_VNNI_MATMUL_BLOB" ]] || { echo "ERROR: audited VNNI matmul source blob changed" >&2; exit 10; }
  [[ "$threads_blob" == "$EXPECTED_VNNI_THREADS_BLOB" ]] || { echo "ERROR: audited VNNI threads source blob changed" >&2; exit 11; }

  echo "===== BUILD AVX2 BASELINE AND AVX-VNNI VARIANT (FAST_Q8=1) ====="
  for variant in avx2 vnni; do
    dir="$build_root/$variant"
    mkdir -p "$dir"
    git init -q "$dir"
    git -C "$upstream_git" archive "$UPSTREAM_COMMIT" | tar -x -C "$dir"
    cp "$project/tools/asmbin_validate.asm" "$dir/shared/asmbin_validate.asm"
    if [[ "$variant" == "vnni" ]]; then
      cp "$src/$VNNI_MATMUL_PATH" "$dir/shared/matmul.asm"
      cp "$src/$VNNI_THREADS_PATH" "$dir/shared/threads.asm"
    fi
    git -C "$dir" add -A
    git -C "$dir" apply --check --whitespace=error "$project/patches/upstream-model-init-guard.patch"
    git -C "$dir" apply --whitespace=error "$project/patches/upstream-model-init-guard.patch"
    git -C "$dir" apply --check --whitespace=error "$project/patches/upstream-untied-lm-head-runtime.patch"
    git -C "$dir" apply --whitespace=error "$project/patches/upstream-untied-lm-head-runtime.patch"
    git -C "$dir" diff --check
    make -C "$dir" inference FAST_Q8=1
    [[ -x "$dir/build/asm-llm" ]] || { echo "ERROR: missing $variant inference binary" >&2; exit 12; }
    cp "$dir/build/asm-llm" "$bins/asm-llm-$variant"
    sha256sum "$bins/asm-llm-$variant" | tee "$job/binary-$variant.sha256"
  done

  printf 'round\tvariant\tprompt1\tprompt2\tgen1\tgen2\tprefill1_ms\tprefill1_tps\tprefill2_ms\tprefill2_tps\tdecode1_ms\tdecode1_tps\tdecode2_ms\tdecode2_tps\telapsed_s\trss_kb\tmajor_faults\tminor_faults\texit\n' > "$job/results.tsv"

  check_runtime_resources() {
    awk '/^MemAvailable:/ {m=$2} /^SwapFree:/ {s=$2} END {printf "%d %d\n",m,s}' /proc/meminfo
  }
  run_one() {
    local round="$1" variant="$2" measured="$3"
    local bin="$bins/asm-llm-$variant"
    local dir="$job/runs/$round-$variant"
    local rc time_values rss elapsed major minor exit_code
    local -a prompt_counts gen_counts prefill_ms prefill_tps decode_ms decode_tps
    mkdir -p "$dir"
    read -r mem_kb swap_kb < <(check_runtime_resources)
    (( mem_kb >= MIN_RUNTIME_MEM_KB && swap_kb >= MIN_RUNTIME_SWAP_KB )) || {
      echo "ERROR: runtime resource floor reached before $round/$variant" >&2
      return 19
    }
    echo "RUN_BEGIN round=$round variant=$variant measured=$measured context=$CONTEXT max_tokens=$MAX_TOKENS"
    set +e
    /usr/bin/time -f 'RSS=%M ELAPSED=%e MAJOR=%F MINOR=%R EXIT=%x' -o "$dir/time.txt" \
      timeout "$TIMEOUT_SECONDS" taskset -c 4-7 "$bin" \
      -m "$MODEL" -n "$MAX_TOKENS" -c "$CONTEXT" -t "$THREADS" --chat --print-tokens \
      < "$job/chat.input" > "$dir/chat.stdout" 2> "$dir/chat.stderr"
    rc=$?
    set -e
    [[ "$rc" -eq 0 ]] || { echo "ERROR: $round/$variant exited $rc" >&2; cat "$dir/chat.stderr" >&2; return 20; }

    mapfile -t prompt_counts < <(sed -n 's/^PROMPT_TOKENS:[[:space:]]*//p' "$dir/chat.stderr" | awk -F, '{gsub(/[[:space:]]/,""); print NF}')
    mapfile -t gen_counts < <(sed -n 's/^GEN_TOKENS:[[:space:]]*//p' "$dir/chat.stderr" | awk -F, '{gsub(/[[:space:]]/,""); print NF}')
    (( ${#prompt_counts[@]} == 2 && ${#gen_counts[@]} == 2 )) || { echo "ERROR: expected 2 prompt and 2 generation token markers in $round/$variant" >&2; return 21; }
    [[ "${prompt_counts[0]}" == "130" && "${prompt_counts[1]}" == "84" ]] || { echo "ERROR: prompt token counts differ from the Qwen3-4B reference (130,84): ${prompt_counts[*]}" >&2; return 22; }
    [[ "${gen_counts[0]}" == "$MAX_TOKENS" && "${gen_counts[1]}" == "$MAX_TOKENS" ]] || { echo "ERROR: expected exactly $MAX_TOKENS generated tokens in each turn; got ${gen_counts[*]}" >&2; return 23; }

    mapfile -t prefill_ms < <(sed -nE 's/.*prefill: [0-9]+ tok in ([0-9.]+) ms.*/\1/p' "$dir/chat.stderr")
    mapfile -t prefill_tps < <(sed -nE 's/.*prefill: [0-9]+ tok in [0-9.]+ ms \(([0-9.]+) tok\/s\).*/\1/p' "$dir/chat.stderr")
    mapfile -t decode_ms < <(sed -nE 's/.*decode *: [0-9]+ tok in ([0-9.]+) ms.*/\1/p' "$dir/chat.stderr")
    mapfile -t decode_tps < <(sed -nE 's/.*decode *: [0-9]+ tok in [0-9.]+ ms \(([0-9.]+) tok\/s.*/\1/p' "$dir/chat.stderr")
    (( ${#prefill_ms[@]} == 2 && ${#prefill_tps[@]} == 2 && ${#decode_ms[@]} == 2 && ${#decode_tps[@]} == 2 )) || {
      echo "ERROR: expected 2 prefill and 2 decode metric lines in $round/$variant" >&2
      grep -E 'prefill|decode|PROMPT_TOKENS|GEN_TOKENS' "$dir/chat.stderr" >&2 || true
      return 24
    }
    time_values="$(sed -nE 's/.*RSS=([0-9]+) ELAPSED=([0-9.]+) MAJOR=([0-9]+) MINOR=([0-9]+) EXIT=([0-9]+).*/\1 \2 \3 \4 \5/p' "$dir/time.txt" | tail -n 1)"
    [[ -n "$time_values" ]] || { echo "ERROR: could not parse /usr/bin/time output" >&2; return 25; }
    read -r rss elapsed major minor exit_code <<< "$time_values"
    [[ "$exit_code" == "0" ]] || { echo "ERROR: timed command exit=$exit_code" >&2; return 26; }

    if [[ "$measured" == "yes" ]]; then
      printf '%s\t%s\t%s\t%s\t%s\t%s\t%s\t%s\t%s\t%s\t%s\t%s\t%s\t%s\t%s\t%s\t%s\t%s\t%s\n' \
        "$round" "$variant" "${prompt_counts[0]}" "${prompt_counts[1]}" "${gen_counts[0]}" "${gen_counts[1]}" \
        "${prefill_ms[0]}" "${prefill_tps[0]}" "${prefill_ms[1]}" "${prefill_tps[1]}" \
        "${decode_ms[0]}" "${decode_tps[0]}" "${decode_ms[1]}" "${decode_tps[1]}" \
        "$elapsed" "$rss" "$major" "$minor" "$exit_code" >> "$job/results.tsv"
    fi
    printf 'RUN_PASS round=%s variant=%s measured=%s elapsed_s=%s rss_kb=%s prefill_tps=%s,%s decode_tps=%s,%s\n' \
      "$round" "$variant" "$measured" "$elapsed" "$rss" "${prefill_tps[0]}" "${prefill_tps[1]}" "${decode_tps[0]}" "${decode_tps[1]}"
    read -r mem_kb swap_kb < <(check_runtime_resources)
    (( mem_kb >= MIN_RUNTIME_MEM_KB && swap_kb >= MIN_RUNTIME_SWAP_KB )) || {
      echo "ERROR: runtime resource floor crossed; MemAvailable=$mem_kb KiB SwapFree=$swap_kb KiB" >&2
      return 27
    }
    [[ "$(sha256sum "$MODEL" | awk '{print $1}')" == "$EXPECTED_MODEL_SHA" ]] || { echo "ERROR: model SHA changed during campaign" >&2; return 28; }
  }

  echo "===== WARMUPS (EXCLUDED FROM STATISTICS) ====="
  run_one WARMUP avx2 no
  run_one WARMUP vnni no

  echo "===== 10 PAIRED A/B ROUNDS: 2 TURNS x 512 TOKENS ====="
  local round first second
  for round in $(seq -w 1 "$PAIRS"); do
    if (( 10#$round % 2 == 1 )); then first=avx2; second=vnni; else first=vnni; second=avx2; fi
    run_one "ROUND-$round" "$first" yes
    run_one "ROUND-$round" "$second" yes
  done

  python3 - "$job/results.tsv" "$job/paired.tsv" "$job/summary.txt" "$EXPECTED_MODEL_SHA" "$CONTEXT" "$MAX_TOKENS" "$PAIRS" <<'PY'
import csv, math, statistics, sys
src, paired_path, summary_path, model_sha, context, max_tokens, pairs = sys.argv[1:]
with open(src, newline="", encoding="utf-8") as f:
    rows = list(csv.DictReader(f, delimiter="\t"))
assert len(rows) == int(pairs)*2, f"expected {int(pairs)*2} rows, got {len(rows)}"
by_round = {}
for r in rows:
    by_round.setdefault(r["round"], {})[r["variant"]] = r
assert len(by_round) == int(pairs)
avx = [float(by_round[k]["avx2"]["elapsed_s"]) for k in sorted(by_round)]
vnn = [float(by_round[k]["vnni"]["elapsed_s"]) for k in sorted(by_round)]
diff = [b-a for a,b in zip(avx,vnn)]
mean_diff = statistics.mean(diff)
sd_diff = statistics.stdev(diff)
margin = 2.262157 * sd_diff / math.sqrt(len(diff))  # 95% Student-t, df=9
def vals(key, variant):
    return [float(r[key]) for r in rows if r["variant"] == variant]
def statline(name, xs):
    mean=statistics.mean(xs); sd=statistics.stdev(xs)
    return [f"{name}_MEAN={mean:.6f}",f"{name}_MEDIAN={statistics.median(xs):.6f}",
            f"{name}_SD={sd:.6f}",f"{name}_CV_PCT={sd/mean*100:.4f}"]
with open(paired_path,"w",encoding="utf-8",newline="") as f:
    w=csv.writer(f,delimiter="\t")
    w.writerow(["round","avx2_elapsed_s","vnni_elapsed_s","vnni_minus_avx2_s","vnni_speedup_pct","avx2_effective_tps","vnni_effective_tps"])
    for k in sorted(by_round):
        a=float(by_round[k]["avx2"]["elapsed_s"]); b=float(by_round[k]["vnni"]["elapsed_s"])
        w.writerow([k,f"{a:.6f}",f"{b:.6f}",f"{b-a:.6f}",f"{(a-b)/a*100:.4f}",f"{1024/a:.6f}",f"{1024/b:.6f}"])
lines=[
 "STATUS=ANALYSIS_PASS",f"MODEL_SHA256={model_sha}",f"CONTEXT={context}",
 f"MAX_TOKENS_PER_TURN={max_tokens}","TURNS_PER_RUN=2",f"PAIRS={pairs}",
 f"MEASURED_RUNS={len(rows)}","WARMUPS=2",
 "METRIC=EFFECTIVE_TOTAL_THROUGHPUT_1024_GENERATED_TOKENS_PER_RUN",
 *statline("AVX2_ELAPSED_S",avx),*statline("VNNI_ELAPSED_S",vnn),
 f"AVX2_EFFECTIVE_TPS={1024/statistics.mean(avx):.6f}",
 f"VNNI_EFFECTIVE_TPS={1024/statistics.mean(vnn):.6f}",
 f"VNNI_SPEEDUP_PCT={(statistics.mean(avx)-statistics.mean(vnn))/statistics.mean(avx)*100:.4f}",
 f"PAIRED_VNNI_MINUS_AVX2_MEAN_S={mean_diff:.6f}",
 f"PAIRED_DIFF_SD_S={sd_diff:.6f}",
 f"PAIRED_DIFF_95CI_LOW_S={mean_diff-margin:.6f}",
 f"PAIRED_DIFF_95CI_HIGH_S={mean_diff+margin:.6f}",
 f"VNNI_WINS={sum(x<0 for x in diff)}",f"AVX2_WINS={sum(x>0 for x in diff)}",
 f"TIES={sum(x==0 for x in diff)}",
 f"AVX2_PREFILL_MEAN_TPS={statistics.mean(vals('prefill1_tps','avx2')+vals('prefill2_tps','avx2')):.6f}",
 f"VNNI_PREFILL_MEAN_TPS={statistics.mean(vals('prefill1_tps','vnni')+vals('prefill2_tps','vnni')):.6f}",
 f"AVX2_DECODE_MEAN_TPS={statistics.mean(vals('decode1_tps','avx2')+vals('decode2_tps','avx2')):.6f}",
 f"VNNI_DECODE_MEAN_TPS={statistics.mean(vals('decode1_tps','vnni')+vals('decode2_tps','vnni')):.6f}",
 f"AVX2_MAX_RSS_KB={max(int(r['rss_kb']) for r in rows if r['variant']=='avx2')}",
 f"VNNI_MAX_RSS_KB={max(int(r['rss_kb']) for r in rows if r['variant']=='vnni')}",
]
with open(summary_path,"w",encoding="utf-8") as f: f.write("\n".join(lines)+"\n")
print("\n".join(lines))
PY

  [[ "$(sha256sum "$MODEL" | awk '{print $1}')" == "$EXPECTED_MODEL_SHA" ]] || { echo "ERROR: final model SHA mismatch" >&2; exit 30; }
  {
    echo "LEONES_COMMIT=$leones_commit"; echo "UPSTREAM_COMMIT=$UPSTREAM_COMMIT"
    echo "MODEL_SHA256=$EXPECTED_MODEL_SHA"; echo "MODEL_BYTES=$EXPECTED_MODEL_BYTES"
    echo "CONTEXT=$CONTEXT"; echo "MAX_TOKENS_PER_TURN=$MAX_TOKENS"; echo "MIN_MEM_KB=$MIN_MEM_KB"
    echo "PAIRS=$PAIRS"; echo "MEASURED_RUNS=$((PAIRS * 2))"
    echo "FAST_Q8=1"; echo "CPU_AFFINITY=4-7"; echo "THREADS=$THREADS"
  } >> "$job/summary.txt"
  (cd "$job" && find . -type f ! -name SHA256SUMS -print0 | sort -z | xargs -0 sha256sum > SHA256SUMS)
  sha256sum "$job/summary.txt" "$job/results.tsv" "$job/paired.tsv" "$job/SHA256SUMS"
  echo "CAMPAIGN_COMPLETE job=$job"
}

if [[ "${1:-}" == "--worker" ]]; then
  worker "$2"
  exit $?
fi

need_commands
grep -qw 'avx_vnni' /proc/cpuinfo || { echo "ERROR: CPU does not expose AVX-VNNI" >&2; exit 2; }
taskset -c 4-7 true || { echo "ERROR: CPU affinity 4-7 unavailable" >&2; exit 2; }
read -r MEM_AVAILABLE_KB SWAP_FREE_KB < <(check_resources)
validate_model
TAG="qwen3-8b-avx2-vnni-10x512-ctx2048-$(date +%Y%m%d-%H%M%S)"
JOB="$HOME/.local/state/$TAG"
[[ ! -e "$JOB" ]] || { echo "ERROR: job directory already exists: $JOB" >&2; exit 2; }
mkdir -p "$JOB"
cp "$SCRIPT_PATH" "$JOB/runner.sh"
RUNNER_SHA="$(sha256sum "$JOB/runner.sh" | awk '{print $1}')"
{
  echo "STATUS=RUNNING"; echo "MODEL_SHA256=$EXPECTED_MODEL_SHA"; echo "MODEL_BYTES=$EXPECTED_MODEL_BYTES"
  echo "MEM_AVAILABLE_KB=$MEM_AVAILABLE_KB"; echo "SWAP_FREE_KB=$SWAP_FREE_KB"
  echo "CONTEXT=$CONTEXT"; echo "MAX_TOKENS_PER_TURN=$MAX_TOKENS"; echo "MIN_MEM_KB=$MIN_MEM_KB"
  echo "PAIRS=$PAIRS"; echo "MEASURED_RUNS=$((PAIRS * 2))"; echo "WARMUPS=2"
  echo "FAST_Q8=1"; echo "CPU_AFFINITY=4-7"; echo "THREADS=$THREADS"
  echo "RUNNER_SHA256=$RUNNER_SHA"; echo "STARTED_UTC=$(date -u +%FT%TZ)"
} > "$JOB/run.state"
: > "$JOB/run.log"
nohup setsid nice -n 10 ionice -c 2 -n 7 bash "$SCRIPT_PATH" --worker "$JOB" > "$JOB/run.log" 2>&1 < /dev/null &
PID=$!
printf '%s\n' "$PID" > "$JOB/run.pid"
printf 'PID=%s\nJOB=%s\nLOG=%s\nSTATE=%s\n' "$PID" "$JOB" "$JOB/run.log" "$JOB/run.state"
echo "Detached CPU-only Qwen3-8B AVX2/VNNI 10x512 campaign launched."
