#!/usr/bin/env bash
# Qwen3-4B AVX2 vs AVX-VNNI: 10 paired rounds x 512 tokens, CPU-only.
# Prepared in LEONES; execution is intentionally manual and MSI-only.
set -Eeuo pipefail
umask 077

AB="$HOME/qwen3-4b-vnni-ab-20261129"
MODEL="$HOME/models/qwen3-4b-q8_0.asmbin"
JOB="$HOME/.local/state/qwen3-4b-vnni-ab-10x512-r2"

AVX2="$AB/avx2/build/asm-llm"
VNNI="$AB/vnni/build/asm-llm"

HASH_MODEL="8d93d50192f834d592b3ac97ad333472d054b38aee9d609356eb57dd050bf7bc"
HASH_AVX2="c344d83f526849f4fee5cc399449ce381c554f2e707d2bd1780d6bfc4bff8398"
HASH_VNNI="bc271f3a79331009242c7e68b84a0b75b8182a3378da9f82cd5fc14f419f3ab1"

MIN_MEM_KB=5767168 # 5.5 GiB: conservative guard after the previous paging-heavy warmup.
MIN_DISK_KB=2097152 # 2 GiB free.
PROMPT1="¿Cómo optimizarías la ejecución de un LLM de 4.000 millones de parámetros utilizando exclusivamente CPU? Analiza cuantización, SIMD, AVX2/AVX-VNNI, paralelización, jerarquía de caché, ancho de banda de memoria, KV-cache y optimizaciones del runtime. Distingue las mejoras de prefill de las de generación y propón una configuración práctica para un Intel Core i7-12650H con 16 GB de RAM."
PROMPT2="A partir de tu análisis, diseña un plan de optimización experimental para Qwen3-4B ejecutándose exclusivamente en CPU. Prioriza las mejoras medibles, establece un orden de pruebas y define qué métricas debemos registrar para demostrar que cada optimización funciona. No presupongas que disponemos de GPU."

now() { date -u +%FT%TZ; }

echo "===== PREFLIGHT ====="
[[ -x "$AVX2" ]] || { echo "ERROR=AVX2_BINARY_MISSING"; exit 1; }
[[ -x "$VNNI" ]] || { echo "ERROR=VNNI_BINARY_MISSING"; exit 1; }
[[ -f "$MODEL" ]] || { echo "ERROR=MODEL_MISSING"; exit 1; }

A="$(sha256sum "$AVX2" | awk '{print $1}')"
V="$(sha256sum "$VNNI" | awk '{print $1}')"
M="$(sha256sum "$MODEL" | awk '{print $1}')"
[[ "$A" == "$HASH_AVX2" ]] || { echo "ERROR=AVX2_HASH_MISMATCH"; exit 1; }
[[ "$V" == "$HASH_VNNI" ]] || { echo "ERROR=VNNI_HASH_MISMATCH"; exit 1; }
[[ "$M" == "$HASH_MODEL" ]] || { echo "ERROR=MODEL_HASH_MISMATCH"; exit 1; }

MEM="$(awk '/MemAvailable:/ {print $2}' /proc/meminfo)"
DISK="$(df -Pk "$HOME" | awk 'NR==2 {print $4}')"
[[ "$MEM" -ge "$MIN_MEM_KB" ]] || { echo "ERROR=RAM_AVAILABLE_LT_5_5_GIB"; echo "MEM_AVAILABLE_KB=$MEM"; exit 1; }
[[ "$DISK" -ge "$MIN_DISK_KB" ]] || { echo "ERROR=DISK_AVAILABLE_LT_2_GIB"; echo "DISK_AVAILABLE_KB=$DISK"; exit 1; }

if [[ -e "$JOB" ]]; then
    echo "ERROR: campaign directory already exists; refusing to overwrite: $JOB"
    exit 2
fi
mkdir -m 700 -p "$JOB"
LOG="$JOB/campaign.log"
STATE="$JOB/campaign.state"
CSV="$JOB/results.tsv"
INPUT="$JOB/chat.input"
exec > >(tee -a "$LOG") 2>&1

fail() {
    {
        echo "STATUS=FAIL"
        echo "FAILURE=$*"
        echo "FAIL_UTC=$(now)"
    } >> "$STATE"
    echo "ERROR=$*"
    exit 1
}

