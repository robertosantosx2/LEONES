#!/usr/bin/env bash
# Pinned Qwen3-8B BF16 download + metadata verification + detached CPU-only ASMBIN export.
# Deliberately gated: byte-112 untied-head contract is still provisional upstream.
set -Eeuo pipefail

readonly BRANCH="research/llm-asm-qwen8b-2026-11-30"
readonly UPSTREAM_COMMIT="48feccbfd57cb669440f31ff64958d95bb8b848e"
readonly UPSTREAM_URL="https://github.com/alesha-pro/llm.asm.git"
readonly REPO_URL="https://github.com/robertosantosx2/LEONES.git"
readonly HF_REPO="Qwen/Qwen3-8B"
readonly HF_REVISION="e8bbd8252970581ea5b08b6a5b3e668adaf3161a"
TAG="${QWEN3_8B_JOB_TAG:-qwen3-8b-download-export-2026-11-30-$(date +%H%M%S)}"
MODEL_DIR="${QWEN3_8B_MODEL_DIR:-$HOME/models/qwen3-8b-bf16}"
OUTPUT="${QWEN3_8B_OUTPUT:-$HOME/models/qwen3-8b-q8_0.asmbin}"
JOB="$HOME/.local/state/$TAG"
BUILD="$HOME/.cache/qwen3-8b-native"
VENV="$HOME/.cache/qwen3-8b-cpu-validation-venv"
PYTHON="$VENV/bin/python"

if [[ "${ALLOW_PROVISIONAL_LM_HEAD_CONTRACT:-0}" != "1" ]]; then
  cat >&2 <<'MSG'
BLOCKED: the byte-112 off_lm_head ASMBIN contract is still provisional.
The upstream maintainer has not confirmed it. No model files were downloaded.
After explicitly accepting that risk, rerun with:
  ALLOW_PROVISIONAL_LM_HEAD_CONTRACT=1
MSG
  exit 3
fi

for cmd in git tar hf python3 sha256sum df awk stat nasm gcc; do
  command -v "$cmd" >/dev/null 2>&1 || { echo "ERROR: missing command: $cmd" >&2; exit 2; }
