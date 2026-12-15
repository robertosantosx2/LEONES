#!/usr/bin/env bash
set -Eeuo pipefail

KERNEL_DIR="${KERNEL_DIR:-kernel}"
RAPHAEL_FRAGMENT="${RAPHAEL_FRAGMENT:-$KERNEL_DIR/arch/arm64/configs/sm8150-xiaomi-raphael.config}"
PACKAGER_FRAGMENT="${PACKAGER_FRAGMENT:-/tmp/kernel-deb-raphael.config}"
OUT="${OUT:-artifacts/raphael-config-audit}"
mkdir -p "$OUT"

test -f "$RAPHAEL_FRAGMENT"
test -f "$PACKAGER_FRAGMENT"

make -C "$KERNEL_DIR" ARCH=arm64 defconfig
cp "$KERNEL_DIR/.config" "$OUT/defconfig.config"
"$KERNEL_DIR/scripts/kconfig/merge_config.sh" -m "$KERNEL_DIR/.config" "$RAPHAEL_FRAGMENT"
make -C "$KERNEL_DIR" ARCH=arm64 olddefconfig
cp "$KERNEL_DIR/.config" "$OUT/raphael-final.config"
"$KERNEL_DIR/scripts/diffconfig" "$OUT/defconfig.config" "$OUT/raphael-final.config" > "$OUT/raphael.diffconfig"

python3 - "$RAPHAEL_FRAGMENT" "$PACKAGER_FRAGMENT" "$OUT/fragment-conflicts.tsv" <<'PY'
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

def config_value(symbol):
    p = Path(sys.argv[1]).parents[2] / ".config"
    for line in p.read_text().splitlines():
        if line.startswith(f"CONFIG_{symbol}="):
            return line.split("=",1)[1]
        if line == f"# CONFIG_{symbol} is not set":
            return "n"
    return "unset"

required = {
    "DRM_PANEL_SAMSUNG_EA8076": "y",
    "SND_SOC_TFA9874": "m",
    "TOUCHSCREEN_GOODIX_GTX8": "m",
}
config = Path(sys.argv[1]).parents[2] / ".config"
actual = {}
for symbol in required:
    actual[symbol] = "unset"
    for line in config.read_text().splitlines():
        if line.startswith(f"CONFIG_{symbol}="):
            actual[symbol] = line.split("=",1)[1]
        elif line == f"# CONFIG_{symbol} is not set":
            actual[symbol] = "n"
    if actual[symbol] != required[symbol]:
        raise SystemExit(f"required config mismatch: {symbol} expected {required[symbol]} got {actual[symbol]}")
print("RAPHAEL_REQUIRED_SYMBOLS=PASS")
PY
