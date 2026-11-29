#!/usr/bin/env bash
# Detached, low-priority CPU inference smoke test for the pinned Qwen3-4B ASMBIN.
# Builds a disposable upstream snapshot; never modifies the reference clone.
set -Eeuo pipefail

BRANCH="research/llm-asm-qwen4b-2026-11-26"
EXPECTED_UPSTREAM="48feccbfd57cb669440f31ff64958d95bb8b848e"
EXPECTED_ASM_BLOB="c946cb50b736609d91cc113a179f772e2eae731e"
EXPECTED_PATCH_BLOB="f7140e7da4f476383a49ee69afad028d22f4267b"
EXPECTED_MODEL_BYTES="4284422336"
EXPECTED_MODEL_SHA="8d93d50192f834d592b3ac97ad333472d054b38aee9d609356eb57dd050bf7bc"
EXPECTED_MANIFEST_SHA="7d48f3d22cd57968bc24784db7316c76445478d94111336595ad1bfb35612fba"

UPSTREAM="$HOME/leones-work/llm.asm-qwen4B-reference"
MODEL="$HOME/models/qwen3-4b-q8_0.asmbin"
MANIFEST="$HOME/models/qwen3-4b-q8_0.asmbin.manifest.json"
PR_URL="https://github.com/robertosantosx2/LEONES.git"
TAG="qwen3-4b-cpu-inference-fastq8-0-msi-20261129"
LOG="$HOME/$TAG.log"
STATE="$HOME/$TAG.state"
PIDFILE="$HOME/$TAG.pid"
SCRIPT_PATH="$(realpath "$0")"

