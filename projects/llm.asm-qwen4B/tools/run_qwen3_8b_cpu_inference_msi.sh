#!/usr/bin/env bash
# Bounded functional Qwen3-8B Linux CPU-only inference (64 generated tokens).
# The byte-112 untied-LM-head contract remains provisional and requires opt-in.
set -Eeuo pipefail
BRANCH="research/llm-asm-qwen8b-2026-11-30"
UPSTREAM_COMMIT="48feccbfd57cb669440f31ff64958d95bb8b848e"
UPSTREAM_URL="https://github.com/alesha-pro/llm.asm.git"
REPO_URL="https://github.com/robertosantosx2/LEONES.git"
MODEL="${QWEN3_8B_ASMBIN:-$HOME/models/qwen3-8b-q8_0.asmbin}"
MANIFEST="$MODEL.manifest.json"
TAG="${QWEN3_8B_INFERENCE_TAG:-qwen3-8b-cpu-inference-2026-11-30-$(date +%H%M%S)}"
JOB="$HOME/.local/state/$TAG"
CONTEXT=512
MAX_TOKENS=64
THREADS=4
PROMPT='Explica en español, de forma clara y precisa, qué funciones principales realiza el kernel de un sistema operativo. Organiza la respuesta en puntos breves y evita inventar detalles.'
if [[ "${ALLOW_PROVISIONAL_LM_HEAD_CONTRACT:-0}" != "1" ]]; then
  echo "BLOCKED: set ALLOW_PROVISIONAL_LM_HEAD_CONTRACT=1 only if you accept the provisional format contract." >&2
  exit 3
fi
for cmd in git tar python3 sha256sum stat awk nasm gcc make timeout sed setsid nohup nice ionice; do
  command -v "$cmd" >/dev/null 2>&1 || { echo "ERROR: missing $cmd" >&2; exit 2; }
done
[[ -s "$MODEL" && -s "$MANIFEST" ]] || { echo "ERROR: ASMBIN or manifest missing" >&2; exit 2; }
[[ -x /usr/bin/time ]] || { echo "ERROR: /usr/bin/time missing" >&2; exit 2; }
MEM_KB="$(awk '/^MemAvailable:/ {print $2}' /proc/meminfo)"
SWAP_KB="$(awk '/^SwapFree:/ {print $2}' /proc/meminfo)"
(( MEM_KB >= 5*1024*1024 && SWAP_KB >= 8*1024*1024 )) || {
  echo "ERROR: require >=5 GiB MemAvailable and >=8 GiB free swap; mem=$MEM_KB swap=$SWAP_KB" >&2; exit 2;
}
[[ ! -e "$JOB" ]] || { echo "ERROR: job exists: $JOB" >&2; exit 2; }
MODEL_SHA="$(python3 - "$MODEL" "$MANIFEST" <<'PY'
import hashlib,json,pathlib,sys
p=pathlib.Path(sys.argv[1]); m=json.loads(pathlib.Path(sys.argv[2]).read_text())
h=hashlib.sha256()
with p.open("rb") as f:
 for b in iter(lambda:f.read(4*1024*1024),b""): h.update(b)
