#!/usr/bin/env bash
set -Eeuo pipefail

# Foreground pinned HF download, then detached low-priority streaming export.
# No files are deleted. Existing output requires ALLOW_OVERWRITE=1.

readonly EXPECTED_BRANCH="research/llm-asm-qwen4b-2026-11-26"
readonly MIN_LEONES_COMMIT="e53ecf700b916706f7cb5453990a07fab0bc5ffd"
readonly UPSTREAM_COMMIT="48feccbfd57cb669440f31ff64958d95bb8b848e"
readonly HF_REPO="Qwen/Qwen3-4B"
readonly HF_REVISION="1cfa9a7208912126459214e8b04321603b3df60c"
readonly EXPECTED_CONFIG_SHA="8ba006f74fecfaaeb392872a60f4a480e7ec9860153d2e1b769ec81f9a147f8a"
readonly EXPECTED_INDEX_SHA="6dc0981b8829fead746441f68f38f24c5ca4a3a66351f652c26c6df0efc43ab2"
readonly EXPECTED_TOKENIZER_SHA="aeb13307a71acd8fe81861d94ad54ab689df773318809eed3cbe794b4492dae4"

ROOT="$(git rev-parse --show-toplevel)"
BRANCH="$(git -C "$ROOT" branch --show-current)"
if [[ "$BRANCH" != "$EXPECTED_BRANCH" ]]; then
  echo "ERROR: expected branch $EXPECTED_BRANCH, got $BRANCH" >&2
  exit 2
fi
if ! git -C "$ROOT" merge-base --is-ancestor "$MIN_LEONES_COMMIT" HEAD; then
  echo "ERROR: worktree is older than guarded MSI runner commit $MIN_LEONES_COMMIT" >&2
  exit 2
fi
if [[ -n "$(git -C "$ROOT" status --porcelain)" ]]; then
  echo "ERROR: LEONES worktree is not clean; commit/stash changes first" >&2
  exit 2
fi

UPSTREAM_DIR="${LLM_ASM_UPSTREAM_DIR:-$HOME/leones-work/llm.asm-qwen4B-reference}"
MODEL_DIR="${QWEN3_4B_MODEL_DIR:-$HOME/models/qwen3-4b-bf16}"
OUTPUT="${QWEN3_4B_OUTPUT:-$HOME/models/qwen3-4b-q8_0.asmbin}"
BUILD_DIR="$HOME/.cache/llm-asm-qwen3-4b-native"
PYTHON_ENV="$HOME/.cache/llm-asm-qwen3-4b-venv"
PYTHON="$PYTHON_ENV/bin/python"
REQUIREMENTS="$ROOT/projects/llm.asm-qwen4B/tools/requirements-export.txt"
NATIVE_CLI="$BUILD_DIR/asmbin_validate_cli"
RUNNER="$HOME/run-qwen3-4b-export-msi.sh"
STATE="$HOME/qwen3-4b-msi-export.state"
DOWNLOAD_LOG="$HOME/qwen3-4b-msi-download.log"
EXPORT_LOG="$HOME/qwen3-4b-msi-export.log"
PIDFILE="$HOME/qwen3-4b-msi-export.pid"
REPORT="$HOME/qwen3-4b-msi-export.json"
AUDIT="$HOME/qwen3-4b-msi-metadata.json"

mkdir -p "$HOME/models" "$MODEL_DIR" "$(dirname "$OUTPUT")" "$BUILD_DIR"
# Start a fresh state record before any preflight can fail; never leave stale
# EXPORT_RUNNING/PASS/FAIL lines from an earlier attempt in place.
: > "$STATE"
exec > >(tee -a "$DOWNLOAD_LOG") 2>&1

finish_download() {
  local rc=$?
  if [[ "$rc" -eq 0 ]]; then
    printf 'DOWNLOAD_SCRIPT_EXIT_CODE=0\n' >> "$STATE"
  else
    printf 'STATUS=PREP_FAILED\nDOWNLOAD_SCRIPT_EXIT_CODE=%s\n' "$rc" >> "$STATE"
  fi
}
trap finish_download EXIT

