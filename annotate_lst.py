#!/usr/bin/env python3
"""
annotate_lst.py

Takes an objdump -S disassembly listing (.lst) and an `nm` symbol dump
(addresses.txt), and annotates every `.word 0xXXXXXXXX` literal-pool
line in the .lst file with the symbol name that address corresponds to
(if any), so you can tell at a glance what global/static variable or
function a given pc-relative load is actually pulling in.

Usage:
    python3 annotate_lst.py addresses.txt input.lst output.lst

Each .word line such as:
    80003c4:	24000434 	.word	0x24000434
becomes:
    80003c4:	24000434 	.word	0x24000434	// -> params (24000434 B)

Notes on the addresses.txt (nm) format:
    <8-hex-digit-address> <type-char> <symbol-name>
Type chars follow standard `nm` conventions (T/t = text, D/d = data,
B/b = bss, R/r = rodata, W/w = weak, A = absolute, etc). Lowercase
means local/static symbol, uppercase means global symbol.

Symbols named "$d" / "$t" (ARM mapping symbols denoting data/thumb
code regions) are skipped since they aren't meaningful names.
"""

import sys
import re


def load_symbols(nm_path):
    """Parse the nm output into {address_int: [(name, type_char), ...]}."""
    symbols = {}
    with open(nm_path, "r") as f:
        for line in f:
            line = line.strip()
            if not line:
                continue
            parts = line.split()
            if len(parts) != 3:
                continue
            addr_str, type_char, name = parts
            # Skip ARM mapping symbols ($d, $t, $a) - not real names
            if name in ("$d", "$t", "$a"):
                continue
            try:
                addr = int(addr_str, 16)
            except ValueError:
                continue
            symbols.setdefault(addr, []).append((name, type_char))
    return symbols


def best_match(symbols, addr):
    """Return a descriptive string for addr, or None if no symbol found."""
    entries = symbols.get(addr)
    if not entries:
        return None
    # Prefer uppercase (global) types over lowercase (local) if multiple
    entries_sorted = sorted(entries, key=lambda e: e[1].islower())
    names = ", ".join(f"{n} ({t})" for n, t in entries_sorted)
    return names


# Matches lines like:
#  80003c4:	24000434 	.word	0x24000434
WORD_LINE_RE = re.compile(
    r'^(?P<prefix>\s*[0-9a-fA-F]+:\s+[0-9a-fA-F]+\s+\.word\s+0x)(?P<addr>[0-9a-fA-F]+)(?P<rest>.*)$'
)


def annotate(lst_path, symbols, out_path):
    annotated_count = 0
    total_word_lines = 0

    with open(lst_path, "r", newline="") as f:
        lines = f.readlines()

    out_lines = []
    for line in lines:
        # Preserve original line ending style (objdump output uses \r\n)
        stripped = line.rstrip("\r\n")
        ending = line[len(stripped):]

        m = WORD_LINE_RE.match(stripped)
        if m:
            total_word_lines += 1
            addr_hex = m.group("addr")
            addr = int(addr_hex, 16)
            match = best_match(symbols, addr)
            if match and "// ->" not in stripped:
                annotated_count += 1
                stripped = f"{stripped}\t// -> {match}"

        out_lines.append(stripped + ending)

    with open(out_path, "w", newline="") as f:
        f.writelines(out_lines)

    return annotated_count, total_word_lines


def main():
    if len(sys.argv) != 4:
        print(f"Usage: {sys.argv[0]} addresses.txt input.lst output.lst", file=sys.stderr)
        sys.exit(1)

    addresses_path, lst_path, out_path = sys.argv[1:4]

    symbols = load_symbols(addresses_path)
    annotated_count, total_word_lines = annotate(lst_path, symbols, out_path)

    print(f"Loaded {len(symbols)} unique addresses from {addresses_path}")
    print(f"Found {total_word_lines} .word literal-pool lines in {lst_path}")
    print(f"Annotated {annotated_count} of them with symbol names")
    print(f"Wrote result to {out_path}")


if __name__ == "__main__":
    main()
