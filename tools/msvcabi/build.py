#!/usr/bin/env python3
"""The Visual C++ ABI build: the game's DLLs as Visual C++ 7 made them, built with clang.

Each package is its own DLL again (Core.dll, Engine.dll, ...), UNICODE, 4-byte packing, the Microsoft C++ ABI
and the exported names of the original binaries, so a DLL built here can stand in for the shipped one and the
shipped ones (the libraries that exist only as binaries) can load beside it.

  build.py [--llvm <bin dir>] [--out <dir>] [--jobs N] [package ...]

Needs: an LLVM with the x86 target (clang, clang++, lld, llvm-ar) in --llvm, $U2_LLVM_BIN or PATH; wine's
development files (the Windows and C runtime headers and the i386 import libraries; Ubuntu: libwine-dev).
$U2_WINE_INCLUDE and $U2_WINE_LIB override where those are looked for. No Visual C++, no Windows SDK.

Output: <out>/<Package>.dll and .lib (default out: build-msvcabi). tools/msvcabi/exports.py compares a DLL's
exports with the original's.
"""
import argparse, concurrent.futures, glob, os, shutil, subprocess, sys

REPO = os.path.abspath(os.path.join(os.path.dirname(__file__), '..', '..'))
S = lambda *p: os.path.join(REPO, *p)

# name: sources (globs under the repo), includes, defines, the packages it imports from, system import libraries,
# static libraries of this build, image base (the original project's).
PACKAGES = {
    'Core': dict(
        src=['Source/Core/Src/*.cpp', 'Source/Core/Loki/SmallObj.cpp'],
        exclude=['UnUnix.cpp', 'UnGnuG.cpp', 'UnPSX2.cpp', 'UnGCN.cpp', 'UnNGC.cpp'],
        inc=['Source/Core/Inc', 'Source/Core/Src', 'Thirdparty/Vorbis/ogg/include', 'Thirdparty/Vorbis/vorbis/include'],
        deps=[], syslibs=['winmm', 'shell32', 'ole32', 'advapi32', 'user32'], static=['vorbis'], base='0x10100000'),
}
STATIC = {
    'vorbis': dict(src=['Thirdparty/Vorbis/ogg/src/*.c', 'Thirdparty/Vorbis/vorbis/lib/*.c'],
                   exclude=['barkmel.c', 'psytune.c', 'tone.c', 'vorbisenc.c', 'misc.c'],
                   inc=['Thirdparty/Vorbis/ogg/include', 'Thirdparty/Vorbis/vorbis/include', 'Thirdparty/Vorbis/vorbis/lib']),
    'msvcrt0': dict(src=['Source/MsvcRt/Src/DllCrt.c'], exclude=[], inc=[]),
}


def find_tool(name, llvm):
    p = os.path.join(llvm, name) if llvm else shutil.which(name)
    if not p or not os.path.exists(p):
        sys.exit(f'build.py: no {name} (give --llvm <bin dir> or set U2_LLVM_BIN)')
    return p


