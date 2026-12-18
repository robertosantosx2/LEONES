#!/usr/bin/env bash
# Bounded, read-only Android metrics sampler. No device-side writes.
set -Eeuo pipefail
umask 077
INTERVAL="${INTERVAL_SECONDS:-60}"
DURATION="${DURATION_SECONDS:-3600}"
OUT="${1:-mobile-home-servers-metrics-$(date -u +%Y%m%dT%H%M%SZ).csv}"
ADB_BIN="${ADB:-adb}"
[[ "$INTERVAL" =~ ^[0-9]+$ && "$INTERVAL" -ge 5 ]] || { echo "INTERVAL_SECONDS must be an integer >= 5" >&2; exit 2; }
[[ "$DURATION" =~ ^[0-9]+$ && "$DURATION" -ge "$INTERVAL" ]] || { echo "DURATION_SECONDS must be >= INTERVAL_SECONDS" >&2; exit 2; }
adb_cmd() { if [[ -n "${ADB_SERIAL:-}" ]]; then "$ADB_BIN" -s "$ADB_SERIAL" "$@"; else "$ADB_BIN" "$@"; fi; }
command -v "$ADB_BIN" >/dev/null 2>&1 || { echo "adb not found" >&2; exit 127; }
[[ "$(adb_cmd get-state 2>/dev/null || true)" == "device" ]] || { echo "No single authorized device; set ADB_SERIAL if needed." >&2; exit 2; }
[[ ! -e "$OUT" ]] || { echo "Refusing to overwrite: $OUT" >&2; exit 2; }
printf "timestamp_utc,uptime_seconds,mem_available_kb,battery_level,battery_temp_tenths_c,battery_voltage_mv,thermal_summary\n" > "$OUT"
start=$SECONDS
while (( SECONDS - start < DURATION )); do
  stamp="$(date -u +%Y-%m-%dT%H:%M:%SZ)"
  uptime="$(adb_cmd shell cat /proc/uptime 2>/dev/null | awk '{print $1}' | cut -d. -f1)"
  mem="$(adb_cmd shell awk '/^MemAvailable:/ {print $2}' /proc/meminfo 2>/dev/null | tr -d "\r")"
  battery="$(adb_cmd shell dumpsys battery 2>/dev/null | tr -d "\r")"
  level="$(printf "%s\n" "$battery" | awk -F: '/level:/ {gsub(/[[:space:]]/,"",$2); print $2; exit}')"
  temp="$(printf "%s\n" "$battery" | awk -F: '/temperature:/ {gsub(/[[:space:]]/,"",$2); print $2; exit}')"
  voltage="$(printf "%s\n" "$battery" | awk -F: '/voltage:/ {gsub(/[[:space:]]/,"",$2); print $2; exit}')"
  thermal="$(adb_cmd shell dumpsys thermalservice 2>/dev/null | tr -d "\r" | grep -Ei "temperature|mValue|mType|mName|mStatus" | head -n 8 | tr "\n," "  " | sed 's/"/""/g')"
  printf '"%s",%s,%s,%s,%s,%s,"%s"\n' "$stamp" "${uptime:-}" "${mem:-}" "${level:-}" "${temp:-}" "${voltage:-}" "$thermal" >> "$OUT"
  sleep "$INTERVAL"
done
echo "Sampling complete: $OUT"
echo "Battery temperature is in tenths of a degree Celsius when Android exposes that field; this is not calibrated power measurement."
