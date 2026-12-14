#!/usr/bin/env bash
# Low-impact CPU-only validation for the SGF-RS Phase 1 workspace.
set -Eeuo pipefail

ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
RUN_DIR="${1:-$HOME/logs/sgf-rs-msi-$(date -u +%Y%m%dT%H%M%SZ)}"
mkdir -p "$RUN_DIR"
cd "$ROOT"

{
  echo "started_utc=$(date -u +%Y-%m-%dT%H:%M:%SZ)"
  echo "repo_root=$ROOT"
  echo "commit=$(git -C "$ROOT" rev-parse HEAD 2>/dev/null || echo unknown)"
  echo "rustc=$(rustc --version 2>&1 || true)"
  echo "cargo=$(cargo --version 2>&1 || true)"
  echo "kernel=$(uname -a)"
  echo "host=$(hostname)"
  echo
  free -h 2>&1 || true
  echo
  swapon --show 2>&1 || true
} > "$RUN_DIR/environment.txt"

run_step() {
  local name="$1"
  shift
  printf 'RUNNING\n' > "$RUN_DIR/$name.status"
  if "$@" > "$RUN_DIR/$name.log" 2>&1; then
    printf '0\n' > "$RUN_DIR/$name.exit"
    printf 'PASS\n' > "$RUN_DIR/$name.status"
    echo "PASS: $name"
  else
    local code=$?
    printf '%s\n' "$code" > "$RUN_DIR/$name.exit"
    printf 'FAIL\n' > "$RUN_DIR/$name.status"
    echo "FAIL: $name (exit $code)"
    return "$code"
  fi
}

export CARGO_BUILD_JOBS="${CARGO_BUILD_JOBS:-2}"
run_step format cargo fmt --all
run_step format_check cargo fmt --all -- --check
run_step clippy cargo clippy --workspace --all-targets -- -D warnings
run_step tests cargo test --workspace --locked
run_step release_build cargo build --workspace --release --locked

git status --short > "$RUN_DIR/git-status.txt" 2>&1 || true
printf 'PASS\n' > "$RUN_DIR/overall.status"
echo "SGF-RS MSI validation PASS"
echo "RUN_DIR=$RUN_DIR"
