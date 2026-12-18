#!/usr/bin/env python3
"""Generate exact 1024/1025-displacement ASMBIN fixtures for the native CLI."""
import sys
from pathlib import Path

from test_asmbin_validate import make_bpe_probe_fixture


def main():
    if len(sys.argv) != 2:
        raise SystemExit(f"usage: {sys.argv[0]} OUTPUT_DIR")
    output = Path(sys.argv[1])
    output.mkdir(parents=True, exist_ok=True)
    (output / "bpe_1024_displaced.asmbin").write_bytes(
        make_bpe_probe_fixture(1025)
    )
    (output / "bpe_1025_displaced.asmbin").write_bytes(
        make_bpe_probe_fixture(1026)
    )


if __name__ == "__main__":
    main()