require_command() {
  command -v "$1" >/dev/null 2>&1 || {
    echo "ERROR: required command not found: $1" >&2
    exit 2
  }
}
for cmd in git hf nasm gcc python3 sha256sum df awk stat setsid nohup nice ionice truncate; do
  require_command "$cmd"
done

# Prepare an isolated Python environment before downloading multi-GB weights.
# Never install exporter dependencies into the system Python.
require_command python3
if [[ ! -x "$PYTHON" ]] || ! "$PYTHON" -c 'import numpy' >/dev/null 2>&1; then
  python3 -m venv "$PYTHON_ENV"
  "$PYTHON" -m pip install --disable-pip-version-check --requirement "$REQUIREMENTS"
fi
"$PYTHON" -c 'import numpy; print(f"Exporter environment: NumPy {numpy.__version__}")'

UPSTREAM_HEAD="$(git -C "$UPSTREAM_DIR" rev-parse HEAD 2>/dev/null || true)"
if [[ "$UPSTREAM_HEAD" != "$UPSTREAM_COMMIT" ]]; then
  echo "ERROR: upstream reference must be $UPSTREAM_COMMIT; got ${UPSTREAM_HEAD:-missing}" >&2
  echo "Set LLM_ASM_UPSTREAM_DIR if your pinned reference clone is elsewhere." >&2
  exit 2
fi

if [[ -e "$OUTPUT" && "${ALLOW_OVERWRITE:-0}" != "1" ]]; then
  echo "ERROR: output already exists: $OUTPUT" >&2
  echo "Set ALLOW_OVERWRITE=1 only if replacement is intentional." >&2
  exit 2
fi

AVAILABLE_MODEL_DISK="$(df -B1 --output=avail "$MODEL_DIR" | tail -n 1 | tr -d ' ')"
AVAILABLE_OUTPUT_DISK="$(df -B1 --output=avail "$(dirname "$OUTPUT")" | tail -n 1 | tr -d ' ')"
MIN_DISK=$((16 * 1024 * 1024 * 1024))
if (( AVAILABLE_MODEL_DISK < MIN_DISK || AVAILABLE_OUTPUT_DISK < MIN_DISK )); then
  echo "ERROR: need at least 16 GiB free on model and output filesystems; model=$AVAILABLE_MODEL_DISK output=$AVAILABLE_OUTPUT_DISK" >&2
  exit 2
fi

MEM_AVAILABLE_KB="$(awk '/^MemAvailable:/ {print $2}' /proc/meminfo)"
MIN_MEM_KB=$((6 * 1024 * 1024))
if [[ -z "$MEM_AVAILABLE_KB" ]] || (( MEM_AVAILABLE_KB < MIN_MEM_KB )); then
  echo "ERROR: need at least 6 GiB MemAvailable; available_kB=${MEM_AVAILABLE_KB:-unknown}" >&2
  exit 2
fi

cat > "$STATE" <<STATE_EOF
STATUS=DOWNLOADING
BRANCH=$BRANCH
LEONES_HEAD=$(git -C "$ROOT" rev-parse HEAD)
UPSTREAM_COMMIT=$UPSTREAM_HEAD
HF_REPO=$HF_REPO
HF_REVISION=$HF_REVISION
MODEL_DIR=$MODEL_DIR
OUTPUT=$OUTPUT
AVAILABLE_MODEL_DISK_BYTES=$AVAILABLE_MODEL_DISK
AVAILABLE_OUTPUT_DISK_BYTES=$AVAILABLE_OUTPUT_DISK
MEM_AVAILABLE_KB=$MEM_AVAILABLE_KB
STATE_EOF

echo "===== QWEN3-4B PINNED DOWNLOAD ====="
echo "Repository: $HF_REPO"
echo "Revision:   $HF_REVISION"
echo "Model dir:  $MODEL_DIR"
echo "Free disk:  model=$AVAILABLE_MODEL_DISK output=$AVAILABLE_OUTPUT_DISK bytes"
echo "MemAvail:   $MEM_AVAILABLE_KB kB"
echo "Three BF16 shards total 8,044,982,000 file bytes."
echo "Download is foreground with hf progress; metadata preflight fetched zero weight payload bytes."

