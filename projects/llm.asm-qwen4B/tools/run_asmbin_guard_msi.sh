#!/usr/bin/env bash
# Detached, read-only MSI validation of the staged model_init guard patch.
set -Eeuo pipefail

EXPECTED_PR_HEAD="a795a1a7d94cce42e262752ace7c496c873b621b"
EXPECTED_UPSTREAM="48feccbfd57cb669440f31ff64958d95bb8b848e"
EXPECTED_ASM_BLOB="c946cb50b736609d91cc113a179f772e2eae731e"
EXPECTED_PATCH_BLOB="f7140e7da4f476383a49ee69afad028d22f4267b"
EXPECTED_MODEL_SHA="14dc92c18dfd4182be6627558f716b9e7c5ebf9bc657b0ff700304e5a6502796"
EXPECTED_TOKENIZER_SHA="aeb13307a71acd8fe81861d94ad54ab689df773318809eed3cbe794b4492dae4"

UPSTREAM="$HOME/leones-work/llm.asm-qwen4B-reference"
MODEL="$HOME/llm-asm-qwen3-experiment/source/models/qwen3-0.6b-q8_0.asmbin"
TOKENIZER="$HOME/llm-asm-qwen3-experiment/source/models/qwen3-0.6b-bf16/tokenizer.json"
PR_URL="https://github.com/robertosantosx2/LEONES.git"

TAG="llm-asm-qwen3-0.6b-guard-msi-20261128"
LOG="$HOME/$TAG.log"
STATE="$HOME/$TAG.state"
PIDFILE="$HOME/$TAG.pid"

for cmd in git tar make nasm gcc python3 sha256sum timeout setsid nice ionice; do
    command -v "$cmd" >/dev/null 2>&1 || { echo "ERROR: falta $cmd"; exit 2; }
done
[[ -d "$UPSTREAM/.git" ]] || { echo "ERROR: falta upstream $UPSTREAM"; exit 2; }
[[ -s "$MODEL" && -s "$TOKENIZER" ]] || { echo "ERROR: falta ASMBIN o tokenizer"; exit 2; }
[[ "$(git -C "$UPSTREAM" rev-parse HEAD)" == "$EXPECTED_UPSTREAM" ]] || {
    echo "ERROR: upstream local no está en el commit fijado"; exit 2;
}
[[ "$(sha256sum "$MODEL" | cut -d' ' -f1)" == "$EXPECTED_MODEL_SHA" ]] || {
    echo "ERROR: SHA-256 ASMBIN inesperado"; exit 2;
}
[[ "$(sha256sum "$TOKENIZER" | cut -d' ' -f1)" == "$EXPECTED_TOKENIZER_SHA" ]] || {
    echo "ERROR: SHA-256 tokenizer inesperado"; exit 2;
}

if [[ -f "$PIDFILE" ]] && kill -0 "$(cat "$PIDFILE")" 2>/dev/null; then
    echo "ERROR: ya hay una prueba activa (PID $(cat "$PIDFILE"))"; exit 2;
fi

TMP="$(mktemp -d /tmp/llm-asm-guard-msi.XXXXXX)"
WORKER="$TMP/worker.sh"
cat > "$WORKER" <<'WORKER'
#!/usr/bin/env bash
set -Eeuo pipefail
TMP="$1"
STATE="$2"
EXPECTED_PR_HEAD="a795a1a7d94cce42e262752ace7c496c873b621b"
EXPECTED_UPSTREAM="48feccbfd57cb669440f31ff64958d95bb8b848e"
EXPECTED_ASM_BLOB="c946cb50b736609d91cc113a179f772e2eae731e"
EXPECTED_PATCH_BLOB="f7140e7da4f476383a49ee69afad028d22f4267b"
EXPECTED_MODEL_SHA="14dc92c18dfd4182be6627558f716b9e7c5ebf9bc657b0ff700304e5a6502796"
EXPECTED_TOKENIZER_SHA="aeb13307a71acd8fe81861d94ad54ab689df773318809eed3cbe794b4492dae4"
UPSTREAM="$HOME/leones-work/llm.asm-qwen4B-reference"
MODEL="$HOME/llm-asm-qwen3-experiment/source/models/qwen3-0.6b-q8_0.asmbin"
TOKENIZER="$HOME/llm-asm-qwen3-experiment/source/models/qwen3-0.6b-bf16/tokenizer.json"
PR_URL="https://github.com/robertosantosx2/LEONES.git"
finish() {
    rc=$?
    trap - EXIT
    if [[ $rc -eq 0 ]]; then
        printf 'PASS\n' > "$STATE"
    else
        printf 'FAIL:%s\n' "$rc" > "$STATE"
    fi
    rm -rf -- "$TMP"
    exit "$rc"
}
trap finish EXIT