{
    echo "START_UTC=$(now)"
    echo "STATUS=RUNNING"
    echo "MODEL=Qwen3-4B-Q8_0"
    echo "PAIRS=10"
    echo "TOKENS_PER_TURN=512"
    echo "TURNS=2"
    echo "CONTEXT=2048"
    echo "THREADS=4"
    echo "AFFINITY=4-7"
    echo "MIN_MEM_KB=$MIN_MEM_KB"
} > "$STATE"

printf '%s\n%s\n/quit\n' "$PROMPT1" "$PROMPT2" > "$INPUT"
chmod 600 "$INPUT"
INPUT_HASH="$(sha256sum "$INPUT" | awk '{print $1}')"

echo "AVX2_HASH=$A"
echo "VNNI_HASH=$V"
echo "MODEL_HASH=$M"
echo "INPUT_HASH=$INPUT_HASH"
echo "MEM_AVAILABLE_KB=$MEM"
echo "DISK_AVAILABLE_KB=$DISK"
echo "PREFLIGHT=PASS"

printf 'round\tvariant\tprompt1\tprompt2\tgen1\tgen2\telapsed_s\trss_kb\tmajor_faults\tminor_faults\tswapin_pages\tswapout_pages\texit\tprefill1_ms\tprefill1_tps\tprefill2_ms\tprefill2_tps\tdecode1_ms\tdecode1_tps\tdecode2_ms\tdecode2_tps\n' > "$CSV"

vmstat_swap() {
    awk '$1=="pswpin" {i=$2} $1=="pswpout" {o=$2} END {print i+0, o+0}' /proc/vmstat
}

run_one() {
    local round="$1" variant="$2" measured="$3"
    local bin="$AB/$variant/build/asm-llm"
    local dir="$JOB/$round-$variant"
    local rc=0 rss elapsed major minor si0 so0 si1 so1 swapin swapout
    local mem_now
    local -a p g pref dec

    mem_now="$(awk '/MemAvailable:/ {print $2}' /proc/meminfo)"
    [[ "$mem_now" -ge "$MIN_MEM_KB" ]] || fail "${round}_${variant}_RAM_AVAILABLE_LT_5_5_GIB"
    echo "RUN_MEM_AVAILABLE_KB=$mem_now"
    mkdir -m 700 "$dir"
    echo "===== RUN $round $variant $(now) ====="

    read -r si0 so0 < <(vmstat_swap)
    set +e
    /usr/bin/time -o "$dir/time.txt" \
      -f 'RSS=%M ELAPSED=%e MAJOR=%F MINOR=%R EXIT=%x' \
      timeout 1200 taskset -c 4-7 "$bin" \
      -m "$MODEL" -n 512 -c 2048 -t 4 --chat --print-tokens \
      < "$INPUT" > "$dir/stdout" 2> "$dir/stderr"
    rc=$?
    set -e
    read -r si1 so1 < <(vmstat_swap)
    swapin=$((si1-si0))
    swapout=$((so1-so0))

    cat "$dir/time.txt"
    [[ "$rc" -eq 0 ]] || fail "${round}_${variant}_EXIT_$rc"

    # Runtime markers are comma-separated token-ID lists, not scalar counts.
    mapfile -t p < <(sed -n 's/^.*PROMPT_TOKENS:[[:space:]]*//p' "$dir/stderr" | awk -F, '{print NF}')
    mapfile -t g < <(sed -n 's/^.*GEN_TOKENS:[[:space:]]*//p' "$dir/stderr" | awk -F, '{print NF}')
    [[ "${#p[@]}" -eq 2 && "${#g[@]}" -eq 2 ]] || fail "${round}_${variant}_TOKEN_MARKERS"

    for i in 0 1; do
        [[ "${p[$i]}" =~ ^[0-9]+$ ]] || fail "${round}_${variant}_PROMPT_MARKER"
        [[ "${g[$i]}" == "512" ]] || fail "${round}_${variant}_GENERATION_NOT_512"
    done

    mapfile -t pref < <(sed -nE 's/.*prefill: [0-9]+ tok in ([0-9.]+) ms \(([0-9.]+) tok\/s\).*/\1 \2/p' "$dir/stderr")
    mapfile -t dec < <(sed -nE 's/.*decode *: [0-9]+ tok in ([0-9.]+) ms \(([0-9.]+) tok\/s.*/\1 \2/p' "$dir/stderr")
    [[ "${#pref[@]}" -eq 2 ]] || fail "${round}_${variant}_PREFILL_METRICS"
    [[ "${#dec[@]}" -eq 2 ]] || fail "${round}_${variant}_DECODE_METRICS"

    read -r pf1m pf1t <<< "${pref[0]}"
    read -r pf2m pf2t <<< "${pref[1]}"
    read -r dc1m dc1t <<< "${dec[0]}"
    read -r dc2m dc2t <<< "${dec[1]}"
    for value in "$pf1m" "$pf1t" "$pf2m" "$pf2t" "$dc1m" "$dc1t" "$dc2m" "$dc2t"; do
        [[ "$value" =~ ^[0-9]+([.][0-9]+)?$ ]] || fail "${round}_${variant}_INVALID_METRIC"
    done

    rss="$(sed -n 's/.*RSS=\([0-9]*\).*/\1/p' "$dir/time.txt")"
    elapsed="$(sed -n 's/.*ELAPSED=\([0-9.]*\).*/\1/p' "$dir/time.txt")"
    major="$(sed -n 's/.*MAJOR=\([0-9]*\).*/\1/p' "$dir/time.txt")"
    minor="$(sed -n 's/.*MINOR=\([0-9]*\).*/\1/p' "$dir/time.txt")"
    [[ -n "$rss" && -n "$elapsed" && -n "$major" && -n "$minor" ]] || fail "${round}_${variant}_TIME_PARSE"

    [[ "$(sha256sum "$MODEL" | awk '{print $1}')" == "$HASH_MODEL" ]] || fail "MODEL_CHANGED"

    if [[ "$measured" == "YES" ]]; then
        printf '%s\t%s\t%s\t%s\t%s\t%s\t%s\t%s\t%s\t%s\t%s\t%s\t%s\t%s\t%s\t%s\t%s\t%s\t%s\t%s\t%s\n' \
          "$round" "$variant" "${p[0]}" "${p[1]}" "${g[0]}" "${g[1]}" \
          "$elapsed" "$rss" "$major" "$minor" "$swapin" "$swapout" "$rc" \
          "$pf1m" "$pf1t" "$pf2m" "$pf2t" "$dc1m" "$dc1t" "$dc2m" "$dc2t" >> "$CSV"
    fi

    echo "PREFILL_1=$pf1m ms ($pf1t tok/s)"
    echo "PREFILL_2=$pf2m ms ($pf2t tok/s)"
    echo "DECODE_1=$dc1m ms ($dc1t tok/s)"
    echo "DECODE_2=$dc2m ms ($dc2t tok/s)"
    echo "SWAPIN_PAGES_DELTA=$swapin"
    echo "SWAPOUT_PAGES_DELTA=$swapout"
    echo "RUN_PASS=$round-$variant"
}

