#!/usr/bin/env python3
"""Fail the build if the firmware image would overlap the file-system area.

Usage: check_flash_size.py <firmware.elf> <flash_size_bytes> <fs_size_bytes> <icon_size_bytes> <objcopy>
"""
import os
import re
import subprocess
import sys
import tempfile


def main() -> int:
    elf, flash_expr, fs_size, icon_size, objcopy = sys.argv[1], sys.argv[2], int(sys.argv[3]), int(sys.argv[4]), sys.argv[5]
    # The SDK defines the flash size as an expression such as "(2 * 1024 * 1024)".
    if not re.fullmatch(r"[0-9*() ]+", flash_expr):
        print(f"unexpected flash size: {flash_expr!r}", file=sys.stderr)
        return 1
    flash_size = int(eval(flash_expr))  # only digits, '*', '(' and ')' reach this point
    with tempfile.TemporaryDirectory() as tmp:
        out = os.path.join(tmp, "fw.bin")
        subprocess.run([objcopy, "-O", "binary", elf, out], check=True)
        size = os.path.getsize(out)
    limit = flash_size - fs_size - icon_size
    print(f"firmware image: {size} bytes, limit {limit} bytes ({100 * size // limit}% used)")
    if size > limit:
        print("ERROR: the firmware overlaps the icon or littlefs area (SPEC.md 6.1)", file=sys.stderr)
        return 1
    return 0


if __name__ == "__main__":
    sys.exit(main())
