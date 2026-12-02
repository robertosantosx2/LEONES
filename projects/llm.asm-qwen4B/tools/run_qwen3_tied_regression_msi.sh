#!/usr/bin/env bash
# Real-checkpoint tied-model regression. No model downloads; no historical outputs overwritten.
set -Eeuo pipefail
readonly BRANCH="research/llm-asm-qwen8b-2026-11-30"
readonly UPSTREAM_COMMIT="48feccbfd57cb669440f31ff64958d95bb8b848e"
readonly UPSTREAM_URL="https://github.com/alesha-pro/llm.asm.git"
readonly REPO_URL="https://github.com/robertosantosx2/LEONES.git"
TAG="${QWEN3_TIED_REGRESSION_TAG:-qwen3-tied-regression-2026-11-30}"
MODEL4B="${QWEN3_4B_MODEL_DIR:-$HOME/models/qwen3-4b-bf16}"
MODEL06B="${QWEN3_06B_MODEL_DIR:-$HOME/llm-asm-pr54-bench-20261130/models/qwen3-0.6b-bf16}"
OLD06B="${QWEN3_06B_ASMBIN:-$HOME/llm-asm-pr54-bench-20261130/models/qwen3-0.6b-q8_0.asmbin}"
if [[ ! -d "$MODEL06B" ]]; then
  for candidate in "$HOME/llm-asm-qwen3-experiment/source/models/qwen3-0.6b-bf16" "$HOME/models/qwen3-0.6b-bf16"; do
    if [[ -d "$candidate" ]]; then MODEL06B="$candidate"; break; fi
  done
fi
if [[ ! -s "$OLD06B" ]]; then
  for candidate in "$HOME/llm-asm-qwen3-experiment/source/models/qwen3-0.6b-q8_0.asmbin" "$HOME/models/qwen3-0.6b-q8_0.asmbin"; do
    if [[ -s "$candidate" ]]; then OLD06B="$candidate"; break; fi
  done
fi
JOB="$HOME/.local/state/$TAG"
for cmd in git tar python3 sha256sum df awk stat nasm gcc make timeout sed tee setsid nohup nice ionice; do
  command -v "$cmd" >/dev/null 2>&1 || { echo "ERROR: missing $cmd" >&2; exit 2; }
done
[[ -d "$MODEL4B" && -f "$MODEL4B/config.json" && -f "$MODEL4B/tokenizer.json" && -f "$MODEL4B/model.safetensors.index.json" ]] || { echo "ERROR: Qwen3-4B checkpoint missing/incomplete: $MODEL4B" >&2; exit 2; }
for f in model-00001-of-00003.safetensors model-00002-of-00003.safetensors model-00003-of-00003.safetensors; do
  [[ -s "$MODEL4B/$f" ]] || { echo "ERROR: missing $MODEL4B/$f" >&2; exit 2; }
done
[[ ! -e "$JOB" ]] || { echo "ERROR: job exists: $JOB"; exit 2; }
DISK="$(df -B1 --output=avail "$HOME" | tail -n 1 | tr -d ' ')"
MEM="$(awk '/^MemAvailable:/ {print $2}' /proc/meminfo)"
(( DISK >= 8*1024*1024*1024 && MEM >= 2*1024*1024 )) || { echo "ERROR: require 8 GiB free disk and 2 GiB MemAvailable; disk=$DISK mem_kB=$MEM"; exit 2; }
[[ -x /usr/bin/time ]] || { echo "ERROR: /usr/bin/time missing" >&2; exit 2; }
mkdir -p "$JOB/artifacts"
cat > "$JOB/worker.sh" <<'WORKER'
#!/usr/bin/env bash
set -Eeuo pipefail
JOB="$1"; MODEL4B="$2"; MODEL06B="$3"; OLD06B="$4"
BRANCH="$5"; UPSTREAM_COMMIT="$6"; UPSTREAM_URL="$7"; REPO_URL="$8"
SRC="$JOB/source"; UPSTREAM="$JOB/upstream"; PROJECT="$SRC/projects/llm.asm-qwen4B"
BUILD="$JOB/build"; ART="$JOB/artifacts"
VENV="$HOME/.cache/qwen3-8b-cpu-validation-venv"; PY="$VENV/bin/python"
RESULT_STATUS=PASS
finish(){ rc=$?; trap - EXIT; if ((rc==0)); then printf 'STATUS=%s\nEXIT_CODE=0\n' "$RESULT_STATUS" >> "$JOB/run.state"; else printf 'STATUS=FAIL\nEXIT_CODE=%s\n' "$rc" >> "$JOB/run.state"; fi; exit "$rc"; }
trap finish EXIT
export CUDA_VISIBLE_DEVICES="" NVIDIA_VISIBLE_DEVICES=void OPENBLAS_NUM_THREADS=1 OMP_NUM_THREADS=1 MKL_NUM_THREADS=1
echo "NO_MODEL_WEIGHT_DOWNLOAD=1"
git init -q "$SRC"; git -C "$SRC" remote add origin "$REPO_URL"; git -C "$SRC" fetch --no-tags --depth=1 origin "$BRANCH"
LEONES_COMMIT="$(git -C "$SRC" rev-parse FETCH_HEAD)"
git -C "$SRC" checkout --detach -q FETCH_HEAD
git -C "$SRC" archive "$LEONES_COMMIT" projects/llm.asm-qwen4B | tar -x -C "$SRC"
git init -q "$UPSTREAM"; git -C "$UPSTREAM" remote add origin "$UPSTREAM_URL"
git -C "$UPSTREAM" fetch --no-tags --depth=1 origin "$UPSTREAM_COMMIT"; git -C "$UPSTREAM" checkout --detach -q FETCH_HEAD
test "$(git -C "$UPSTREAM" rev-parse HEAD)" = "$UPSTREAM_COMMIT"
if [[ ! -x "$PY" ]] || ! "$PY" -c 'import numpy' >/dev/null 2>&1; then
  python3 -m venv "$VENV"; "$PY" -m pip install --disable-pip-version-check numpy==2.5.5
