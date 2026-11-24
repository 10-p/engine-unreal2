#!/usr/bin/env python3
"""Lists the classes whose first data member GCC placed inside the unused tail bytes of the base class
(offset < sizeof(base)). MSVC and the script linker never do that, so for a class mirrored in script the
member must carry GCC_PACK(4) to start on the next 4-byte boundary.

    tail-padding.py <binary-or-object>...

Reads DWARF through llvm-dwarfdump: $LLVM_DWARFDUMP, else the one on PATH.
"""
import os
import re
import subprocess
import sys

import shutil
DD = os.environ.get("LLVM_DWARFDUMP") or shutil.which("llvm-dwarfdump") or sys.exit(
    "tail-padding.py: no llvm-dwarfdump on PATH: set LLVM_DWARFDUMP")
TAG = re.compile(r'^(0x[0-9a-f]+):(\s*)(DW_TAG_\w+|NULL)')
ATTR = re.compile(r'^\s+(DW_AT_\w+)\s+\((.*)\)\s*$')

found = {}
for obj in sys.argv[1:]:
    p = subprocess.Popen([DD, "--debug-info", obj], stdout=subprocess.PIPE, text=True, errors="replace")
    types = {}      # offset -> dict(name,size,members[(name,off)],bases[(ref,off)])
    stack = []      # (depth, die)
    cur = None
    for line in p.stdout:
        m = TAG.match(line)
        if m:
            off, depth, tag = int(m.group(1), 16), len(m.group(2)), m.group(3)
            while stack and stack[-1][0] >= depth:
                stack.pop()
            cur = {"tag": tag, "off": off, "name": None, "size": None, "loc": None, "type": None,
                   "members": [], "bases": [], "decl": False, "static": False}
            if tag in ("DW_TAG_structure_type", "DW_TAG_class_type"):
                types[off] = cur
            parent = stack[-1][1] if stack else None
            if parent and parent["tag"] in ("DW_TAG_structure_type", "DW_TAG_class_type"):
                if tag == "DW_TAG_member":
                    parent["members"].append(cur)
                elif tag == "DW_TAG_inheritance":
                    parent["bases"].append(cur)
            stack.append((depth, cur))
            continue
        if cur is None:
            continue
        a = ATTR.match(line)
        if not a:
            continue
        k, v = a.group(1), a.group(2)
        if k == "DW_AT_name":
            cur["name"] = v.strip('"')
        elif k == "DW_AT_byte_size":
            cur["size"] = int(v, 0)
        elif k == "DW_AT_data_member_location":
            try:
                cur["loc"] = int(v, 0)
            except ValueError:
                pass
        elif k == "DW_AT_type":
            cur["type"] = int(v.split()[0], 16)
        elif k == "DW_AT_declaration":
            cur["decl"] = True
        elif k == "DW_AT_external":
            cur["static"] = True
    p.wait()
    for t in types.values():
        if t["decl"] or not t["bases"] or not t["name"]:
            continue
        data = [m for m in t["members"] if m["loc"] is not None and not m["static"]]
        if not data:
            continue
        first = min(data, key=lambda m: m["loc"])
        end = 0
        base_name = None
        for b in t["bases"]:
            bt = types.get(b["type"])
            if bt and bt["size"] is not None and b["loc"] is not None:
                if b["loc"] + bt["size"] > end:
                    end = b["loc"] + bt["size"]
                    base_name = bt["name"]
        if first["loc"] < end:
            found[t["name"]] = (base_name, end, first["name"], first["loc"])

for name in sorted(found):
    base, end, member, loc = found[name]
    print(f"{name}: {member} at {loc}, inside {base} (ends at {end})")
print(f"{len(found)} classes")
