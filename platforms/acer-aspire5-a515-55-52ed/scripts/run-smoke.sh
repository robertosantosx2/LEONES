#!/usr/bin/env bash
set -euo pipefail
# No downloads, installation, or stress workloads. This only checks headroom and tool presence.
echo "=== SAFE SMOKE CHECK ==="
free -h
df -h "$HOME"
echo
echo "Available benchmark/runtime tools:"
for c in llama-cli llama-server ollama python3; do
  if command -v "$c" >/dev/null 2>&1; then printf '%s: %s\n' "$c" "$(command -v "$c")"; else printf '%s: absent\n' "$c"; fi
done
echo
echo "No inference or benchmark started. Review inventory and memory headroom before proceeding."