worker() {
    # These variables must survive until the shell EXIT trap runs.
    # The worker function returns before the parent shell exits.
    tmp="$1"
    state="$2"
    log="$3"
    pr_head=""
    asm_blob=""
    patch_blob=""
    run_rc=""
    gen_tokens=""
    max_rss_kb=""
    model_sha_after=""
    finish() {
        local rc=$?
        trap - EXIT
        if [[ "$rc" -eq 0 ]]; then
            {
                echo "STATUS=PASS"
                echo "EXIT_CODE=0"
                echo "UPSTREAM_COMMIT=$EXPECTED_UPSTREAM"
                echo "PR_HEAD=$pr_head"
                echo "MODEL_SHA256=$EXPECTED_MODEL_SHA"
                echo "MODEL_BYTES=$EXPECTED_MODEL_BYTES"
                echo "FAST_Q8=0"
                echo "CONTEXT=128"
                echo "THREADS=4"
                echo "MAX_TOKENS=8"
                echo "GEN_TOKENS=$gen_tokens"
                echo "MAX_RSS_KB=$max_rss_kb"
                echo "ENDED_UTC=$(date -u +%FT%TZ)"
            } > "$state"
        else
            {
                echo "STATUS=FAIL"
                echo "EXIT_CODE=$rc"
                echo "UPSTREAM_COMMIT=$EXPECTED_UPSTREAM"
                echo "PR_HEAD=$pr_head"
                echo "ENDED_UTC=$(date -u +%FT%TZ)"
            } > "$state"
        fi
        rm -rf -- "$tmp"
        exit "$rc"
    }
    trap finish EXIT
    ulimit -c 0
    mkdir -p "$tmp/upstream" "$tmp/leones"

    echo "===== SNAPSHOT PINNED UPSTREAM (READ-ONLY SOURCE CLONE) ====="
    git -C "$UPSTREAM" archive "$EXPECTED_UPSTREAM" | tar -x -C "$tmp/upstream"

    echo "===== FETCH PR GUARD/PATCH FROM GITHUB ====="
    git init --bare -q "$tmp/leones.git"
    git --git-dir="$tmp/leones.git" fetch -q --no-tags --depth=1 "$PR_URL" "$BRANCH"
    pr_head="$(git --git-dir="$tmp/leones.git" rev-parse FETCH_HEAD)"
    asm_blob="$(git --git-dir="$tmp/leones.git" rev-parse "$pr_head:projects/llm.asm-qwen4B/tools/asmbin_validate.asm")"
    patch_blob="$(git --git-dir="$tmp/leones.git" rev-parse "$pr_head:projects/llm.asm-qwen4B/patches/upstream-model-init-guard.patch")"
    [[ "$asm_blob" == "$EXPECTED_ASM_BLOB" && "$patch_blob" == "$EXPECTED_PATCH_BLOB" ]] || {
        echo "ERROR: guard/patch blobs no coinciden con la revisión auditada"; exit 3;
    }
    git --git-dir="$tmp/leones.git" archive "$pr_head" projects/llm.asm-qwen4B | tar -x -C "$tmp/leones"
    cp "$tmp/leones/projects/llm.asm-qwen4B/tools/asmbin_validate.asm" \
       "$tmp/upstream/shared/asmbin_validate.asm"
    git -C "$tmp/upstream" apply --check --whitespace=error \
       "$tmp/leones/projects/llm.asm-qwen4B/patches/upstream-model-init-guard.patch"
    git -C "$tmp/upstream" apply --whitespace=error \
       "$tmp/leones/projects/llm.asm-qwen4B/patches/upstream-model-init-guard.patch"

    echo "===== BUILD LINUX CPU REFERENCE PATH FAST_Q8=0 ====="
    make -C "$tmp/upstream" inference FAST_Q8=0

    echo "===== REAL QWEN3-4B INFERENCE: CPU / CONTEXT 128 ====="
    set +e
    /usr/bin/time -f 'MAX_RSS_KB=%M ELAPSED_SECONDS=%e EXIT=%x' \
      timeout 600 "$tmp/upstream/build/asm-llm" \
        -m "$MODEL" \
        -p "Reply with exactly one word: READY." \
        -n 8 -c 128 -t 4 --print-tokens \
        > "$tmp/run.stdout" 2> "$tmp/run.stderr"
    run_rc=$?
    set -e
    cat "$tmp/run.stdout"
    cat "$tmp/run.stderr"
    [[ "$run_rc" -eq 0 ]] || {
        echo "ERROR: inference exit=$run_rc"; exit 4;
    }
    gen_tokens="$(sed -n 's/^GEN_TOKENS://p' "$tmp/run.stderr" | tail -n 1)"
    [[ "$gen_tokens" =~ ^[0-9]+(,[0-9]+)*$ ]] || {
        echo "ERROR: no se observó una secuencia GEN_TOKENS no vacía"; exit 5;
    }
    max_rss_kb="$(sed -n 's/.*MAX_RSS_KB=\([0-9][0-9]*\).*/\1/p' "$tmp/run.stderr" | tail -n 1)"
    [[ -n "$max_rss_kb" ]] || { echo "ERROR: no se pudo medir MAX_RSS_KB"; exit 6; }

    echo "===== MODEL INTEGRITY AFTER INFERENCE ====="
    model_sha_after="$(sha256sum "$MODEL" | awk '{print $1}')"
    [[ "$model_sha_after" == "$EXPECTED_MODEL_SHA" ]] || {
        echo "ERROR: el ASMBIN cambió durante la inferencia"; exit 7;
    }
    echo "MODEL_SHA256=$model_sha_after"
    echo "GEN_TOKENS=$gen_tokens"
    echo "MAX_RSS_KB=$max_rss_kb"
    echo "RESULT=PASS"
}

if [[ "$#" -gt 0 ]] && [[ "$1" == "--worker" ]]; then
    worker "$2" "$3" "$4"
    exit $?
fi

for cmd in git tar make nasm ld sha256sum stat awk grep sed free timeout setsid nice ionice realpath python3; do
    command -v "$cmd" >/dev/null 2>&1 || { echo "ERROR: falta $cmd"; exit 2; }