mkdir -p "$TMP/upstream" "$TMP/leones"
git -C "$UPSTREAM" archive "$EXPECTED_UPSTREAM" | tar -x -C "$TMP/upstream"

git init --bare -q "$TMP/leones.git"
git --git-dir="$TMP/leones.git" fetch -q --no-tags --depth=1 "$PR_URL" "$EXPECTED_PR_HEAD"
PR_HEAD="$(git --git-dir="$TMP/leones.git" rev-parse FETCH_HEAD)"
[[ "$PR_HEAD" == "$EXPECTED_PR_HEAD" ]] || {
    echo "ERROR: PR HEAD inesperado: $PR_HEAD"; exit 3;
}
ASM_BLOB="$(git --git-dir="$TMP/leones.git" rev-parse "$PR_HEAD:projects/llm.asm-qwen4B/tools/asmbin_validate.asm")"
PATCH_BLOB="$(git --git-dir="$TMP/leones.git" rev-parse "$PR_HEAD:projects/llm.asm-qwen4B/patches/upstream-model-init-guard.patch")"
[[ "$ASM_BLOB" == "$EXPECTED_ASM_BLOB" && "$PATCH_BLOB" == "$EXPECTED_PATCH_BLOB" ]] || {
    echo "ERROR: blobs de guard/patch no coinciden"; exit 3;
}
git --git-dir="$TMP/leones.git" archive "$PR_HEAD" projects/llm.asm-qwen4B | tar -x -C "$TMP/leones"

cp "$TMP/leones/projects/llm.asm-qwen4B/tools/asmbin_validate.asm" \
   "$TMP/upstream/shared/asmbin_validate.asm"
git -C "$TMP/upstream" apply --check --whitespace=error \
   "$TMP/leones/projects/llm.asm-qwen4B/patches/upstream-model-init-guard.patch"
git -C "$TMP/upstream" apply --whitespace=error \
   "$TMP/leones/projects/llm.asm-qwen4B/patches/upstream-model-init-guard.patch"

echo "===== BUILD LINUX FAST_Q8=1 ====="
make -C "$TMP/upstream" inference FAST_Q8=1

echo "===== MODEL REAL QWEN3-0.6B: GUARD + GENERACIÓN ====="
MODEL_SHA_BEFORE="$(sha256sum "$MODEL" | cut -d' ' -f1)"
TOKENIZER_SHA_BEFORE="$(sha256sum "$TOKENIZER" | cut -d' ' -f1)"
set +e
timeout 240 "$TMP/upstream/build/asm-llm" \
    -m "$MODEL" -p "Say exactly: ASMBIN guard accepted." -n 8 -c 128 -t 4
VALID_RC=$?
set -e
[[ $VALID_RC -eq 0 ]] || { echo "ERROR: inferencia válida terminó con $VALID_RC"; exit 4; }

echo "===== RECHAZO LIMPIO DE ASMBIN TRUNCADO ====="
head -c 127 "$MODEL" > "$TMP/truncated.asmbin"
set +e
timeout 30 "$TMP/upstream/build/asm-llm" \
    -m "$TMP/truncated.asmbin" -p "x" -n 1 -c 64 -t 1 \
    > "$TMP/truncated.log" 2>&1
