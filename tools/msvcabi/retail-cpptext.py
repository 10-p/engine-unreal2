#!/usr/bin/env python3
"""Gives the retail class headers the C++ part of the classes that had their own include file in the retail
source, which we do not have.

The retail exporter adds '#include "UShader.h"' to a native class when ..\\<Package>\\Inc\\UShader.h exists: the
hand-written C++ declarations of the class (its virtual functions above all). Later source (XMP) moved many of
these into "cpptext" blocks of the scripts. For every native class of a retail header (written by
retail-dump.sh) that got no #include, this tool writes Source/<Package>/Inc/Retail/<CppName>.h from the cpptext
block of the XMP script of the same class, when there is one. It never overwrites a file: once written, the
file is ours to correct against the retail game (virtual functions in the retail DLL's order).

  retail-cpptext.py <Source dir> <Package> [<Package>...]

Run retail-dump.sh headers again afterwards: the exporter then finds the files and includes them.
"""
import os, re, sys


def main():
    if len(sys.argv) < 3:
        sys.exit(__doc__)
    source = sys.argv[1]
    for package in sys.argv[2:]:
        header = os.path.join(source, package, 'Inc', 'Retail', package + 'Classes.h')
        text = open(header, encoding='latin-1').read()
        made = []
        for m in re.finditer(r'^class \w+_API (\w+) : public \w+\r?\n\{(.*?)^\};', text, re.M | re.S):
            cpp, body = m.group(1), m.group(2)
            if '#include' in body:
                continue
            script = os.path.join(source, package, 'Classes', cpp[1:] + '.uc')
            out = os.path.join(source, package, 'Inc', 'Retail', cpp + '.h')
            if not os.path.exists(script) or os.path.exists(out):
                continue
            uc = open(script, encoding='latin-1').read()
            c = re.search(r'^cpptext\s*\{\r?\n(.*?)^\}', uc, re.M | re.S)
            if not c:
                continue
            open(out, 'w', encoding='latin-1').write(
                '/*=============================================================================\n'
                '\t%s.h: the C++ part of the retail game\'s %s.\n'
                '\tThe retail source kept it in a file of this name, which we do not have: this\n'
                '\tis the cpptext block of the XMP script (%s/Classes/%s.uc), to be\n'
                '\tcorrected against the retail DLLs where they differ.\n'
                '=============================================================================*/\n\n' % (cpp, cpp, package, cpp[1:])
                + c.group(1).replace('\r\n', '\n'))
            made.append(cpp)
        print('%s: %d class files written from XMP cpptext%s' % (package, len(made), ': ' + ' '.join(made) if made else ''))


if __name__ == '__main__':
    main()