echo "===== WARMUPS (EXCLUDED) ====="
run_one warmup avx2 NO
run_one warmup vnni NO

for r in $(seq 1 10); do
    echo "===== PAIR $r / 10 ====="
    if (( r % 2 == 1 )); then
        run_one "$r" avx2 YES
        run_one "$r" vnni YES
    else
        run_one "$r" vnni YES
        run_one "$r" avx2 YES
    fi
    echo "PAIR_PASS=$r"
done

ROWS="$(awk 'END {print NR-1}' "$CSV")"
[[ "$ROWS" -eq 20 ]] || fail "MEASURED_RUN_COUNT_$ROWS"

for r in $(seq 1 10); do
    a="$(awk -F '\t' -v r="$r" '$1==r && $2=="avx2" {print $3 "," $4}' "$CSV")"
    v="$(awk -F '\t' -v r="$r" '$1==r && $2=="vnni" {print $3 "," $4}' "$CSV")"
    [[ -n "$a" && "$a" == "$v" ]] || fail "PROMPT_PARITY_PAIR_$r"
done

python3 - "$CSV" "$JOB/summary.txt" "$JOB/paired.tsv" <<'PY'
import csv, sys, statistics, math

with open(sys.argv[1], newline="") as src:
    rows = list(csv.DictReader(src, delimiter="\t"))
d = {}
for row in rows:
    d.setdefault(int(row["round"]), {})[row["variant"]] = row

def total(row, keys):
    return sum(float(row[k]) for k in keys)

def stats(values):
    mean = statistics.mean(values)
    sd = statistics.stdev(values)
    return mean, statistics.median(values), sd, (sd / mean * 100 if mean else 0)