fi
verify_sha(){ actual="$(sha256sum "$1" | awk '{print $1}')"; [[ "$actual" == "$2" ]] || { echo "SHA mismatch $1 expected=$2 actual=$actual" >&2; exit 10; }; }
verify_size(){ actual="$(stat -c '%s' "$1")"; [[ "$actual" == "$2" ]] || { echo "SIZE mismatch $1 expected=$2 actual=$actual" >&2; exit 11; }; }
echo "===== QWEN3-4B SOURCE FINGERPRINT ====="
verify_sha "$MODEL4B/config.json" "8ba006f74fecfaaeb392872a60f4a480e7ec9860153d2e1b769ec81f9a147f8a"
verify_sha "$MODEL4B/model.safetensors.index.json" "6dc0981b8829fead746441f68f38f24c5ca4a3a66351f652c26c6df0efc43ab2"
verify_sha "$MODEL4B/tokenizer.json" "aeb13307a71acd8fe81861d94ad54ab689df773318809eed3cbe794b4492dae4"
verify_size "$MODEL4B/model-00001-of-00003.safetensors" 3957900840
verify_size "$MODEL4B/model-00002-of-00003.safetensors" 3987450520
verify_size "$MODEL4B/model-00003-of-00003.safetensors" 99630640
verify_sha "$MODEL4B/model-00001-of-00003.safetensors" "328a91d3122359d5547f9d79521205bc0a46e1f79a792dfe650e99fc2d651223"
verify_sha "$MODEL4B/model-00002-of-00003.safetensors" "6cd087b316306a68c562436b5492edbcf6e16c6dba3a1308279caa5a58e21ca5"
verify_sha "$MODEL4B/model-00003-of-00003.safetensors" "e4bf436957184f4eeb86a80e9db394503f1f56446b2e6b7edeac5b81470f4ca1"
mkdir -p "$BUILD"
nasm -f elf64 -I "$UPSTREAM/shared/" "$PROJECT/tools/asmbin_validate.asm" -o "$BUILD/validator.o"
gcc -std=c11 -O2 -Wall -Wextra -Werror -no-pie "$PROJECT/tools/asmbin_validate_cli.c" "$BUILD/validator.o" -Wl,-z,noexecstack -o "$BUILD/asmbin_validate_cli"
echo "===== REAL QWEN3-4B RE-EXPORT ====="
OUT4="$ART/qwen3-4b-regression.asmbin"
"$PY" "$PROJECT/tools/asmbin_stream_writer.py" "$MODEL4B" --out "$OUT4" --max-seq-len 4096 --chunk-rows 64 --max-rss-gib 4 --native-validator "$BUILD/asmbin_validate_cli" | tee "$JOB/qwen3-4b-export.json"
"$BUILD/asmbin_validate_cli" "$OUT4"
python3 - "$OUT4" <<'PY'
import hashlib,json,pathlib,sys
p=pathlib.Path(sys.argv[1]); m=json.loads(pathlib.Path(str(p)+".manifest.json").read_text())
h=hashlib.sha256()
with p.open("rb") as f:
 for block in iter(lambda:f.read(4*1024*1024),b""): h.update(block)