done
[[ ! -e "$OUTPUT" ]] || { echo "ERROR: output already exists; refusing to overwrite: $OUTPUT" >&2; exit 2; }
case "$OUTPUT" in "$MODEL_DIR"/*) echo "ERROR: output must be outside model directory" >&2; exit 2 ;; esac
[[ ! -e "$JOB" ]] || { echo "ERROR: job directory already exists: $JOB" >&2; exit 2; }

mkdir -p "$MODEL_DIR" "$(dirname "$OUTPUT")" "$JOB" "$BUILD"
finish_download(){ rc=$?; if [[ -f "$JOB/run.state" ]]; then printf "DOWNLOAD_SCRIPT_EXIT_CODE=%s\\n" "$rc" >> "$JOB/run.state"; if ((rc!=0)); then printf "DOWNLOAD_STATUS=FAIL\\n" >> "$JOB/run.state"; else printf "DOWNLOAD_STATUS=PASS\\n" >> "$JOB/run.state"; fi; fi; }
trap finish_download EXIT
MODEL_DISK="$(df -B1 --output=avail "$MODEL_DIR" | tail -n 1 | tr -d ' ')"
OUTPUT_DISK="$(df -B1 --output=avail "$(dirname "$OUTPUT")" | tail -n 1 | tr -d ' ')"
MEM_KB="$(awk '/^MemAvailable:/ {print $2}' /proc/meminfo)"
MIN_DISK=$((32 * 1024 * 1024 * 1024))
MIN_MEM_KB=$((4 * 1024 * 1024))
if [[ -z "$MEM_KB" ]] || (( MODEL_DISK < MIN_DISK || OUTPUT_DISK < MIN_DISK || MEM_KB < MIN_MEM_KB )); then
  echo "ERROR: require >=32 GiB free on both model/output filesystems and >=4 GiB MemAvailable."
  echo "MODEL_DISK_BYTES=$MODEL_DISK OUTPUT_DISK_BYTES=$OUTPUT_DISK MEM_AVAILABLE_KB=$MEM_KB"
  exit 2
fi
if [[ ! -x "$PYTHON" ]] || ! "$PYTHON" -c 'import numpy' >/dev/null 2>&1; then
  python3 -m venv "$VENV"
  "$PYTHON" -m pip install --disable-pip-version-check numpy==2.2.6
fi
if [[ ! -x "$PYTHON" ]] || ! "$PYTHON" -c 'import numpy' >/dev/null 2>&1; then
  echo "ERROR: NumPy venv missing. Run the pinned MSI regression runner first to prepare it." >&2
  exit 2
fi

SRC="$JOB/source"
UPSTREAM="$JOB/upstream"
PROJECT="$SRC/projects/llm.asm-qwen4B"
mkdir -p "$SRC" "$UPSTREAM"
git init -q "$SRC"
git -C "$SRC" remote add origin "$REPO_URL"
git -C "$SRC" fetch --no-tags --depth=1 origin "$BRANCH"
LEONES_COMMIT="$(git -C "$SRC" rev-parse FETCH_HEAD)"
git -C "$SRC" checkout --detach -q FETCH_HEAD
git -C "$SRC" archive "$LEONES_COMMIT" projects/llm.asm-qwen4B | tar -x -C "$SRC"
git init -q "$UPSTREAM"
git -C "$UPSTREAM" remote add origin "$UPSTREAM_URL"
git -C "$UPSTREAM" fetch --no-tags --depth=1 origin "$UPSTREAM_COMMIT"
git -C "$UPSTREAM" checkout --detach -q FETCH_HEAD
test "$(git -C "$UPSTREAM" rev-parse HEAD)" = "$UPSTREAM_COMMIT"
echo "LEONES_COMMIT=$LEONES_COMMIT"
echo "UPSTREAM_COMMIT=$UPSTREAM_COMMIT"

: > "$JOB/download.log"
cat > "$JOB/run.state" <<STATE
STATUS=DOWNLOADING
BRANCH=$BRANCH
LEONES_COMMIT=$LEONES_COMMIT
UPSTREAM_COMMIT=$UPSTREAM_COMMIT
HF_REPO=$HF_REPO
HF_REVISION=$HF_REVISION
MODEL_DIR=$MODEL_DIR
OUTPUT=$OUTPUT
MODEL_DISK_BYTES=$MODEL_DISK
OUTPUT_DISK_BYTES=$OUTPUT_DISK
MEM_AVAILABLE_KB=$MEM_KB
ALLOW_PROVISIONAL_LM_HEAD_CONTRACT=1
STATE

echo "===== PINNED QWEN3-8B DOWNLOAD (FOREGROUND WITH PROGRESS) ====="
echo "Repo=$HF_REPO revision=$HF_REVISION"
echo "Expected BF16 payload=16,381,470,720 bytes; five shards."
hf download "$HF_REPO" --revision "$HF_REVISION" --local-dir "$MODEL_DIR" \
  config.json tokenizer.json model.safetensors.index.json \
  model-00001-of-00005.safetensors \
  model-00002-of-00005.safetensors \
  model-00003-of-00005.safetensors \
  model-00004-of-00005.safetensors \
  model-00005-of-00005.safetensors \
  2>&1 | tee "$JOB/download.log"

echo "===== VERIFY PINNED FILE HASHES, SIZES AND SAFETENSORS HEADERS ====="
verify_sha() {
  local file="$1" expected="$2" actual
  actual="$(sha256sum "$file" | awk '{print $1}')"
  [[ "$actual" == "$expected" ]] || { echo "ERROR: SHA mismatch $file expected=$expected actual=$actual" >&2; exit 10; }
}
verify_size() {
  local file="$1" expected="$2" actual
  actual="$(stat -c '%s' "$file")"
  [[ "$actual" == "$expected" ]] || { echo "ERROR: size mismatch $file expected=$expected actual=$actual" >&2; exit 11; }
}
verify_sha "$MODEL_DIR/config.json" "f7c4eadfbbf522470667b797a3c89be2524832d2d599797248dc304fff447c30"
verify_sha "$MODEL_DIR/model.safetensors.index.json" "f9fdbcb91c23971c13ec5d5f2573d2349e8f61f2f049371ec699281748fdb1bc"
verify_sha "$MODEL_DIR/tokenizer.json" "aeb13307a71acd8fe81861d94ad54ab689df773318809eed3cbe794b4492dae4"
python3 - "$MODEL_DIR" <<'PY'
import hashlib, pathlib, struct, sys
root=pathlib.Path(sys.argv[1])
shards=[
("model-00001-of-00005.safetensors",3996250744,"31d6a825ae35f11fb85b195b4c42c146c051e446433125a215336abdf95cbf5f","ed346f107488641acd6f53d38806d2781333953d011dfe0dc94f428694e30ced"),
("model-00002-of-00005.safetensors",3993160032,"5991236cea6fe21f3d43cab0f0e84448734fbbe0789816202989f2ddc9d18282","2c44d0fa7849265ae98de8ecb61d2ddb3535b50a9828a26276ab2b90f87972b3"),
("model-00003-of-00005.safetensors",3959604768,"c5185c4794be2d8a9784d5753c9922db38df478ce11f9ed0b415b7304d896836","3f86da86dba4b3a4896323c3f1f660682ef93e0ed966e5ce72a23bae056f16a9"),
("model-00004-of-00005.safetensors",3187841392,"b5ee7de71fbf17db3d5704e0c8f2bc7d005ca9e1d7ca2aeb19827b0cfcaa917a","f6affbde08a5eca2233a6f23b9a3e3ed60e8d985f04c7e962501589304708b83"),
("model-00005-of-00005.safetensors",1244659840,"20c2d6366ab85c90786ccdd829cd2b9e7d30ef3b2ebbb998280e7e4014b542ff","2358f01593ffc5065e2d8ed4d3c0d7edacb36168aca59ac9bba27b226499ede2"),
]
for name,size,sha,header_sha in shards:
 p=root/name
 assert p.is_file() and p.stat().st_size==size,(name,p.stat().st_size if p.exists() else None)
 h=hashlib.sha256()
 with p.open("rb") as f:
  for block in iter(lambda:f.read(4*1024*1024),b""): h.update(block)
 assert h.hexdigest()==sha,(name,h.hexdigest())
 with p.open("rb") as f:
  prefix=f.read(8); n=struct.unpack("<Q",prefix)[0]; head=f.read(n)
 assert hashlib.sha256(prefix+head).hexdigest()==header_sha,name
 print("SHARD_PASS",name,size,sha)
PY

echo "===== LOCAL SAFETENSORS METADATA AUDIT ====="
"$PYTHON" "$PROJECT/tools/safetensors_metadata_audit.py" "$MODEL_DIR" --json > "$JOB/qwen3-8b-local-audit.json"
"$PYTHON" - "$JOB/qwen3-8b-local-audit.json" <<'PY'
import json,sys
r=json.load(open(sys.argv[1],encoding="utf-8"))
assert r["model_type"]=="qwen3"
assert r["tensor_count"]==399
assert r["tensor_payload_bytes"]==16381470720
assert len(r["shards"])==5
assert r["shape_audit"]["checked"] and not r["shape_audit"]["missing"] and not r["shape_audit"]["mismatches"]
assert r["config"]["tie_word_embeddings"] is False
print("QWEN3_8B_LOCAL_METADATA_AUDIT=PASS")
PY

echo "===== BUILD NATIVE VALIDATOR ====="
nasm -f elf64 -I "$UPSTREAM/shared/" "$PROJECT/tools/asmbin_validate.asm" -o "$BUILD/asmbin_validate.o"
gcc -std=c11 -O2 -Wall -Wextra -Werror -no-pie \
  "$PROJECT/tools/asmbin_validate_cli.c" "$BUILD/asmbin_validate.o" \
  -Wl,-z,noexecstack -o "$BUILD/asmbin_validate_cli"
chmod 700 "$BUILD/asmbin_validate_cli"

cat > "$JOB/export-worker.sh" <<'WORKER'
#!/usr/bin/env bash
set -Eeuo pipefail
JOB="$1"; MODEL_DIR="$2"; OUTPUT="$3"; PROJECT="$4"; NATIVE="$5"; PYTHON="$6"
finish(){ rc=$?; trap - EXIT; if ((rc==0)); then printf 'STATUS=PASS\nEXPORT_EXIT_CODE=0\n' >> "$JOB/run.state"; else printf 'STATUS=FAIL\nEXPORT_EXIT_CODE=%s\n' "$rc" >> "$JOB/run.state"; fi; exit "$rc"; }
trap finish EXIT
export CUDA_VISIBLE_DEVICES="" NVIDIA_VISIBLE_DEVICES=void OPENBLAS_NUM_THREADS=1 OMP_NUM_THREADS=1 MKL_NUM_THREADS=1
echo "===== STREAMING CPU-ONLY QWEN3-8B EXPORT ====="
"$PYTHON" "$PROJECT/tools/asmbin_stream_writer.py" "$MODEL_DIR" \
  --out "$OUTPUT" --max-seq-len 4096 --chunk-rows 32 --max-rss-gib 4 \
  --native-validator "$NATIVE" | tee "$JOB/qwen3-8b-export.json"
"$NATIVE" "$OUTPUT"
python3 - "$OUTPUT" "$JOB" <<'PY'
import hashlib,json,pathlib,sys
p=pathlib.Path(sys.argv[1]); job=pathlib.Path(sys.argv[2])
m=json.loads(pathlib.Path(str(p)+".manifest.json").read_text())
h=hashlib.sha256()
with p.open("rb") as f:
 for block in iter(lambda:f.read(4*1024*1024),b""): h.update(block)
digest=h.hexdigest()
assert m["output"]["sha256"]==digest
assert m["output"]["bytes"]==p.stat().st_size
assert m["dimensions"]["off_lm_head"]>0
assert m["dimensions"]["lm_head_bytes"]>0
print("QWEN3_8B_EXPORT=PASS")
print("OUTPUT_BYTES={}".format(p.stat().st_size))
print("OUTPUT_SHA256={}".format(digest))
print("PEAK_RSS_BYTES={}".format(m["peak_rss_bytes"]))
(job/"qwen3-8b-export.sha256").write_text(digest+"  "+p.name+"\n")
PY
sha256sum "$OUTPUT" "$OUTPUT.manifest.json" | tee "$JOB/qwen3-8b-artifacts.sha256"
WORKER
chmod 700 "$JOB/export-worker.sh"
printf 'STATUS=EXPORT_RUNNING\nWEIGHT_PAYLOAD_BYTES_DOWNLOADED=16381470720\n' >> "$JOB/run.state"
: > "$JOB/export.log"
nohup setsid nice -n 10 ionice -c 2 -n 7 bash "$JOB/export-worker.sh" \
  "$JOB" "$MODEL_DIR" "$OUTPUT" "$PROJECT" "$BUILD/asmbin_validate_cli" "$PYTHON" \
  > "$JOB/export.log" 2>&1 < /dev/null &
PID=$!
printf '%s\n' "$PID" > "$JOB/export.pid"
printf 'EXPORT_PID=%s\nEXPORT_LOG=%s\nSTATE=%s\n' "$PID" "$JOB/export.log" "$JOB/run.state"
echo "Download, hashes, local audit and native validator build passed. CPU-only export detached."
