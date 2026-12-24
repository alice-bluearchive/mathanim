#!/usr/bin/env python3
"""Generate a WiX ComponentGroup fragment for the slim MinGW-w64 SDK payload."""
import argparse
import os
import uuid
from xml.sax.saxutils import escape

NAMESPACE = uuid.UUID("6c5d7f1e-2f2a-4a5e-9b8c-8e1a3d4b5c6d")


def comp_id(rel):
    return "Cmp_" + "".join(c if c.isalnum() else "_" for c in rel)


def file_id(rel):
    return "Fil_" + "".join(c if c.isalnum() else "_" for c in rel)


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--payload", required=True, help="staging root containing include/lib/bin")
    ap.add_argument("--out", required=True, help="output .wxs fragment")
    ap.add_argument("--source-prefix", default="", help="e.g. 'Z:' to turn /abs/path into Z:\\abs\\path")
    args = ap.parse_args()

    root = os.path.abspath(args.payload)
    files = []
    for sub in ("include", "lib", "bin"):
        base = os.path.join(root, sub)
        for dirpath, dirnames, filenames in os.walk(base):
            dirnames.sort()
            for name in sorted(filenames):
                full = os.path.join(dirpath, name)
                rel = os.path.relpath(full, root).replace(os.sep, "/")
                files.append((rel, full))

    def dir_for(rel):
        if rel.startswith("include/mathanim/math/"):
            return "DirMath"
        if rel.startswith("include/mathanim/"):
            return "DirMathanim"
        if rel.startswith("lib/"):
            return "DirLib"
        if rel.startswith("bin/"):
            return "DirBin"
        raise SystemExit("unexpected payload path: " + rel)

    def win_source(path):
        if args.source_prefix:
            p = path.replace("/", "\\")
            if not p.startswith("\\"):
                p = "\\" + p
            return args.source_prefix + p
        return path

    lines = [
        '<?xml version="1.0" encoding="utf-8"?>',
        '<Wix xmlns="http://wixtoolset.org/schemas/v4/wxs">',
        "  <Fragment>",
        '    <ComponentGroup Id="PayloadComponents">',
    ]
    for idx, (rel, full) in enumerate(files):
        guid = "{" + str(uuid.uuid5(NAMESPACE, "mathanim-mingw64-sdk/0.1.0/" + rel)).upper() + "}"
        name = os.path.basename(rel)
        lines += [
            f'      <Component Id="{comp_id(rel)}" Guid="{guid}" Directory="{dir_for(rel)}">',
            f'        <File Id="{file_id(rel)}" Source="{escape(win_source(full))}" Name="{escape(name)}" KeyPath="yes" />',
            "      </Component>",
        ]
    lines += [
        "    </ComponentGroup>",
        "  </Fragment>",
        "</Wix>",
        "",
    ]
    with open(args.out, "w", encoding="utf-8") as f:
        f.write("\n".join(lines))
    print(f"generated {args.out}: {len(files)} files")


if __name__ == "__main__":
    main()
