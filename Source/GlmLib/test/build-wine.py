#!/usr/bin/env python3
"""glmdump.exe for Windows with the build.py toolchain (clang as Visual C++ 7, the retail options), linked against
the standalone Golem of a build.py output folder (GlmLibSA.dll, GlmLibSA.lib), into that folder:

    python3 tools/msvcabi/build.py --retail --out <out> GlmLibSA
    python3 Source/GlmLib/test/build-wine.py <out>
    WINEPREFIX=<a prefix of its own> wine <out>/glmdump.exe <game>/System > wine.txt

glmdump.cpp says what it prints; the native build of the same program is CMakeLists.txt beside this file."""
import os, subprocess, sys

HERE = os.path.dirname(os.path.abspath(__file__))
REPO = os.path.normpath(os.path.join(HERE, '..', '..', '..'))
sys.path.insert(0, os.path.join(REPO, 'tools', 'msvcabi'))
import build  # noqa: E402


class Options:
    def __init__(self, out):
        self.out, self.jobs, self.retail, self.llvm = out, 2, True, None


def main():
    if len(sys.argv) != 2:
        sys.exit(__doc__)
    out = os.path.abspath(sys.argv[1])
    lib = os.path.join(out, 'GlmLibSA.lib')
    if not os.path.exists(lib):
        sys.exit(f'build-wine.py: no {lib} (build GlmLibSA there first)')
    b = build.Build(Options(out))
    spec = build.PACKAGES['GlmLibSA']
    obj = os.path.join(out, 'obj', 'glmdump.cpp.obj')
    os.makedirs(os.path.dirname(obj), exist_ok=True)
    cmd = [b.cxx] + b.common + b.cxxflags + ['-I' + build.S(i) for i in spec['inc']]
    cmd += ['-DGLM_HYBRID=0', '-D_CONSOLE', '-c', os.path.join(HERE, 'glmdump.cpp'), '-o', obj]
    subprocess.check_call(cmd)
    exe = os.path.join(out, 'glmdump.exe')
    libs = [b.static('msvcrt0exe')] + b.import_libs() + [lib]
    libs += [os.path.join(b.wlib, f'lib{l}.a') for l in ('msvcrt', 'kernel32', 'ntdll')]
    subprocess.check_call([b.link, '/nologo', '/machine:x86', '/out:' + exe, '/subsystem:console', '/entry:mainCRTStartup',
                           '/nodefaultlib', '/safeseh:no', obj] + libs)
    print(f'{exe}: {os.path.getsize(exe)} bytes')


if __name__ == '__main__':
    main()
