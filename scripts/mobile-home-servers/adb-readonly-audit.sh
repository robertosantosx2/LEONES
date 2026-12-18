#!/usr/bin/env bash
# Read-only Android inventory. No device-side writes.
set -Eeuo pipefail
umask 077
ADB_BIN="${ADB:-adb}"
OUT_DIR="${1:-mobile-home-servers-audit-$(date -u +%Y%m%dT%H%M%SZ)}"
mkdir -p "$OUT_DIR"
OUT_DIR="$(cd "$OUT_DIR" && pwd)"
REPORT="$OUT_DIR/device-audit.txt"
adb_cmd() { if [[ -n "${ADB_SERIAL:-}" ]]; then "$ADB_BIN" -s "$ADB_SERIAL" "$@"; else "$ADB_BIN" "$@"; fi; }
command -v "$ADB_BIN" >/dev/null 2>&1 || { echo "adb not found" >&2; exit 127; }
[[ "$(adb_cmd get-state 2>/dev/null || true)" == "device" ]] || { echo "No single authorized device; set ADB_SERIAL if needed." >&2; exit 2; }
section() { printf "\n===== %s =====\n" "$1" >> "$REPORT"; }
getprop_value() { local key="$1" value; value="$(adb_cmd shell getprop "$key" 2>/dev/null | tr -d "\r" | head -n 1)"; printf "%s=%s\n" "$key" "$value" >> "$REPORT"; }
[[ ! -e "$REPORT" ]] || { echo "Refusing to overwrite: $REPORT" >&2; exit 2; }
: > "$REPORT"
{ printf "LEONES Mobile-Home-Servers read-only Android audit\n"; printf "captured_utc=%s\n" "$(date -u +%Y-%m-%dT%H:%M:%SZ)"; printf "privacy=unique identifiers and network addresses omitted\n"; } >> "$REPORT"
section "Non-unique device/build identity"
for key in ro.product.manufacturer ro.product.model ro.product.device ro.product.name ro.build.version.release ro.build.version.sdk ro.build.version.security_patch ro.build.version.incremental ro.hardware ro.board.platform ro.product.cpu.abi; do getprop_value "$key"; done
printf "physical_kernel=" >> "$REPORT"; adb_cmd shell uname -r 2>/dev/null | tr -d "\r" >> "$REPORT" || true
section "Memory and storage"
adb_cmd shell sh -c "grep -E \"^(MemTotal|MemAvailable|SwapTotal|SwapFree):\" /proc/meminfo" 2>/dev/null >> "$REPORT" || true
adb_cmd shell df -h /data 2>/dev/null | tr -d "\r" >> "$REPORT" || true
section "Android-reported battery"
adb_cmd shell dumpsys battery 2>/dev/null | tr -d "\r" | grep -E "AC powered|USB powered|Wireless powered|status:|health:|present:|level:|voltage:|temperature:|technology:" >> "$REPORT" || true
section "Thermal service summary"
adb_cmd shell dumpsys thermalservice 2>/dev/null | tr -d "\r" | grep -Ei "temperature|mValue|mType|mName|mStatus|status=" | head -n 50 >> "$REPORT" || true
section "Termux package presence"
for pkg in com.termux com.termux.api com.termux.boot; do if adb_cmd shell pm path "$pkg" >/dev/null 2>&1; then echo "$pkg=present" >> "$REPORT"; else echo "$pkg=not_visible_to_package_manager" >> "$REPORT"; fi; done
section "Android boot count if exposed"
adb_cmd shell settings get global boot_count 2>/dev/null | tr -d "\r" | sed "s/^/boot_count=/" >> "$REPORT" || true
echo "Audit complete: $REPORT"
echo "No device-side files or settings were changed. Review before sharing."