done
[[ -x /usr/bin/time ]] || { echo "ERROR: falta /usr/bin/time"; exit 2; }
[[ -d "$UPSTREAM/.git" ]] || { echo "ERROR: falta upstream $UPSTREAM"; exit 2; }
[[ -s "$MODEL" && -s "$MANIFEST" ]] || { echo "ERROR: falta ASMBIN o manifiesto"; exit 2; }
[[ "$(git -C "$UPSTREAM" rev-parse HEAD)" == "$EXPECTED_UPSTREAM" ]] || {
    echo "ERROR: upstream local no está en el commit fijado"; exit 2;
}
[[ "$(git branch --show-current)" == "$BRANCH" ]] || {
    echo "ERROR: worktree LEONES no está en la rama esperada"; exit 2;
}
[[ -z "$(git status --porcelain)" ]] || {
    echo "ERROR: worktree LEONES tiene cambios; no se inicia la prueba"; exit 2;
}
MODEL_BYTES="$(stat -c '%s' "$MODEL")"
[[ "$MODEL_BYTES" == "$EXPECTED_MODEL_BYTES" ]] || {
    echo "ERROR: tamaño ASMBIN inesperado: $MODEL_BYTES"; exit 2;
}
[[ "$(sha256sum "$MODEL" | awk '{print $1}')" == "$EXPECTED_MODEL_SHA" ]] || {
    echo "ERROR: SHA-256 ASMBIN inesperado"; exit 2;
}
[[ "$(sha256sum "$MANIFEST" | awk '{print $1}')" == "$EXPECTED_MANIFEST_SHA" ]] || {
    echo "ERROR: SHA-256 manifiesto inesperado"; exit 2;
}
python3 - "$MANIFEST" "$EXPECTED_MODEL_SHA" "$EXPECTED_MODEL_BYTES" <<'PY'
import json
import sys
from pathlib import Path
manifest = json.loads(Path(sys.argv[1]).read_text(encoding="utf-8"))
assert manifest["format"] == "ASMBIN v2"
assert manifest["output"]["sha256"] == sys.argv[2]
assert manifest["output"]["bytes"] == int(sys.argv[3])
assert manifest["tokenizer_check"]["valid"] is True
assert manifest["tokenizer_check"]["max_displaced_probes"] <= 1024
assert manifest["peak_rss_bytes"] <= 4 * 1024**3
print("ASMBIN v2 manifest and tokenizer: PASS")
PY

MEM_AVAILABLE_KB="$(awk '/^MemAvailable:/ {print $2}' /proc/meminfo)"
MIN_MEM_KB=$((6 * 1024 * 1024))
if [[ -z "$MEM_AVAILABLE_KB" ]] || (( MEM_AVAILABLE_KB < MIN_MEM_KB )); then
    echo "ERROR: need at least 6 GiB MemAvailable; available_kB=$MEM_AVAILABLE_KB"
    exit 2
fi
if [[ -f "$PIDFILE" ]] && kill -0 "$(cat "$PIDFILE")" 2>/dev/null; then
    echo "ERROR: ya hay una prueba activa (PID $(cat "$PIDFILE"))"
    exit 2
fi

TMP="$(mktemp -d /tmp/qwen3-4b-inference-msi.XXXXXX)"
: > "$LOG"
printf 'STATUS=RUNNING\nMODEL_SHA256=%s\nMEM_AVAILABLE_KB=%s\n' \
    "$EXPECTED_MODEL_SHA" "$MEM_AVAILABLE_KB" > "$STATE"
nohup setsid nice -n 10 ionice -c2 -n7 \
    bash "$SCRIPT_PATH" --worker "$TMP" "$STATE" "$LOG" \
    >> "$LOG" 2>&1 < /dev/null &
PID=$!
printf '%s\n' "$PID" > "$PIDFILE"
printf 'INFERENCE_PID=%s\nLOG=%s\nSTATE=%s\n' "$PID" "$LOG" "$STATE"