def ci(values):
    mean = statistics.mean(values)
    se = statistics.stdev(values) / math.sqrt(len(values))
    t = 2.262157  # two-sided 95% Student-t critical value, df=9
    return mean, mean - t * se, mean + t * se

ad = [total(d[i]["avx2"], ("decode1_ms", "decode2_ms")) for i in range(1, 11)]
vd = [total(d[i]["vnni"], ("decode1_ms", "decode2_ms")) for i in range(1, 11)]
ap = [total(d[i]["avx2"], ("prefill1_ms", "prefill2_ms")) for i in range(1, 11)]
vp = [total(d[i]["vnni"], ("prefill1_ms", "prefill2_ms")) for i in range(1, 11)]
ae = [float(d[i]["avx2"]["elapsed_s"]) for i in range(1, 11)]
ve = [float(d[i]["vnni"]["elapsed_s"]) for i in range(1, 11)]

dd = [vd[i] - ad[i] for i in range(10)]
pd = [vp[i] - ap[i] for i in range(10)]
ed = [ve[i] - ae[i] for i in range(10)]

with open(sys.argv[3], "w") as out:
    out.write("round\tdecode_vnni_minus_avx2_ms\tprefill_vnni_minus_avx2_ms\telapsed_vnni_minus_avx2_s\n")
    for i in range(10):
        out.write(f"{i+1}\t{dd[i]:.3f}\t{pd[i]:.3f}\t{ed[i]:.4f}\n")

with open(sys.argv[2], "w") as out:
    out.write("PAIRS=10\nMEASURED_RUNS=20\n")
    for name, values in (("AVX2_DECODE", ad), ("VNNI_DECODE", vd),
                         ("AVX2_PREFILL", ap), ("VNNI_PREFILL", vp),
                         ("AVX2_ELAPSED", ae), ("VNNI_ELAPSED", ve)):
        mean, median, sd, cv = stats(values)
        out.write(f"{name}_MEAN={mean:.4f}\n{name}_MEDIAN={median:.4f}\n{name}_SD={sd:.4f}\n{name}_CV_PERCENT={cv:.3f}\n")
    for name, values, unit in (("DECODE", dd, "ms"), ("PREFILL", pd, "ms"), ("ELAPSED", ed, "s")):
        mean, lo, hi = ci(values)
        out.write(f"VNNI_MINUS_AVX2_{name}_MEAN={mean:.4f}_{unit}\n")
        out.write(f"VNNI_MINUS_AVX2_{name}_PAIRED_95CI={lo:.4f},{hi:.4f}_{unit}\n")
        out.write(f"PAIRS_FAVORING_VNNI_{name}={sum(x < 0 for x in values)}\n")
        out.write(f"PAIRS_FAVORING_AVX2_{name}={sum(x > 0 for x in values)}\n")
    out.write(f"AVX2_DECODE_AGG_TOKENS_PER_SECOND={1024000/statistics.mean(ad):.4f}\n")
    out.write(f"VNNI_DECODE_AGG_TOKENS_PER_SECOND={1024000/statistics.mean(vd):.4f}\n")
    at = sum(int(d[i]["avx2"]["prompt1"]) + int(d[i]["avx2"]["prompt2"]) for i in range(1, 11))
    vt = sum(int(d[i]["vnni"]["prompt1"]) + int(d[i]["vnni"]["prompt2"]) for i in range(1, 11))
    out.write(f"AVX2_PREFILL_AGG_TOKENS_PER_SECOND={at*1000/sum(ap):.4f}\n")
    out.write(f"VNNI_PREFILL_AGG_TOKENS_PER_SECOND={vt*1000/sum(vp):.4f}\n")
    out.write("P_VALUE=NOT_COMPUTED\n")
    out.write("INTERPRETATION=DO_NOT_CLAIM_A_WIN_IF_PAIRED_CI_INCLUDES_ZERO\n")
PY

{
    echo "STATUS=PASS"
    echo "END_UTC=$(now)"
    echo "RUNS=$ROWS"
    echo "CSV=$CSV"
    echo "SUMMARY=$JOB/summary.txt"
    echo "PAIRED=$JOB/paired.tsv"
} >> "$STATE"

echo "===== COMPLETE ====="
cat "$JOB/summary.txt"
echo "CAMPAIGN_PASS"