digest=h.hexdigest()
assert m["format"]=="ASMBIN v2" and m["dimensions"]["off_lm_head"]>0
assert m["dimensions"]["lm_head_bytes"]>0 and m["output"]["bytes"]==p.stat().st_size
assert m["output"]["sha256"]==digest and m["tokenizer_check"]["valid"]
print(digest)
PY
)"
mkdir -p "$JOB"
cat > "$JOB/worker.sh" <<'WORKER'
#!/usr/bin/env bash
set -Eeuo pipefail
JOB="$1"; MODEL="$2"; MODEL_SHA="$3"; BRANCH="$4"; UPSTREAM_COMMIT="$5"; UPSTREAM_URL="$6"; REPO_URL="$7"; CONTEXT="$8"; MAX_TOKENS="$9"; THREADS="${10}"; PROMPT="${11}"
SRC="$JOB/source"; UPSTREAM="$JOB/upstream"; PROJECT="$SRC/projects/llm.asm-qwen4B"
finish(){ rc=$?; trap - EXIT; if ((rc==0)); then printf 'STATUS=PASS\nEXIT_CODE=0\n' >> "$JOB/run.state"; else printf 'STATUS=FAIL\nEXIT_CODE=%s\n' "$rc" >> "$JOB/run.state"; fi; exit "$rc"; }
trap finish EXIT
export CUDA_VISIBLE_DEVICES="" NVIDIA_VISIBLE_DEVICES=void OPENBLAS_NUM_THREADS=1 OMP_NUM_THREADS=1 MKL_NUM_THREADS=1
git init -q "$SRC"; git -C "$SRC" remote add origin "$REPO_URL"; git -C "$SRC" fetch --no-tags --depth=1 origin "$BRANCH"
LEONES_COMMIT="$(git -C "$SRC" rev-parse FETCH_HEAD)"; git -C "$SRC" checkout --detach -q FETCH_HEAD
git -C "$SRC" archive "$LEONES_COMMIT" projects/llm.asm-qwen4B | tar -x -C "$SRC"
git init -q "$UPSTREAM"; git -C "$UPSTREAM" remote add origin "$UPSTREAM_URL"
git -C "$UPSTREAM" fetch --no-tags --depth=1 origin "$UPSTREAM_COMMIT"; git -C "$UPSTREAM" checkout --detach -q FETCH_HEAD
test "$(git -C "$UPSTREAM" rev-parse HEAD)" = "$UPSTREAM_COMMIT"
cp "$PROJECT/tools/asmbin_validate.asm" "$UPSTREAM/shared/asmbin_validate.asm"
git -C "$UPSTREAM" apply --check "$PROJECT/patches/upstream-model-init-guard.patch"
git -C "$UPSTREAM" apply "$PROJECT/patches/upstream-model-init-guard.patch"
git -C "$UPSTREAM" apply --check "$PROJECT/patches/upstream-untied-lm-head-runtime.patch"
git -C "$UPSTREAM" apply "$PROJECT/patches/upstream-untied-lm-head-runtime.patch"
git -C "$UPSTREAM" diff --check
make -C "$UPSTREAM" inference FAST_Q8=0
set +e
/usr/bin/time -f 'MAX_RSS_KB=%M MAJOR_FAULTS=%F ELAPSED_SECONDS=%e EXIT=%x' timeout 1800 \
 "$UPSTREAM/build/asm-llm" -m "$MODEL" -p "$PROMPT" \
 -n "$MAX_TOKENS" -c "$CONTEXT" -t "$THREADS" --print-tokens > "$JOB/stdout.log" 2> "$JOB/stderr.log"
RC=$?
set -e
cat "$JOB/stdout.log"; cat "$JOB/stderr.log"
[[ "$RC" -eq 0 ]] || { echo "Qwen3-8B functional inference failed: $RC" >&2; exit 20; }
TOKENS="$(sed -n 's/^GEN_TOKENS://p' "$JOB/stderr.log" | tail -n 1)"
[[ "$TOKENS" =~ ^[0-9]+(,[0-9]+)*$ ]] || { echo "No non-empty GEN_TOKENS" >&2; exit 21; }
TOKEN_COUNT="$(awk -F, '{print NF}' <<< "$TOKENS")"
(( TOKEN_COUNT >= 8 )) || { echo "Too few generated token IDs: $TOKEN_COUNT" >&2; exit 22; }
[[ -s "$JOB/stdout.log" ]] || { echo "Empty model response" >&2; exit 23; }
AFTER="$(sha256sum "$MODEL" | awk '{print $1}')"
[[ "$AFTER" == "$MODEL_SHA" ]] || { echo "Model changed during inference" >&2; exit 24; }
{
 echo "STATUS=PASS"; echo "LEONES_COMMIT=$LEONES_COMMIT"; echo "UPSTREAM_COMMIT=$UPSTREAM_COMMIT"
 echo "MODEL_SHA256=$AFTER"; echo "CONTEXT=$CONTEXT"; echo "MAX_TOKENS=$MAX_TOKENS"
 echo "THREADS=$THREADS"; echo "GENERATED_TOKEN_IDS=$TOKEN_COUNT"; echo "GEN_TOKENS=$TOKENS"
 echo "PROMPT=$PROMPT"
} | tee "$JOB/summary.txt"
sha256sum "$JOB/summary.txt" | tee "$JOB/summary.sha256"
WORKER
chmod 700 "$JOB/worker.sh"
printf 'STATUS=RUNNING\nMODEL_SHA256=%s\nMEM_AVAILABLE_KB=%s\nSWAP_FREE_KB=%s\nCONTEXT=%s\nMAX_TOKENS=%s\nTHREADS=%s\n' "$MODEL_SHA" "$MEM_KB" "$SWAP_KB" "$CONTEXT" "$MAX_TOKENS" "$THREADS" > "$JOB/run.state"
: > "$JOB/run.log"
nohup setsid nice -n 10 ionice -c 2 -n 7 bash "$JOB/worker.sh" "$JOB" "$MODEL" "$MODEL_SHA" "$BRANCH" "$UPSTREAM_COMMIT" "$UPSTREAM_URL" "$REPO_URL" "$CONTEXT" "$MAX_TOKENS" "$THREADS" "$PROMPT" > "$JOB/run.log" 2>&1 < /dev/null &
PID=$!
printf '%s\n' "$PID" > "$JOB/run.pid"
printf 'PID=%s\nLOG=%s\nSTATE=%s\n' "$PID" "$JOB/run.log" "$JOB/run.state"
echo "Detached CPU-only Qwen3-8B functional inference launched."
