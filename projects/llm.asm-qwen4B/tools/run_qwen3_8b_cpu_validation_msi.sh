#!/usr/bin/env bash
# Detached CPU-only validation of the Qwen3-8B implementation branch.
# Fetches source and metadata only; never downloads model weight payloads.
set -Eeuo pipefail

readonly BRANCH="research/llm-asm-qwen8b-2026-11-30"
readonly UPSTREAM_COMMIT="48feccbfd57cb669440f31ff64958d95bb8b848e"
readonly UPSTREAM_URL="https://github.com/alesha-pro/llm.asm.git"
readonly TAG="qwen3-8b-cpu-validation-2026-11-30"

ROOT="${LEONES_ROOT:-$HOME/leones-work/LEONES}"
JOB="$HOME/.local/state/$TAG"
LOG="$JOB/run.log"
STATE="$JOB/run.state"
PIDFILE="$JOB/run.pid"
WORKER="$JOB/worker.sh"

for cmd in git tar python3 sha256sum df awk stat nasm gcc ld make setsid nohup nice ionice; do
    command -v "$cmd" >/dev/null 2>&1 || { echo "ERROR: missing command: $cmd" >&2; exit 2; }
done
[[ -d "$ROOT/.git" ]] || { echo "ERROR: LEONES git checkout not found: $ROOT" >&2; exit 2; }
if [[ -e "$JOB" ]]; then
    echo "ERROR: job directory already exists: $JOB"
    echo "Inspect its state/log before removing or choosing a new TAG."
    exit 2
fi

AVAILABLE_DISK="$(df -B1 --output=avail "$HOME" | tail -n 1 | tr -d ' ')"
MEM_AVAILABLE_KB="$(awk '/^MemAvailable:/ {print $2}' /proc/meminfo)"
if [[ -z "$MEM_AVAILABLE_KB" ]] || (( AVAILABLE_DISK < 4 * 1024 * 1024 * 1024 || MEM_AVAILABLE_KB < 2 * 1024 * 1024 )); then
    echo "ERROR: require >=4 GiB free disk and >=2 GiB MemAvailable; disk=$AVAILABLE_DISK mem_kB=${MEM_AVAILABLE_KB:-unknown}"
    exit 2
fi

mkdir -p "$JOB"
cat > "$WORKER" <<'WORKER_EOF'
#!/usr/bin/env bash
set -Eeuo pipefail
ROOT="$1"
JOB="$2"
BRANCH="$3"
UPSTREAM_COMMIT="$4"
UPSTREAM_URL="$5"
LOG="$JOB/run.log"
STATE="$JOB/run.state"
TMP="$(mktemp -d /tmp/qwen3-8b-cpu-validation.XXXXXX)"
SRC="$TMP/LEONES"
UPSTREAM="$TMP/upstream"
BUILD="$TMP/build"
VENV="$HOME/.cache/qwen3-8b-cpu-validation-venv"
PYTHON="$VENV/bin/python"

finish() {
    rc=$?
    trap - EXIT
    if [[ $rc -eq 0 ]]; then
        printf 'STATUS=PASS\nEXIT_CODE=0\n' >> "$STATE"
    else
        printf 'STATUS=FAIL\nEXIT_CODE=%s\n' "$rc" >> "$STATE"
    fi
    rm -rf -- "$TMP"
    exit "$rc"
}
trap finish EXIT

export CUDA_VISIBLE_DEVICES=""
export NVIDIA_VISIBLE_DEVICES="void"
export OPENBLAS_NUM_THREADS=1
export OMP_NUM_THREADS=1
export MKL_NUM_THREADS=1
export PYTHONDONTWRITEBYTECODE=1

echo "===== CPU-ONLY QWEN3-8B VALIDATION ====="
echo "LEONES_ROOT=$ROOT"
echo "BRANCH=$BRANCH"
echo "NO_MODEL_WEIGHT_PAYLOAD_DOWNLOAD=1"
echo "CUDA_VISIBLE_DEVICES=<empty>"