class Build:
    def __init__(self, o):
        self.out = os.path.abspath(o.out)
        self.jobs = o.jobs
        llvm = o.llvm or os.environ.get('U2_LLVM_BIN')
        self.cc, self.cxx = find_tool('clang', llvm), find_tool('clang++', llvm)
        self.ar = find_tool('llvm-ar', llvm)
        # lld is one program that links COFF when it is called lld-link.
        lld = find_tool('lld', llvm)
        os.makedirs(os.path.join(self.out, 'tools'), exist_ok=True)
        self.link = os.path.join(self.out, 'tools', 'lld-link')
        if os.path.realpath(self.link) != os.path.realpath(lld):
            if os.path.lexists(self.link):
                os.remove(self.link)
            os.symlink(lld, self.link)
        res = subprocess.check_output([self.cc, '-print-resource-dir'], text=True).strip()
        winc = os.environ.get('U2_WINE_INCLUDE', '/usr/include/wine/wine')
        self.wlib = os.environ.get('U2_WINE_LIB', '/usr/lib/x86_64-linux-gnu/wine/i386-windows')
        for d in (os.path.join(winc, 'windows'), self.wlib):
            if not os.path.isdir(d):
                sys.exit(f'build.py: {d} not found (wine development files; U2_WINE_INCLUDE / U2_WINE_LIB)')
        self.common = [
            '--target=i686-pc-windows-msvc', '-fms-extensions', '-fms-compatibility', '-fms-compatibility-version=13.00',
            '-fpack-struct=4',                       # /Zp4
            '-fno-strict-aliasing', '-O2', '-w',
            # A destructor's last writes stay: the engine reads members of objects it has already destroyed
            # (an array's count after ~FArray, at the exit purge).
            '-fno-lifetime-dse',
            '-nostdinc', '-isystem', os.path.join(res, 'include'),
            '-isystem', os.path.join(winc, 'msvcrt'), '-isystem', os.path.join(winc, 'windows'),
            '-D_MSVCR_VER=0',                        # msvcrt.dll, not the universal C runtime
            '-DWINE_UNICODE_NATIVE',                 # wine's WCHAR is wchar_t
            '-D_WINDOWS', '-DNDEBUG', '-DUNICODE', '-D_UNICODE', '-DWIN32', '-D_X86_',
            '-D_WIN32_IE=0x0400', '-D_WIN32_WINDOWS=0x0410', '-D_WIN32_WINNT=0x0500',
        ]
        self.cxxflags = [
            '-std=gnu++14', '-Xclang', '-fno-wchar',  # wchar_t is unsigned short (no /Zc:wchar_t), Source/MsvcRt/Inc/Vc7.h
            '-fdelayed-template-parsing', '-fexceptions', '-fcxx-exceptions', '-fno-sized-deallocation',
            '-include', S('Source/MsvcRt/Inc/Vc7.h'),
        ]

    def sources(self, spec):
        files = []
        for g in spec['src']:
            files += sorted(glob.glob(S(g)))
        return [f for f in files if os.path.basename(f) not in spec['exclude']]

    def stale(self, obj, src):
        dep = obj + '.d'
        if not os.path.exists(obj) or not os.path.exists(dep):
            return True
        t = os.path.getmtime(obj)
        names = open(dep, errors='replace').read().replace('\\\n', ' ').split()[1:]
        return any((not os.path.exists(n)) or os.path.getmtime(n) > t for n in names + [__file__])

    def compile(self, name, spec, defines):
        objdir = os.path.join(self.out, 'obj', name)
        os.makedirs(objdir, exist_ok=True)
        jobs, objs = [], []
        for src in self.sources(spec):
            obj = os.path.join(objdir, os.path.basename(src) + '.obj')
            objs.append(obj)
            if not self.stale(obj, src):
                continue
            cxx = src.endswith('.cpp')
            cmd = [self.cxx if cxx else self.cc] + self.common + (self.cxxflags if cxx else [])
            cmd += ['-I' + S(i) for i in spec['inc']] + ['-D' + d for d in defines]
            cmd += ['-MD', '-MF', obj + '.d', '-c', src, '-o', obj]
            jobs.append((src, cmd))
        failed = []
        def run(job):
            r = subprocess.run(job[1], capture_output=True, text=True)
            if r.returncode:
                failed.append(job[0])
                sys.stderr.write(r.stderr)
        with concurrent.futures.ThreadPoolExecutor(self.jobs) as ex:
            list(ex.map(run, jobs))
        if failed:
            sys.exit(f'build.py: {name}: {len(failed)} of {len(jobs)} files failed')
        return objs, len(jobs)

    def static(self, name):
        lib = os.path.join(self.out, name + '.lib')
        objs, n = self.compile(name, STATIC[name], [])
        if n or not os.path.exists(lib):
            if os.path.exists(lib):
                os.remove(lib)
            subprocess.check_call([self.ar, 'rcs', lib] + objs)
        return lib

    def cxx_runtime(self):
        lib = os.path.join(self.out, 'msvcrt-cxx.lib')
        d = S('Source/MsvcRt/msvcrt-cxx.def')
        if not os.path.exists(lib) or os.path.getmtime(lib) < os.path.getmtime(d):
            subprocess.check_call([self.link, '/lib', '/nologo', '/machine:x86', '/def:' + d, '/out:' + lib])
        return lib

    def package(self, name):
        spec = PACKAGES[name]
        defines = [f'{name.upper()}_API=__declspec(dllexport)'] + [f'{d.upper()}_API=__declspec(dllimport)' for d in spec['deps']]
        objs, n = self.compile(name, spec, defines)
        dll = os.path.join(self.out, name + '.dll')
        libs = [self.static(s) for s in spec['static']] + [self.static('msvcrt0'), self.cxx_runtime()]
        libs += [os.path.join(self.out, d + '.lib') for d in spec['deps']]
        libs += [os.path.join(self.wlib, f'lib{l}.a') for l in spec['syslibs'] + ['msvcrt', 'kernel32', 'ntdll']]
        if n or not os.path.exists(dll) or any(os.path.getmtime(l) > os.path.getmtime(dll) for l in libs):
            cmd = [self.link, '/dll', '/nologo', '/machine:x86', '/entry:_DllMainCRTStartup@12', '/base:' + spec['base'],
                   '/out:' + dll, '/implib:' + os.path.join(self.out, name + '.lib'), '/opt:ref',
                   '/safeseh:no', '/map:' + os.path.join(self.out, name + '.map')]    # (no SEH table: the import libraries are GNU-made, and Visual C++ 7 wrote none either)
            cmd += objs + libs
            r = subprocess.run(cmd, capture_output=True, text=True)
            if r.returncode:
                sys.stderr.write(r.stderr[-6000:])
                sys.exit(f'build.py: {name}.dll did not link')
        print(f'{name}.dll: {n} files compiled, {os.path.getsize(dll)} bytes')


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument('--llvm'); ap.add_argument('--out', default=S('build-msvcabi'))
    ap.add_argument('--jobs', type=int, default=os.cpu_count())
    ap.add_argument('packages', nargs='*')
    o = ap.parse_args()
    b = Build(o)
    for name in o.packages or list(PACKAGES):
        b.package(name)


if __name__ == '__main__':
    main()
