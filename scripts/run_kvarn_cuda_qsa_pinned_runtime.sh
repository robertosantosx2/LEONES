#!/usr/bin/env bash
set -Eeuo pipefail

ROOT="$(git rev-parse --show-toplevel)"
REF="$ROOT/research/experiments/strata-kvarn-k4v2-20261214/reference"
OUT="${TMPDIR:-/tmp}/kvarn_cuda_qsa_pinned_runtime_test"

command -v nvcc >/dev/null || {
  echo "nvcc is required" >&2
  exit 2
}

nvcc --version
nvcc -std=c++17 -arch=sm_86 -Xcompiler=-Wall,-Wextra,-Wconversion \
  "$REF/kvarn_cuda_qsa_event_chain.cu" \
  "$REF/kvarn_cuda_qsa_pinned_runtime_test.cu" \
  -o "$OUT"

"$OUT"