echo
echo "===== FETCH EXACT RESEARCH BRANCH ====="
git -C "$ROOT" fetch --no-tags --depth=1 origin "$BRANCH"
LEONES_REV="$(git -C "$ROOT" rev-parse FETCH_HEAD)"
echo "LEONES_COMMIT=$LEONES_REV"
mkdir -p "$SRC"
git -C "$ROOT" archive "$LEONES_REV" projects/llm.asm-qwen4B | tar -x -C "$SRC"
PROJECT="$SRC/projects/llm.asm-qwen4B"

echo
echo "===== FETCH PINNED UPSTREAM SNAPSHOT ====="
git init -q "$UPSTREAM"
git -C "$UPSTREAM" remote add origin "$UPSTREAM_URL"
git -C "$UPSTREAM" fetch --no-tags --depth=1 origin "$UPSTREAM_COMMIT"
git -C "$UPSTREAM" checkout --detach -q FETCH_HEAD
test "$(git -C "$UPSTREAM" rev-parse HEAD)" = "$UPSTREAM_COMMIT"
echo "UPSTREAM_COMMIT=$UPSTREAM_COMMIT"

echo
echo "===== PREPARE ISOLATED PYTHON ENVIRONMENT ====="
if [[ ! -x "$PYTHON" ]] || ! "$PYTHON" -c 'import numpy' >/dev/null 2>&1; then
    python3 -m venv "$VENV"
    "$PYTHON" -m pip install --disable-pip-version-check numpy
fi
"$PYTHON" -c 'import numpy; print("NumPy", numpy.__version__)'

echo
echo "===== PATCH APPLY CHECK ====="
cp "$PROJECT/tools/asmbin_validate.asm" "$UPSTREAM/shared/asmbin_validate.asm"
git -C "$UPSTREAM" apply --check "$PROJECT/patches/upstream-model-init-guard.patch"
git -C "$UPSTREAM" apply "$PROJECT/patches/upstream-model-init-guard.patch"
git -C "$UPSTREAM" apply --check "$PROJECT/patches/upstream-untied-lm-head-runtime.patch"
git -C "$UPSTREAM" apply "$PROJECT/patches/upstream-untied-lm-head-runtime.patch"
git -C "$UPSTREAM" diff --check
echo "BOTH_UPSTREAM_PATCHES=PASS"

echo
echo "===== METADATA-ONLY QWEN3-8B HTTP RANGE PREFLIGHT ====="
"$PYTHON" "$PROJECT/tools/hf_safetensors_header_preflight.py" \
    --repo-id Qwen/Qwen3-8B \
    --revision e8bbd8252970581ea5b08b6a5b3e668adaf3161a \
    --output-json "$JOB/qwen3-8b-preflight.json"
"$PYTHON" - "$JOB/qwen3-8b-preflight.json" <<'PY'
import json, sys
r = json.load(open(sys.argv[1], encoding="utf-8"))
assert r["status"] == "PASS"
assert r["metadata_only"] is True
assert r["weight_payload_bytes_downloaded"] == 0
assert r["lm_head_present"] is True
assert r["config"]["tie_word_embeddings"] is False
assert r["shard_count"] == 5
print("QWEN3_8B_METADATA_PREFLIGHT=PASS")
print("TENSOR_COUNT={}".format(r["tensor_count"]))
print("TENSOR_PAYLOAD_BYTES={}".format(r["tensor_payload_bytes"]))
print("HEADER_BYTES_DOWNLOADED={}".format(r["header_bytes_downloaded"]))
print("WEIGHT_PAYLOAD_BYTES_DOWNLOADED=0")
PY
sha256sum "$JOB/qwen3-8b-preflight.json" | tee "$JOB/qwen3-8b-preflight.sha256"

echo
echo "===== PYTHON SYNTAX AND PROFILE JSON ====="
"$PYTHON" -m compileall -q "$PROJECT/tools" "$PROJECT/tests"
"$PYTHON" -m json.tool "$PROJECT/profiles/model-profile.schema.json" >/dev/null
"$PYTHON" -m json.tool "$PROJECT/profiles/qwen3-profiles.json" >/dev/null
bash -n "$PROJECT/tools/run_qwen3_8b_cpu_validation_msi.sh"

