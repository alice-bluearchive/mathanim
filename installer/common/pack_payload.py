#!/usr/bin/env python3
"""Pack a prepared mathanim MinGW-w64 SDK staging directory into one blob.

Blob format (all integers little-endian):
    magic   : 8 bytes  b"MATHANIM"
    count   : uint32   number of files
    entries : count times
        path_len : uint16   UTF-8 byte length of the relative path
        path     : bytes    e.g. "include/mathanim/vec.hpp" (POSIX '/')
        data_len : uint32   file size in bytes
        data     : bytes    file contents

Used by both the native Windows setup.exe and the self-extracting Linux /
Termux installer so they share the exact same payload.

Usage:
    python3 installer/common/pack_payload.py --payload DIR --out payload.bin
"""

import argparse
import os
import struct
import sys

MAGIC = b"MATHANIM"
TOP_DIRS = ("include", "lib", "bin")


def collect_files(root):
    files = []
    for top in TOP_DIRS:
        base = os.path.join(root, top)
        if not os.path.isdir(base):
            continue
        for dirpath, dirnames, filenames in os.walk(base):
            dirnames.sort()
            for name in sorted(filenames):
                full = os.path.join(dirpath, name)
                if not os.path.isfile(full):
                    continue
                rel = os.path.relpath(full, root).replace(os.sep, "/")
                if rel.startswith("../") or "/../" in rel or rel.startswith("/"):
                    raise SystemExit(f"refusing suspicious path: {rel}")
                files.append((rel, full))
    files.sort(key=lambda item: item[0])
    return files


def main():
    ap = argparse.ArgumentParser(description=__doc__)
    ap.add_argument("--payload", required=True, help="staging dir containing include/, lib/, bin/")
    ap.add_argument("--out", required=True, help="output blob path")
    args = ap.parse_args()

    files = collect_files(args.payload)
    if not files:
        print(f"error: no files under include/lib/bin in {args.payload}", file=sys.stderr)
        return 1

    total = 0
    with open(args.out, "wb") as out:
        out.write(MAGIC)
        out.write(struct.pack("<I", len(files)))
        for rel, full in files:
            rel_b = rel.encode("utf-8")
            if len(rel_b) > 0xFFFF:
                raise SystemExit(f"path too long: {rel}")
            with open(full, "rb") as fh:
                data = fh.read()
            out.write(struct.pack("<H", len(rel_b)))
            out.write(rel_b)
            out.write(struct.pack("<I", len(data)))
            out.write(data)
            total += len(data)

    print(f"Packed {len(files)} files, {total} payload bytes -> {args.out}")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