BAD_RC=$?
set -e
cat "$TMP/truncated.log"
[[ $BAD_RC -eq 2 ]] || { echo "ERROR: se esperaba exit 2 para ASMBIN truncado; recibido $BAD_RC"; exit 5; }
grep -q "error: failed to load .asmbin model" "$TMP/truncated.log"

echo "===== RECHAZO DE RANK BPE DUPLICADO ====="
cp --reflink=auto "$MODEL" "$TMP/duplicate-rank.asmbin"
python3 - "$TMP/duplicate-rank.asmbin" <<'PY'
import mmap
import struct
import sys

path = sys.argv[1]
off_tokenizer = 128
hash_slots = 524288
entry_size = 16
empty_rank = 0xFFFFFFFF

with open(path, "r+b") as stream:
    with mmap.mmap(stream.fileno(), 0) as data:
        off_hash = struct.unpack_from("<4Q", data, off_tokenizer)[3]
        table = off_tokenizer + off_hash
        first_rank = None
        changed_slot = None
        for slot in range(hash_slots):
            rank = struct.unpack_from("<I", data, table + slot * entry_size + 12)[0]
            if rank == empty_rank:
                continue
            if first_rank is None:
                first_rank = rank
            else:
                struct.pack_into("<I", data, table + slot * entry_size + 12, first_rank)
                changed_slot = slot
                break
        if changed_slot is None:
            raise SystemExit("could not find two occupied BPE slots")
        data.flush()
        print(f"DUPLICATE_RANK_SLOT={changed_slot} DUPLICATE_RANK={first_rank}")
PY

set +e
timeout 30 "$TMP/upstream/build/asm-llm" \
    -m "$TMP/duplicate-rank.asmbin" -p "x" -n 1 -c 64 -t 1 \
    > "$TMP/duplicate-rank.log" 2>&1
DUP_RC=$?
set -e
cat "$TMP/duplicate-rank.log"
[[ $DUP_RC -eq 2 ]] || { echo "ERROR: se esperaba exit 2 para rank duplicado; recibido $DUP_RC"; exit 7; }
grep -q "error: failed to load .asmbin model" "$TMP/duplicate-rank.log"

MODEL_SHA_AFTER="$(sha256sum "$MODEL" | cut -d' ' -f1)"
TOKENIZER_SHA_AFTER="$(sha256sum "$TOKENIZER" | cut -d' ' -f1)"
[[ "$MODEL_SHA_BEFORE" == "$MODEL_SHA_AFTER" && "$MODEL_SHA_AFTER" == "$EXPECTED_MODEL_SHA" ]] || {
    echo "ERROR: cambió el ASMBIN"; exit 6;
}
[[ "$TOKENIZER_SHA_BEFORE" == "$TOKENIZER_SHA_AFTER" && "$TOKENIZER_SHA_AFTER" == "$EXPECTED_TOKENIZER_SHA" ]] || {
    echo "ERROR: cambió tokenizer.json"; exit 6;
}

echo "VALID_MODEL_EXIT=$VALID_RC"
echo "TRUNCATED_MODEL_EXIT=$BAD_RC"
echo "DUPLICATE_RANK_EXIT=$DUP_RC"
echo "ASMBIN_SHA256=$MODEL_SHA_AFTER"
echo "TOKENIZER_SHA256=$TOKENIZER_SHA_AFTER"
echo "RESULT=PASS"
WORKER
chmod 700 "$WORKER"

printf 'RUNNING\n' > "$STATE"
: > "$LOG"
nohup setsid nice -n 10 ionice -c2 -n7 bash "$WORKER" "$TMP" "$STATE" \
    >> "$LOG" 2>&1 < /dev/null &
PID=$!
printf '%s\n' "$PID" > "$PIDFILE"
printf 'Iniciado PID=%s\nLOG=%s\nSTATE=%s\n' "$PID" "$LOG" "$STATE"
