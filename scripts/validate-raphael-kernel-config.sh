#!/usr/bin/env bash
set -Eeuo pipefail

ROOT_DIR="$(pwd)"
KERNEL_DIR="$(cd "${KERNEL_DIR:-kernel}" && pwd)"
RAPHAEL_FRAGMENT="${RAPHAEL_FRAGMENT:-$KERNEL_DIR/arch/arm64/configs/sm8150-xiaomi-raphael.config}"
PACKAGER_FRAGMENT="${PACKAGER_FRAGMENT:-/tmp/kernel-deb-raphael.config}"
OUT="${OUT:-$ROOT_DIR/artifacts/raphael-config-audit}"
case "$OUT" in /*) ;; *) OUT="$ROOT_DIR/$OUT" ;; esac
mkdir -p "$OUT"

test -f "$RAPHAEL_FRAGMENT"
test -f "$PACKAGER_FRAGMENT"

make -C "$KERNEL_DIR" ARCH=arm64 defconfig
cp "$KERNEL_DIR/.config" "$OUT/defconfig.config"
(
    cd "$KERNEL_DIR"
    scripts/kconfig/merge_config.sh -m .config "$RAPHAEL_FRAGMENT"
    make ARCH=arm64 olddefconfig
)
cp "$KERNEL_DIR/.config" "$OUT/raphael-final.config"
"$KERNEL_DIR/scripts/diffconfig" "$OUT/defconfig.config" "$OUT/raphael-final.config" > "$OUT/raphael.diffconfig"

python3 - "$RAPHAEL_FRAGMENT" "$PACKAGER_FRAGMENT" "$OUT/fragment-conflicts.tsv" "$KERNEL_DIR/.config" "$OUT/config-dependencies.txt" <<'PY'
import re, sys
from pathlib import Path

def parse(path):
    values = {}
    for line in Path(path).read_text().splitlines():
        m = re.match(r"\s*CONFIG_([A-Z0-9_]+)=(.*)$", line)
        if m:
            values[m.group(1)] = m.group(2).strip()
            continue
        m = re.match(r"\s*#\s+CONFIG_([A-Z0-9_]+) is not set\s*$", line)
        if m:
            values[m.group(1)] = "n"
    return values

board, packaged = map(parse, sys.argv[1:3])
out = Path(sys.argv[3])
conflicts = [(k, board[k], packaged[k]) for k in sorted(board.keys() & packaged.keys()) if board[k] != packaged[k]]
out.write_text("symbol\traphael_source_fragment\tpackager_fragment\n" + "".join(f"{k}\t{a}\t{b}\n" for k,a,b in conflicts))
print(f"RAPHAEL_FRAGMENT_SYMBOLS={len(board)}")
print(f"PACKAGER_FRAGMENT_SYMBOLS={len(packaged)}")
print(f"CONFLICTING_SYMBOLS={len(conflicts)}")
for k,a,b in conflicts:
    print(f"CONFIG_CONFLICT {k}: Raphael={a} packager={b}")

config = parse(sys.argv[4])
dependency_symbols = [
    "ARCH_QCOM", "OF", "DRM", "DRM_MSM", "DRM_MSM_DPU",
    "DRM_MSM_KMS", "DRM_MSM_DSI", "DRM_MIPI_DSI",
    "DRM_PANEL", "BACKLIGHT_CLASS_DEVICE",
    "DRM_PANEL_SAMSUNG_EA8076",
]
report = Path(sys.argv[5])
report.write_text("symbol\tfinal_value\n" + "".join(
    f"{symbol}\t{config.get(symbol, 'unset')}\n" for symbol in dependency_symbols
))
for symbol in dependency_symbols:
    print(f"CONFIG_STATE {symbol}={config.get(symbol, 'unset')}")

required = {
    "DRM_PANEL_SAMSUNG_EA8076": "y",
    "SND_SOC_TFA9874": "m",
    "TOUCHSCREEN_GOODIX_GTX8": "m",
}
mismatches = []
for symbol, expected in required.items():
    actual = config.get(symbol, "unset")
    print(f"CONFIG_REQUIRED {symbol}: expected={expected} actual={actual}")
    if actual != expected:
        mismatches.append((symbol, expected, actual))

if mismatches:
    for symbol, expected, actual in mismatches:
        print(f"CONFIG_MISMATCH {symbol}: expected {expected}, got {actual}")
    raise SystemExit(1)

print("RAPHAEL_REQUIRED_SYMBOLS=PASS")
PY