echo
echo "===== BUILD NATIVE VALIDATOR CLI ====="
mkdir -p "$BUILD"
nasm -f elf64 -I "$UPSTREAM/shared/" \
    "$PROJECT/tools/asmbin_validate.asm" -o "$BUILD/asmbin_validate.o"
gcc -std=c11 -O2 -Wall -Wextra -Werror -no-pie \
    "$PROJECT/tools/asmbin_validate_cli.c" "$BUILD/asmbin_validate.o" \
    -Wl,-z,noexecstack -o "$BUILD/asmbin_validate_cli"

echo
echo "===== NATIVE VALIDATOR HARNESS ====="
nasm -f elf64 -DASMBIN_TESTING -I "$UPSTREAM/shared/" \
    "$PROJECT/tools/asmbin_validate.asm" -o "$BUILD/asmbin_validate_test.o"
nasm -f elf64 -I "$UPSTREAM/shared/" \
    "$PROJECT/tests/test_asmbin_validate.asm" -o "$BUILD/test_asmbin_validate.o"
ld -static -o "$BUILD/test_asmbin_validate" \
    "$BUILD/test_asmbin_validate.o" "$BUILD/asmbin_validate_test.o"
"$BUILD/test_asmbin_validate"

echo
echo "===== COMPLETE PYTHON TEST SUITE WITH NATIVE VALIDATOR ====="
(
    cd "$SRC"
    ASMBIN_NATIVE_VALIDATOR="$BUILD/asmbin_validate_cli" \
    LLM_ASM_UPSTREAM_DIR="$UPSTREAM" \
    LLM_ASM_RUN_NUMPY_TESTS=1 \
    "$PYTHON" -m unittest discover \
        -s projects/llm.asm-qwen4B/tests -p 'test_*.py' -v
)

echo
echo "===== UPSTREAM CPU LINUX AND BARE-METAL BUILDS ====="
make -C "$UPSTREAM" inference FAST_Q8=1
make -C "$UPSTREAM" clean
make -C "$UPSTREAM" inference FAST_Q8=0
make -C "$UPSTREAM" clean
make -C "$UPSTREAM" os FAST_Q8=1
make -C "$UPSTREAM" clean
make -C "$UPSTREAM" os FAST_Q8=0

echo
echo "===== VALIDATION SUMMARY ====="
printf 'LEONES_COMMIT=%s\n' "$LEONES_REV" | tee "$JOB/summary.txt"
printf 'UPSTREAM_COMMIT=%s\n' "$UPSTREAM_COMMIT" | tee -a "$JOB/summary.txt"
printf 'METADATA_ONLY_PREFLIGHT=PASS\n' | tee -a "$JOB/summary.txt"
printf 'WEIGHT_PAYLOAD_BYTES_DOWNLOADED=0\n' | tee -a "$JOB/summary.txt"
printf 'PYTHON_TESTS=PASS\nNATIVE_VALIDATOR=PASS\nPATCHED_BUILDS=PASS\n' | tee -a "$JOB/summary.txt"
sha256sum "$JOB/summary.txt" | tee "$JOB/summary.sha256"
WORKER_EOF
chmod 700 "$WORKER"
: > "$LOG"
printf 'STATUS=RUNNING\nBRANCH=%s\n' "$BRANCH" > "$STATE"

nohup setsid nice -n 10 ionice -c 2 -n 7 bash "$WORKER" \
    "$ROOT" "$JOB" "$BRANCH" "$UPSTREAM_COMMIT" "$UPSTREAM_URL" \
    > "$LOG" 2>&1 < /dev/null &
PID=$!
printf '%s\n' "$PID" > "$PIDFILE"
printf 'PID=%s\nLOG=%s\nSTATE=%s\n' "$PID" "$LOG" "$STATE"
echo "Detached CPU-only validation launched. No model weight payloads are downloaded."
