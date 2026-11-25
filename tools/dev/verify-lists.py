#!/usr/bin/env python3
"""Writes the member lists `ucc-bin verifyclasses` checks for the classes of generated class headers.

    verify-lists.py <out.h> <Classes.h>...

The retail game's exporter (tools/msvcabi/retail-dump.sh) writes no VERIFY_CLASS lists into the headers, so this
reads the class declarations the headers make (`class <API> <Name> : public <Base> { ... DECLARE_...CLASS(...)`)
and writes, per class, VERIFY_RETAIL_SIZE(<Class>), then VERIFY_RETAIL_OFFSET(<Class>,<Member>) for every data
member and VERIFY_RETAIL_BOOL(<Class>,<Member>) for every bitfield (Source/UCC/Src/UCCNative.h defines them).
Members inside an #if of the class body are left out. Only A- and U-classes (UObject's); structs are DWARF's
(tools/dev/layout-check.py).
"""
import re
import sys

CLASS = re.compile(r'^class\s+(?:\w+_API\s+)?([AU]\w+)\s*:\s*public\s+\w+\s*$')
DECLARE = re.compile(r'^\s*DECLARE_(?:ABSTRACT_)?CLASS\s*\(\s*(\w+)')
BITFIELD = re.compile(r'^\s+BITFIELD\s+(\w+)\s*:\s*1\b')
MEMBER = re.compile(r'^\s+(?:class\s+)?[A-Za-z_][\w:<>,\s\*]*?[\s\*&](\w+)\s*(\[[^\]]+\])?\s*;\s*(?://.*)?$')


def classes(path):
    out = []
    lines = open(path, errors='replace').read().replace('\r', '').split('\n')
    i = 0
    while i < len(lines):
        m = CLASS.match(lines[i])
        if not m:
            i += 1
            continue
        name, members, depth, braces = m.group(1), [], 0, 0
        i += 1
        while i < len(lines):
            line = re.sub(r'\s*GCC_PACK\(\d+\)', '', lines[i])
            d = DECLARE.match(line)
            if d:
                if d.group(1) == name:
                    out.append((name, members))
                break
            s = line.strip()
            body = braces == 1      # (members sit in the class body itself, not in an event function's)
            braces += line.count('{') - line.count('}')
            if s.startswith('#if'):
                depth += 1
            elif s.startswith('#endif'):
                depth -= 1
            elif body and depth == 0 and not s.startswith('#') and '(' not in s and '{' not in s:
                b = BITFIELD.match(line)
                if b:
                    members.append(('BOOL', b.group(1)))
                else:
                    mm = MEMBER.match(line)
                    if mm and not s.startswith(('public', 'private', 'protected', 'typedef', 'enum', 'friend', 'static')):
                        members.append(('OFFSET', mm.group(1)))
            i += 1
        i += 1
    return out


def main():
    if len(sys.argv) < 3:
        sys.exit(__doc__)
    text = ['// Written by tools/dev/verify-lists.py from the generated class headers: do not edit.']
    n = 0
    for header in sys.argv[2:]:
        text.append(f'// {header.split("/Source/")[-1]}')
        for name, members in classes(header):
            text.append(f'VERIFY_RETAIL_SIZE({name})')
            for kind, member in members:
                text.append(f'VERIFY_RETAIL_{kind}({name},{member})')
            n += 1
    new = '\n'.join(text) + '\n'
    try:
        old = open(sys.argv[1]).read()
    except OSError:
        old = None
    if new != old:
        open(sys.argv[1], 'w').write(new)
    print(f'verify-lists.py: {n} classes -> {sys.argv[1]}')


if __name__ == '__main__':
    main()