case "$OUTPUT" in "$MODEL_DIR"/*) echo "ERROR: output must be outside model directory" >&2; exit 2 ;; esac
hf download "$HF_REPO" \
  --revision "$HF_REVISION" \
  --local-dir "$MODEL_DIR" \
  config.json \
  tokenizer.json \
  model.safetensors.index.json \
  model-00001-of-00003.safetensors \
  model-00002-of-00003.safetensors \
  model-00003-of-00003.safetensors

echo
echo "===== VERIFY PINNED FILES ====="
test "$(sha256sum "$MODEL_DIR/config.json" | awk '{print $1}')" = "$EXPECTED_CONFIG_SHA"
test "$(sha256sum "$MODEL_DIR/model.safetensors.index.json" | awk '{print $1}')" = "$EXPECTED_INDEX_SHA"
test "$(sha256sum "$MODEL_DIR/tokenizer.json" | awk '{print $1}')" = "$EXPECTED_TOKENIZER_SHA"

for shard in \
  model-00001-of-00003.safetensors \
  model-00002-of-00003.safetensors \
  model-00003-of-00003.safetensors; do
  case "$shard" in
    model-00001-of-00003.safetensors)
      expected_size=3957900840
      expected_header_sha=250ec4c43e2be87ecbeed5120c37d3dbd24579ef87f36780335740b05d1a9859
      ;;
    model-00002-of-00003.safetensors)
      expected_size=3987450520
      expected_header_sha=194521e3023c7b8e8cdd2c19e5ff17343e6783d0e44ae3d96993759cc59f6315
      ;;
    model-00003-of-00003.safetensors)
      expected_size=99630640
      expected_header_sha=f23e30d936db0d3f77c1d47bdabc569bcb6cfec69fcf49f0cd46b61d43d02c92
      ;;
  esac
  path="$MODEL_DIR/$shard"
  test -s "$path"
  actual_size="$(stat -c '%s' "$path")"
  if [[ "$actual_size" != "$expected_size" ]]; then
    echo "ERROR: $shard size mismatch: $actual_size != $expected_size" >&2
    exit 2
  fi
  actual_header_sha="$(python3 - "$path" <<'PY'
import hashlib, struct, sys
with open(sys.argv[1], "rb") as f:
    prefix = f.read(8)
    size = struct.unpack("<Q", prefix)[0]
    header = f.read(size)
print(hashlib.sha256(prefix + header).hexdigest())
PY
)"
  if [[ "$actual_header_sha" != "$expected_header_sha" ]]; then
    echo "ERROR: $shard header SHA mismatch" >&2
    exit 2
  fi
done

echo "Pinned config/index/tokenizer hashes, shard sizes and header hashes: PASS"

echo
echo "===== LOCAL SAFETENSORS METADATA AUDIT ====="
$PYTHON "$ROOT/projects/llm.asm-qwen4B/tools/safetensors_metadata_audit.py" "$MODEL_DIR" --json > "$AUDIT"
$PYTHON - "$AUDIT" <<'PY'
import json, sys
r = json.load(open(sys.argv[1], encoding="utf-8"))
assert r["model_type"] == "qwen3"
assert r["tensor_count"] == 398
assert r["tensor_payload_bytes"] == 8044936192
assert len(r["shards"]) == 3
assert r["shape_audit"]["checked"] and not r["shape_audit"]["missing"] and not r["shape_audit"]["mismatches"]
assert r["config"]["tie_word_embeddings"] is True
print("Local header/index/shape audit: PASS (398 BF16 tensors, 3 shards)")
PY

echo
echo "===== BUILD LOCAL NASM VALIDATOR ====="
nasm -f elf64 -I "$UPSTREAM_DIR/shared/" \
  "$ROOT/projects/llm.asm-qwen4B/tools/asmbin_validate.asm" \
  -o "$BUILD_DIR/asmbin_validate.o"
gcc -std=c11 -O2 -Wall -Wextra -Werror -no-pie \
  "$ROOT/projects/llm.asm-qwen4B/tools/asmbin_validate_cli.c" \
  "$BUILD_DIR/asmbin_validate.o" -Wl,-z,noexecstack \
  -o "$NATIVE_CLI"
chmod 700 "$NATIVE_CLI"
truncate -s 127 "$BUILD_DIR/truncated.asmbin"
set +e
"$NATIVE_CLI" "$BUILD_DIR/truncated.asmbin"
TRUNCATED_STATUS=$?
set -e
if [[ "$TRUNCATED_STATUS" -ne 1 ]]; then
  echo "ERROR: native validator truncated-file smoke test returned $TRUNCATED_STATUS" >&2
  exit 2
fi

cat > "$RUNNER" <<'RUNNER_EOF'
#!/usr/bin/env bash
set -Eeuo pipefail
for var in ROOT MODEL_DIR OUTPUT NATIVE_CLI REPORT STATE PYTHON; do
  if [[ -z "${!var:-}" ]]; then
    echo "missing environment variable: $var" >&2
    exit 2
  fi
done

finish() {
  rc=$?
  if [[ "$rc" -eq 0 ]]; then
    printf 'STATUS=PASS\n' >> "$STATE"
  else
    printf 'STATUS=FAIL\n' >> "$STATE"
  fi
  printf 'EXPORT_EXIT_CODE=%s\n' "$rc" >> "$STATE"
}
trap finish EXIT

printf 'STATUS=EXPORT_RUNNING\n' >> "$STATE"
"$PYTHON" "$ROOT/projects/llm.asm-qwen4B/tools/asmbin_stream_writer.py" \
  "$MODEL_DIR" \
  --out "$OUTPUT" \
  --max-seq-len 4096 \
  --chunk-rows 64 \
  --max-rss-gib 4 \
  --native-validator "$NATIVE_CLI" | tee "$REPORT"

echo "===== SECOND NATIVE VALIDATION ====="
"$NATIVE_CLI" "$OUTPUT"

echo "===== MANIFEST AND OUTPUT HASH ====="
python3 - "$OUTPUT" <<'PY'
import hashlib, json, pathlib, sys
output = pathlib.Path(sys.argv[1])
manifest_path = pathlib.Path(str(output) + ".manifest.json")
manifest = json.loads(manifest_path.read_text(encoding="utf-8"))
digest = hashlib.sha256()
with output.open("rb") as source:
    for block in iter(lambda: source.read(1024 * 1024), b""):
        digest.update(block)
actual = digest.hexdigest()
assert manifest["output"]["sha256"] == actual
assert manifest["output"]["bytes"] == output.stat().st_size
print(f"OUTPUT_BYTES={output.stat().st_size}")
print(f"OUTPUT_SHA256={actual}")
print(f"PEAK_RSS_BYTES={manifest['peak_rss_bytes']}")
print(f"MANIFEST={manifest_path}")
with open(__import__("os").environ["STATE"], "a", encoding="utf-8") as state:
    state.write("OUTPUT_BYTES={}\n".format(output.stat().st_size))
    state.write("OUTPUT_SHA256={}\n".format(actual))
    state.write("PEAK_RSS_BYTES={}\n".format(manifest["peak_rss_bytes"]))
PY
sha256sum "$OUTPUT" "$OUTPUT.manifest.json"
RUNNER_EOF
chmod 700 "$RUNNER"

export ROOT MODEL_DIR OUTPUT NATIVE_CLI REPORT STATE PYTHON
printf 'STATUS=DOWNLOAD_AND_AUDIT_PASS\n' >> "$STATE"
echo
echo "===== LAUNCH LOW-PRIORITY EXPORT ====="
nohup setsid nice -n 10 ionice -c 2 -n 7 bash "$RUNNER" \
  > "$EXPORT_LOG" 2>&1 < /dev/null &
EXPORT_PID=$!
printf '%s\n' "$EXPORT_PID" > "$PIDFILE"
printf 'EXPORT_PID=%s\nEXPORT_LOG=%s\nEXPORT_STATE=%s\n' \
  "$EXPORT_PID" "$EXPORT_LOG" "$STATE" >> "$STATE"
echo "Export launched: PID=$EXPORT_PID"
echo "Download log: $DOWNLOAD_LOG"
echo "Export log:   $EXPORT_LOG"
echo "State: $STATE"
echo "Monitor: ps -p $EXPORT_PID -o pid,stat,etime,%cpu,%mem,cmd"
echo "Then: tail -n 80 $EXPORT_LOG"
