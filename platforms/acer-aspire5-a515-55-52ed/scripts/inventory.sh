#!/usr/bin/env bash
set -u
echo "=== PLATFORM ==="
date -Is 2>/dev/null || date
uname -a
echo
echo "=== OS ==="
cat /etc/os-release 2>/dev/null || true
echo
echo "=== CPU ==="
lscpu 2>/dev/null || grep -m1 'model name' /proc/cpuinfo
echo
echo "=== MEMORY / SWAP ==="
free -h 2>/dev/null || cat /proc/meminfo
swapon --show 2>/dev/null || true
echo
echo "=== STORAGE (READ-ONLY) ==="
lsblk -o NAME,TYPE,SIZE,FSTYPE,MOUNTPOINT,MODEL 2>/dev/null || true
df -h "$HOME" 2>/dev/null || df -h
echo
echo "=== THERMAL / POWER (AVAILABLE SOURCES) ==="
for f in /sys/class/thermal/thermal_zone*/temp; do
  [ -r "$f" ] && printf '%s: ' "$f" && cat "$f"
done
command -v sensors >/dev/null 2>&1 && sensors || true
echo
echo "=== SOFTWARE / RUNTIME PRESENCE ==="
for c in python3 git gcc g++ cmake ninja llama-cli llama-server ollama llamafile; do
  command -v "$c" 2>/dev/null || true
done
python3 --version 2>/dev/null || true
echo
echo "=== GPU (OPTIONAL) ==="
command -v lspci >/dev/null 2>&1 && lspci | grep -Ei 'VGA|3D|Display' || true