h=h.hexdigest()
assert p.stat().st_size==4284422336
assert h=="8d93d50192f834d592b3ac97ad333472d054b38aee9d609356eb57dd050bf7bc",h
assert m["output"]["sha256"]==h and m["dimensions"]["off_lm_head"]==0 and m["format"]=="ASMBIN v2"
with p.open("rb") as f: f.seek(112); assert f.read(16)==b"\0"*16
print("QWEN3_4B_REAL_REEXPORT=PASS",p.stat().st_size,h)
PY
printf 'QWEN3_4B_EXPORT=PASS\n' >> "$JOB/run.state"
echo "===== TIED RUNTIME REGRESSION: QWEN3-4B CPU ====="
cp "$PROJECT/tools/asmbin_validate.asm" "$UPSTREAM/shared/asmbin_validate.asm"
git -C "$UPSTREAM" apply --check "$PROJECT/patches/upstream-model-init-guard.patch"
git -C "$UPSTREAM" apply "$PROJECT/patches/upstream-model-init-guard.patch"
git -C "$UPSTREAM" apply --check "$PROJECT/patches/upstream-untied-lm-head-runtime.patch"
git -C "$UPSTREAM" apply "$PROJECT/patches/upstream-untied-lm-head-runtime.patch"
git -C "$UPSTREAM" diff --check
make -C "$UPSTREAM" inference FAST_Q8=0
set +e
/usr/bin/time -f 'MAX_RSS_KB=%M ELAPSED_SECONDS=%e EXIT=%x' timeout 600 \
  "$UPSTREAM/build/asm-llm" -m "$OUT4" -p "Reply with exactly one word: READY." \
  -n 2 -c 128 -t 4 --print-tokens > "$JOB/qwen3-4b-runtime.stdout" 2> "$JOB/qwen3-4b-runtime.stderr"
RUNTIME_RC=$?
set -e
cat "$JOB/qwen3-4b-runtime.stdout"
cat "$JOB/qwen3-4b-runtime.stderr"
[[ "$RUNTIME_RC" -eq 0 ]] || { echo "Qwen3-4B tied runtime regression failed: $RUNTIME_RC" >&2; exit 12; }
GEN_TOKENS="$(sed -n 's/^GEN_TOKENS://p' "$JOB/qwen3-4b-runtime.stderr" | tail -n 1)"
[[ "$GEN_TOKENS" =~ ^[0-9]+(,[0-9]+)*$ ]] || { echo "Qwen3-4B runtime did not emit GEN_TOKENS" >&2; exit 13; }
verify_sha "$OUT4" "8d93d50192f834d592b3ac97ad333472d054b38aee9d609356eb57dd050bf7bc"
printf 'QWEN3_4B_TIED_RUNTIME=PASS\n' >> "$JOB/run.state"
sha256sum "$OUT4" "$OUT4.manifest.json" | tee "$JOB/qwen3-4b-artifact.sha256"
echo "===== QWEN3-0.6B HISTORICAL REGRESSION ====="
REGRESSION06B_MODEL=""
if [[ -d "$MODEL06B" && -f "$MODEL06B/config.json" && -f "$MODEL06B/tokenizer.json" && -f "$MODEL06B/model.safetensors" ]]; then
  echo "QWEN3_06B_REVISION=c1899de289a04d12100db370d81485cdf75e47ca"
  verify_size "$MODEL06B/model.safetensors" 1503300328
  verify_sha "$MODEL06B/config.json" "660db3b73d788119c04535e48cf9be5f55bc3100841a718637ae695b442f27dd"
  verify_sha "$MODEL06B/tokenizer.json" "aeb13307a71acd8fe81861d94ad54ab689df773318809eed3cbe794b4492dae4"
  verify_sha "$MODEL06B/model.safetensors" "f47f71177f32bcd101b7573ec9171e6a57f4f4d31148d38e382306f42996874b"
  OUT6="$ART/qwen3-0.6b-regression.asmbin"
  "$PY" "$PROJECT/tools/asmbin_stream_writer.py" "$MODEL06B" --out "$OUT6" --max-seq-len 4096 --chunk-rows 64 --max-rss-gib 2 --native-validator "$BUILD/asmbin_validate_cli" | tee "$JOB/qwen3-0.6b-export.json"
  "$BUILD/asmbin_validate_cli" "$OUT6"
  python3 - "$OUT6" <<'PY'
import hashlib,pathlib,sys
p=pathlib.Path(sys.argv[1]); h=hashlib.sha256()
with p.open("rb") as f:
 for block in iter(lambda:f.read(4*1024*1024),b""): h.update(block)
h=h.hexdigest()
assert p.stat().st_size==643469504
assert h=="14dc92c18dfd4182be6627558f716b9e7c5ebf9bc657b0ff700304e5a6502796",h
print("QWEN3_06B_REAL_REEXPORT=PASS",p.stat().st_size,h)
PY
  REGRESSION06B_MODEL="$OUT6"
  printf 'QWEN3_06B=PASS\n' >> "$JOB/run.state"
elif [[ -s "$OLD06B" ]]; then
  verify_size "$OLD06B" 643469504
  verify_sha "$OLD06B" "14dc92c18dfd4182be6627558f716b9e7c5ebf9bc657b0ff700304e5a6502796"
  REGRESSION06B_MODEL="$OLD06B"
  RESULT_STATUS=PASS_WITH_LIMITED_06B_EVIDENCE
  printf 'QWEN3_06B=ARTIFACT_INTEGRITY_ONLY_SOURCE_MISSING\n' >> "$JOB/run.state"
else
  RESULT_STATUS=PASS_WITH_06B_SKIPPED
  printf 'QWEN3_06B=SKIP_SOURCE_AND_ARTIFACT_MISSING\n' >> "$JOB/run.state"
fi
if [[ -n "$REGRESSION06B_MODEL" ]]; then
  echo "===== TIED RUNTIME REGRESSION: QWEN3-0.6B CPU ====="
  MODEL06B_SHA="$(sha256sum "$REGRESSION06B_MODEL" | awk '{print $1}')"
  set +e
  /usr/bin/time -f 'MAX_RSS_KB=%M ELAPSED_SECONDS=%e EXIT=%x' timeout 300 \
    "$UPSTREAM/build/asm-llm" -m "$REGRESSION06B_MODEL" \
    -p "Reply with exactly one word: READY." -n 2 -c 128 -t 4 --print-tokens \
    > "$JOB/qwen3-0.6b-runtime.stdout" 2> "$JOB/qwen3-0.6b-runtime.stderr"
  RUNTIME06_RC=$?
  set -e
  cat "$JOB/qwen3-0.6b-runtime.stdout"; cat "$JOB/qwen3-0.6b-runtime.stderr"
  [[ "$RUNTIME06_RC" -eq 0 ]] || { echo "Qwen3-0.6B tied runtime regression failed: $RUNTIME06_RC" >&2; exit 14; }
  TOKENS06="$(sed -n 's/^GEN_TOKENS://p' "$JOB/qwen3-0.6b-runtime.stderr" | tail -n 1)"
  [[ "$TOKENS06" =~ ^[0-9]+(,[0-9]+)*$ ]] || { echo "Qwen3-0.6B runtime did not emit GEN_TOKENS" >&2; exit 15; }
  [[ "$(sha256sum "$REGRESSION06B_MODEL" | awk '{print $1}')" == "$MODEL06B_SHA" ]] || { echo "Qwen3-0.6B ASMBIN changed during inference" >&2; exit 16; }
  printf 'QWEN3_06B_TIED_RUNTIME=PASS\n' >> "$JOB/run.state"
fi
{
 echo "LEONES_COMMIT=$LEONES_COMMIT"; echo "UPSTREAM_COMMIT=$UPSTREAM_COMMIT"
 echo "QWEN3_4B_EXPECTED_SHA256=8d93d50192f834d592b3ac97ad333472d054b38aee9d609356eb57dd050bf7bc"
 echo "QWEN3_06B_REVISION=c1899de289a04d12100db370d81485cdf75e47ca"
 echo "QWEN3_06B_EXPECTED_SHA256=14dc92c18dfd4182be6627558f716b9e7c5ebf9bc657b0ff700304e5a6502796"
 echo "NO_MODEL_WEIGHT_DOWNLOAD=1"
} | tee "$JOB/summary.txt"
sha256sum "$JOB/summary.txt" | tee "$JOB/summary.sha256"
WORKER
chmod 700 "$JOB/worker.sh"
: > "$JOB/run.log"
printf 'STATUS=RUNNING\nBRANCH=%s\nMODEL4B=%s\nMODEL06B=%s\nNO_MODEL_WEIGHT_DOWNLOAD=1\n' "$BRANCH" "$MODEL4B" "$MODEL06B" > "$JOB/run.state"
nohup setsid nice -n 10 ionice -c 2 -n 7 bash "$JOB/worker.sh" "$JOB" "$MODEL4B" "$MODEL06B" "$OLD06B" "$BRANCH" "$UPSTREAM_COMMIT" "$UPSTREAM_URL" "$REPO_URL" > "$JOB/run.log" 2>&1 < /dev/null &
PID=$!
printf '%s\n' "$PID" > "$JOB/run.pid"
printf 'PID=%s\nLOG=%s\nSTATE=%s\n' "$PID" "$JOB/run.log" "$JOB/run.state"
echo "Detached real-checkpoint tied regression launched; no model payloads downloaded."
