#!/usr/bin/env python3
"""gen.py: the Karma call trace's generated parts (Source/KarmaTrace/KarmaTraceGen.inc, KarmaTraceWrap.txt).

The trace logs every call the engine and Golem make into Karma (MathEngine's SDK), with its data, in two builds that
run the same game:

  - the stock DLLs under wine: our Unreal2.exe (Source/Launch) detours the boundary functions at their stock
    addresses in BOTH Engine.dll and GlmLib.dll (each links its own copy of Karma), jumping to the typed logger,
    which calls the original through a trampoline (the function's first instructions, relocated);
  - the native build (CMake U2_KARMA_TRACE): unreal2-bin is linked with -Wl,--wrap=<fn> for the same functions.

Both compile Source/KarmaTrace/KarmaTrace.cpp, which includes the file made here. What this script finds:

  1. the native boundary: the Karma symbols the game's packages reference (nm -u of the package archives of a native
     build, against the symbols libmetoolkit_decomp.a defines);
  2. the stock boundary: the direct calls from engine (or Golem) code into each DLL's Karma, read off the stock DLLs'
     disassembly (llvm-objdump), the targets named by analysis/karma/<Dll>.karma-names.txt (matched byte for byte
     against the SDK's libraries; one address with several names is code the linker folded) or, for the few the
     matcher left unnamed, by the port's comments (UNNAMED below). Only the call sites are read; Karma's own code is
     never read here, except each hooked function's first instructions (to relocate them into the trampoline);
  3. the prototypes, from the SDK headers (metoolkit/include of the recovered Karma; the stock build compiles the
     same declarations from Thirdparty/metoolkit/include, which differ only in their CVS keywords);
  4. what each parameter is (rules below): a handle (logged as a stable id in first-seen order, fresh at a Create),
     a float (exact, as %a), an int, a vector or matrix (its floats), an out-parameter (logged after the call), or
     a callback the engine hands to Karma (wrapped, and its calls logged with their data).

Usage (from engine-u2):
  python3 tools/test/karma-trace/gen.py --native-build build-native-sse
     [--retail ../retail/System] [--karma-names ../analysis/karma] [--sdk ../deps/metoolkit-karma-decomp/metoolkit/include]
  --report: print the boundary sets and the stock sites, write nothing.
"""

import argparse
import collections
import glob
import os
import re
import subprocess
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
REPO = os.path.normpath(os.path.join(HERE, '..', '..', '..'))
WORK = os.path.dirname(REPO) if os.path.basename(os.path.dirname(REPO)) else REPO

# Each stock DLL: preferred base, the address range of its Karma (the karma-names addresses lie there, apart from
# folded one-instruction functions elsewhere), and ranges of engine code that are themselves the toolkit's code
# (calls from there are Karma's own, not the engine's).
DLLS = {
    'Engine': dict(tag='E', base=0x10300000, karma=(0x10487650, 0x104db5d0),
                   # The engine's guarded copies of four toolkit functions and two byte-identical helpers
                   # (KarmaSupport.cpp): ConvertCollisionContact 0x10357fa0, createContactGroup 0x10358020,
                   # McdBatchIntersectBucket 0x10358110, McdBatchIntersectEach 0x103583e0, MstHandleCollisions
                   # 0x10358530, MstBridgeUpdateContacts 0x10358800 (to 0x103588f0, KActorActorPerContactCB).
                   toolkit=[(0x10357fa0, 0x103588f0)]),
    'GlmLib': dict(tag='G', base=0x10000000, karma=(0x101ca7a0, 0x10208bd0), toolkit=[]),
}

# Engine code that is Karma's: hooked as the SDK function it copies (it is the outermost call: KTickLevelKarma
# 0x103589f0 calls it, at 0x10358b2b, and nothing else does).
TOOLKIT_COPIES = [('Engine', 0x10358800, 'MstBridgeUpdateContacts')]

# Karma functions the engine calls whose address the byte matcher left unnamed: named by the port's comments, which
# place them by the order of the functions in the SDK's objects or by what the stock code passes (these are labelled
# with a trailing '~' in the trace: placed, not matched).
UNNAMED = {
    'Engine': {
        0x10492d90: 'McdAggregateRegisterType',     # KarmaSupport.cpp KInitGameKarma
        0x10495670: 'McdNullRegisterType',          # KarmaSupport.cpp
        0x104aed80: 'McdConvexMeshRegisterType',    # KarmaSupport.cpp
        0x10495ff0: 'McdSpaceInsertModel',          # KarmaSupport.cpp KInitLevelKarma
        0x10498d60: 'McdTriangleListCreate',        # KarmaSupport.cpp
        0x104dae30: 'McdGMDestroy',                 # KarmaSupport.cpp KTermGameKarma
        # KInitGameKarma's eight MeMessage setters, in the stock call order = the port's (Show x4, Handler x4;
        # the third Show gets KErrorShow 0x10357720, the others KDebugShow 0x10357670).
        0x104d9990: 'MeSetInfoShow', 0x104d99b0: 'MeSetWarningShow', 0x104d99d0: 'MeSetFatalErrorShow',
        0x104d99f0: 'MeSetDebugShow', 0x104d9a10: 'MeSetInfoHandler', 0x104d9a30: 'MeSetWarningHandler',
        0x104d9a50: 'MeSetFatalErrorHandler', 0x104d9a70: 'MeSetDebugHandler',
        # UKarmaParams' mass properties (KPhysic.cpp's order): between SetCenterOfMassRelativeTransform and SetMass.
        0x10488830: 'MdtBodySetInertiaTensor',
        # After MdtConstraintDisable of the Angular3 (KPhysic.cpp MdtAngular3Destroy, the macro).
        0x10487a40: 'MdtConstraintDestroy',
    },
    'GlmLib': {
        # GlmRagdoll.cpp's KARMA_FN table.
        0x101cd940: 'MdtConstraintDestroy',
        0x101ceba0: 'MdtSkeletalSetConePrimaryLimitAngle', 0x101cebd0: 'MdtSkeletalSetConeSecondaryLimitAngle',
        0x101cec20: 'MdtSkeletalSetConeDamping', 0x101cec60: 'MdtSkeletalSetTwistLimitAngle',
        0x101cecb0: 'MdtSkeletalSetTwistDamping',
        0x101e7c70: 'McdSpaceInsertModel', 0x101ecff0: 'McdPlaneCreate', 0x101ed020: 'McdPlaneDestroy',
        0x101ed480: 'McdSphylCreate', 0x101ed8b0: 'McdCylinderCreate', 0x101ee230: 'McdSphereCreate',
    },
}

# Folded thunks (model + 0x40, then a jump to the geometry instance's function: the matcher cannot tell them apart)
# that the engine calls under one name: placed by the stock call order against the port's (KInitLevelKarma calls
# 0x10494600 then 0x104945b0, as McdModelSetMaterial then McdModelSetTransformPtr; GlmRagdoll.cpp's KARMA_FN table).
# GlmLib.dll's MdtSkeletal is another revision than the SDK's (its angle setters store the sine and cosine of the
# half angle, its stiffness and damping lie at 0x184-0x190, the SDK's at 0x178-0x184): two of its one-store setters
# have the bytes of other SDK functions (the matcher's names, kept after the port's).
PLACED = {
    ('Engine', 0x10494600): ['McdModelSetMaterial'], ('Engine', 0x104945b0): ['McdModelSetTransformPtr'],
    ('GlmLib', 0x101ea2f0): ['McdModelSetTransformPtr'], ('GlmLib', 0x101ea530): ['McdModelSetMaterial'],
    ('GlmLib', 0x101cec00): ['MdtSkeletalSetConeStiffness', 'MdtWorldSetMinSafeTime'],
    ('GlmLib', 0x101cec90): ['MdtSkeletalSetTwistStiffness', 'MdtSkeletalSetConeDamping'],
}
# GlmLib.dll's skeletal joint is the revision the recovered Karma carries as MdtSkeletalGlm (MdtSkeletalGlm.h): the
# native build calls MdtSkeletalGlm<X> where the stock GlmLib calls its own MdtSkeletal<X>. Both sides log the SDK
# name, so the traces compare call for call; the native wrapper wraps the revision's symbol, the replay calls it.
REVISION = {f'MdtSkeletal{x}': f'MdtSkeletalGlm{x}' for x in (
    'Create', 'Reset', 'QuaConstraint', 'GetConeOption', 'GetConePrimaryLimitAngle', 'GetConeSecondaryLimitAngle',
    'GetConeStiffness', 'GetConeDamping', 'GetTwistOption', 'GetTwistLimitAngle', 'GetTwistStiffness',
    'GetTwistDamping', 'SetConeOption', 'SetConePrimaryLimitAngle', 'SetConeSecondaryLimitAngle', 'SetConeStiffness',
    'SetConeDamping', 'SetTwistOption', 'SetTwistLimitAngle', 'SetTwistStiffness', 'SetTwistDamping')}
REVISION['MdtConstraintDCastSkeletal'] = 'MdtConstraintDCastSkeletalGlm'
REVISION_SDK = {v: k for k, v in REVISION.items()}

# At a folded address whose names differ in their types, the one whose types the hook logs.
PRIMARY = ['McdModelGetBody', 'MdtBodyGetPosition', 'MdtContactSetPenetration', 'MdtContactGetPenetration']

# Stock call targets that are not the Karma API (out-of-line copies of the SDK's inline vector helpers, C++ helpers
# of Karma's own code the linker folded with engine code).
NOT_API = re.compile(r'^\?|^_\$E|^__|^_qh_|^_(writeFloat|writeInt|ConvertCOMVector)')

# Native: data symbols and variadic functions are not wrapped.
NOT_WRAPPED = {'McdAllAxes', 'MeInfoLevel', 'MeInfoShow', 'MeMemoryAPI', 'MePoolAPI', 'MePoolMallocAPI',
               'MeWarning', 'MeFatalError', 'MeInfo', 'MeDebug', 'MeLog'}

# Prototypes the headers declare through macros (or without MEAPI).
MANUAL_PROTOS = {
    'McdAggregateRegisterType': ('void', 'McdFramework *frame'),
    'McdConvexMeshRegisterType': ('void', 'McdFramework *frame'),
    'McdNullRegisterType': ('void', 'McdFramework *frame'),
    'McdConvexMeshConvexMeshRegisterInteraction': ('MeBool', 'McdFramework *frame'),
    'McdPlaneDestroy': ('void', 'McdGeometryID g'),
}
CDECL = {'MeDictFirst': ('MeDictNode *', 'MeDict *d')}

# The utility functions the trace calls itself (the bodies' state after each MdtWorldStep): stock addresses in
# GlmLib.dll's copy (karma-names; the same code serves both copies' bodies).
UTIL_STOCK = {'MdtBodyGetPosition': 0x101cc1f0, 'MdtBodyGetQuaternion': 0x101cc220,
              'MdtBodyGetLinearVelocity': 0x101cc2b0, 'MdtBodyGetAngularVelocity': 0x101cc2f0,
              'MdtBodyIsEnabled': 0x101cd070, 'MdtBodyGetWorld': 0x101cc0c0}

INT_TYPES = {'int', 'unsigned int', 'MeBool', 'MeI16', 'MstMaterialID', 'MdtContactType', 'MdtFrictionModel',
             'MdtSkeletalConeOption', 'MdtSkeletalTwistOption', 'unsigned', 'short', 'McdTriangleFlags'}
CALLBACKS = {'MstPerContactCBPtr': 'PerContact', 'McdTriangleListFnPtr': 'TriList', 'MeHandler': 'Handler',
             'MeShow': 'Show'}


def die(msg):
    sys.exit('gen.py: ' + msg)


# ---------------------------------------------------------------------------------------------------------------
# Prototypes

def parse_headers(sdk):
    protos = {}
    for f in sorted(glob.glob(os.path.join(sdk, '*.h'))):
        t = open(f, errors='replace').read()
        t = re.sub(r'/\*.*?\*/', ' ', t, flags=re.S)
        t = re.sub(r'//[^\n]*', ' ', t)
        t = re.sub(r'^\s*#.*$', ' ', t, flags=re.M)
        for m in re.finditer(r'(?m:(?<=[;}{])|^)\s*(?:MEPUBLIC\s+)?([A-Za-z_][\w\s\*]*?)\s*\bMEAPI\s+(\w+)\s*\(([^;{()]*?)\)\s*;', t):
            ret, name, params = m.group(1), m.group(2), m.group(3)
            ret = ' '.join(re.sub(r'\b(MEPUBLIC|extern)\b', ' ', ret).split())
            protos.setdefault(name, (ret, ' '.join(params.split()), os.path.basename(f)))
    for k, (r, p) in MANUAL_PROTOS.items():
        protos.setdefault(k, (r, p, 'manual'))
    return protos


def split_params(params):
    if params.strip() in ('', 'void'):
        return []
    out = []
    for i, p in enumerate(params.split(',')):
        p = p.strip()
        if p == '...':
            return None
        toks = p.replace('*', ' * ').split()
        core = [t for t in toks if t != 'const']
        if len(core) >= 2 and re.match(r'^[A-Za-z_]\w*$', core[-1]) and core[-2] != 'unsigned' and \
                not (core[-2] == 'unsigned' or core == ['unsigned', 'int']):
            name = toks[-1]
            typ = ' '.join(toks[:-1]).replace(' * ', '* ').replace(' *', '*')
        else:
            name, typ = 'a%d' % i, p
        out.append((typ, name))
    return out


def base_type(t):
    t = re.sub(r'\bconst\b', ' ', t)
    return ' '.join(t.replace('*', ' * ').split())


def kind_of(fn, typ, name, is_ret=False):
    """What a parameter (or the result) is, for the log: f i h s v3 m3 m4 cb:<T> fn:<T> - with 'out' for
    out-parameters."""
    b = base_type(typ)
    if b == 'MeReal':
        return 'f'
    if b in INT_TYPES:
        return 'i'
    if b in ('MeVector3', 'MeVector4', 'MeMatrix3', 'MeMatrix4', 'MeMatrix4Ptr'):
        k = {'MeVector3': 'v3', 'MeVector4': 'v4', 'MeMatrix3': 'm3', 'MeMatrix4': 'm4', 'MeMatrix4Ptr': 'm4'}[b]
        const = 'const' in typ.split() or typ.startswith('const')
        if not const and 'Get' in fn and not (fn == 'MdtBodyGetVelocityAtPoint' and name == 'p'):
            return k + ' out'
        return k
    if b in CALLBACKS:
        return 'cb:' + CALLBACKS[b]
    if b == 'McdLineSegIntersectFnPtr':
        return 'fn:LineSeg'
    if b == 'char *':
        return 's'
    if b == 'McdModelID *' and 'Get' in fn:
        return 'h out'
    if b == 'MeVector3 *':
        return 'v3n'
    if b == 'MeReal *' and is_ret:
        return 'rv3'
    if b == 'void':
        return None
    return 'h'


def annotate(fn, ret, params):
    ps = split_params(params)
    if ps is None:
        return None
    args = [dict(type=t, name=n, kind=kind_of(fn, t, n)) for t, n in ps]
    rk = kind_of(fn, ret, 'r', True)
    if rk == 'h' and (re.search(r'Create', fn) or fn == 'McdInit'):
        rk = 'hn'
    post = []
    if (re.search(r'Destroy$', fn) or fn == 'McdTerm') and args and args[0]['kind'] == 'h':
        post.append('retire')
    if fn == 'MdtBodyCreate':
        post.append('body_add')
    if fn == 'MdtBodyDestroy':
        post.append('body_remove')
    if fn == 'MdtWorldStep':
        post.append('snapshot')
    if fn == 'McdConvexMeshCreateHull':
        for a in args:
            if a['kind'] == 'v3n':
                a['count'] = 'vertexCount'
    return dict(name=fn, ret=ret, rkind=rk, args=args, post=post)


# ---------------------------------------------------------------------------------------------------------------
# Native boundary

def native_boundary(build):
    karma = glob.glob(os.path.join(build, '_deps', 'metoolkitkarmadecomp-build', 'metoolkit_decomp', '*.a'))
    if not karma:
        die(f'no libmetoolkit_decomp.a under {build}/_deps')
    env = dict(os.environ, LC_ALL='C')
    defs = set()
    for a in karma:
        for line in subprocess.check_output(['nm', '-g', '--defined-only', a], text=True, env=env,
                                            stderr=subprocess.DEVNULL).splitlines():
            p = line.split()
            if len(p) == 3 and p[1] in 'TtDdBbRrCcWV':
                defs.add(p[2])
    undef = set()
    skip = re.compile(r'metoolkit|SDL2|alsoft|zlib|ogg|vorbis|u2music|roq|openal|gl4es', re.I)
    for a in glob.glob(os.path.join(build, '**', 'lib*.a'), recursive=True):
        if skip.search(a):
            continue
        for line in subprocess.check_output(['nm', '-u', a], text=True, env=env,
                                            stderr=subprocess.DEVNULL).splitlines():
            p = line.split()
            if p:
                undef.add(p[-1])
    return sorted(undef & defs)


# ---------------------------------------------------------------------------------------------------------------
# Stock boundary

def read_names(path):
    names = collections.OrderedDict()
    for line in open(path):
        p = line.split()
        if len(p) < 4:
            continue
        a = int(p[0], 16)
        names.setdefault(a, [])
        if p[2] not in names[a]:
            names[a].append(p[2])
    return names


def c_name(n):
    m = re.match(r'^_([A-Za-z]\w*)@\d+$', n) or re.match(r'^_([A-Za-z]\w*)$', n)
    return m.group(1) if m and not NOT_API.match(n) else None


def disassemble(dll):
    return subprocess.check_output(['llvm-objdump', '-d', '--no-show-raw-insn', dll], text=True)


def stock_boundary(retail, karma_names):
    """{dll: {addr: (names, placed)}}: the direct call targets from engine code into the DLL's Karma."""
    out = {}
    rx = re.compile(r'^([0-9a-f]+):\s+(calll|jmp)\s+0x([0-9a-f]+)', re.M)
    for dll, d in DLLS.items():
        names = read_names(os.path.join(karma_names, f'{dll}.dll.karma-names.txt'))
        lo, hi = d['karma']
        sites = {}
        for m in rx.finditer(disassemble(os.path.join(retail, f'{dll}.dll'))):
            src, dst = int(m.group(1), 16), int(m.group(3), 16)
            if not (lo <= dst < hi) or lo <= src < hi or any(a <= src < b for a, b in d['toolkit']):
                continue
            if dst in names:
                cn = [c for c in (c_name(n) for n in names[dst]) if c]
                if cn:
                    sites.setdefault(dst, (cn, False))
            elif dst in UNNAMED[dll]:
                sites.setdefault(dst, ([UNNAMED[dll][dst]], True))
            if (dll, dst) in PLACED and dst in sites:
                sites[dst] = (list(PLACED[(dll, dst)]), True)
        for d2, a, n in TOOLKIT_COPIES:
            if d2 == dll:
                sites[a] = ([n], False)
        out[dll] = sites
    return out


def base_relocs(dllpath, base):
    """The addresses of the DLL's 32-bit words the loader moves with the image (its base relocations)."""
    out = set()
    for m in re.finditer(r'Address: 0x([0-9a-fA-F]+)', subprocess.check_output(['llvm-readobj', '--coff-basereloc', dllpath],
                                                                             text=True)):
        out.add(base + int(m.group(1), 16))
    return out


def prologue(dllpath, addr):
    """The whole instructions that cover the 5 bytes of the detour: (bytes, [(offset, kind)] relative branches)."""
    txt = subprocess.check_output(['llvm-objdump', '-d', f'--start-address={addr:#x}', f'--stop-address={addr + 24:#x}',
                                   dllpath], text=True)
    code = []
    relocs = []
    for line in txt.splitlines():
        m = re.match(r'^\s*([0-9a-f]+):\s+((?:[0-9a-f]{2}[ \t])+)\s*(\S+)\s*(.*)$', line)
        if not m:
            continue
        at = int(m.group(1), 16)
        bs = [int(x, 16) for x in m.group(2).split()]
        mn, ops = m.group(3), m.group(4)
        off = at - addr
        if off != len(code):
            break
        if (mn.startswith('j') or mn.startswith('call') or mn.startswith('loop')) and not ops.startswith('*'):
            if bs[0] in (0xe8, 0xe9) and len(bs) == 5:
                relocs.append((off, 'rel32'))
            else:
                return None, f'{mn} {ops} (a short relative branch) in the first {off + len(bs)} bytes'
        code += bs
        if len(code) >= 5:
            return code, relocs
    return None, 'could not decode 5 bytes'


# ---------------------------------------------------------------------------------------------------------------
# Emit

def c_args(fn, wrapped=False):
    return ', '.join(a['name'] + ('_w' if wrapped and a['kind'] and a['kind'].startswith('cb:') else '')
                     for a in fn['args'])


def c_params(fn):
    if not fn['args']:
        return 'void'
    return ', '.join(f"{a['type']} {a['name']}" for a in fn['args'])


def log_in(a):
    k, n = a['kind'], a['name']
    if k is None or k.endswith(' out'):
        return None
    if k == 'f':
        return f'kt_f(L, "{n}", {n});'
    if k == 'i':
        return f'kt_i(L, "{n}", (long)({n}));'
    if k == 'h':
        return f'kt_h(L, "{n}", (const void*)({n}));'
    if k == 's':
        return f'kt_s(L, "{n}", {n});'
    if k in ('v3', 'v4', 'm3', 'm4'):
        cnt = {'v3': 3, 'v4': 4, 'm3': 9, 'm4': 16}[k]
        return f'kt_fa(L, "{n}", (const MeReal*)({n}), {cnt});'
    if k == 'v3n':
        return f'kt_fa(L, "{n}", (const MeReal*)({n}), 3*({a["count"]}));'
    if k.startswith('cb:'):
        return f'kt_h(L, "{n}", (const void*){n});'
    return f'kt_h(L, "{n}", (const void*)({n}));'


def log_out(a):
    k, n = a['kind'], a['name']
    if not k or not k.endswith(' out'):
        return None
    k = k[:-4]
    if k == 'h':
        return f'kt_h(L, "{n}", {n} ? (const void*)*({n}) : 0);'
    cnt = {'v3': 3, 'v4': 4, 'm3': 9, 'm4': 16}[k]
    return f'kt_fa(L, "{n}", (const MeReal*)({n}), {cnt});'


def emit(funcs, sites, util, wrap_names, report):
    L = []
    w = L.append
    w('/* KarmaTraceGen.inc: generated by tools/test/karma-trace/gen.py; do not edit. */')
    w('/* Boundary: %d functions; stock sites: %s. */' % (len(funcs), ', '.join(f'{k} {len(v)}' for k, v in sites.items())))
    w('')
    w('#define KT_NFN %d' % len(funcs))
    for i, f in enumerate(funcs):
        w(f'#define KT_FN_{f["name"]} {i}')
    w('static const char* const kt_fn_names[KT_NFN] = {')
    for f in funcs:
        w(f'\t"{f["name"]}",')
    w('};')
    w('')
    w('#if KT_STOCK')
    total = sum(len(v) for v in sites.values())
    w(f'#define KT_NSITES {total}')
    w('static KtSite kt_sites[KT_NSITES] = {')
    for dll, ss in sites.items():
        for s in ss:
            bs = ', '.join(f'0x{b:02x}' for b in s['bytes'])
            rel = s['relocs'][0][0] if s['relocs'] else -1
            w(f'\t{{ \'{DLLS[dll]["tag"]}\', 0x{s["addr"] - DLLS[dll]["base"]:06x}, {len(s["bytes"])}, 0x{s["mask"]:04x}, {{ {bs} }}, {rel}, '
              f'KT_FN_{s["fn"]}, "{s["label"]}", 0 }},')
    w('};')
    w('static const KtUtil kt_util_stock[] = {')
    for n, a in util.items():
        w(f'\t{{ "{n}", \'G\', 0x{a - DLLS["GlmLib"]["base"]:06x} }},')
    w('};')
    w('#endif')
    w('')
    w('#if !KT_STOCK')
    for f in funcs:
        if f['name'] in REVISION and f['name'] in wrap_names:
            g = REVISION[f['name']]
            w(f'#define __real_{f["name"]} __real_{g}')
            w(f'#define __wrap_{f["name"]} __wrap_{g}')
    w('#endif')
    w('')
    for f in funcs:
        name, ret, rk = f['name'], f['ret'], f['rkind']
        conv = 'KT_CDECL' if name in CDECL else 'MEAPI'
        stock_only = name not in wrap_names
        w(f'/* {ret} {name}({c_params(f)}) */')
        if stock_only:
            w('#if KT_STOCK')
        w(f'KT_DEF( {ret}, {conv}, {name}, ({c_params(f)}) )')
        w('{')
        w(f'\tKT_SITE( {name} );')
        call = f'KT_REAL( {name} )({c_args(f)})'
        wcall = f'KT_REAL( {name} )({c_args(f, wrapped=True)})'
        # Callbacks the engine registers: the wrapped pointer goes to Karma.
        cb_args = [a for a in f['args'] if a['kind'] and a['kind'].startswith('cb:')]
        w('\tKtLine L;')
        w('\tif( !kt_begin( L, site ) )')
        if cb_args:
            # Not logging (inside Karma, or another thread): the callback is registered unwrapped.
            w(f'\t\treturn {call};')
        else:
            w(f'\t\treturn {call};')
        for a in f['args']:
            s = log_in(a)
            if s:
                w('\t' + s)
        for a in cb_args:
            t = a['kind'][3:]
            w(f'\t{base_type(a["type"])} {a["name"]}_w = ({base_type(a["type"])})kt_cb_{t}_wrap( (void*){a["name"]} );')
        w('\tkt_depth++;')
        if rk is None:
            w(f'\t{wcall};')
        else:
            w(f'\t{ret} kt_r = {wcall};')
        w('\tkt_depth--;')
        w('\tkt_sep( L );')
        if rk == 'f':
            w('\tkt_f( L, "r", kt_r );')
        elif rk == 'i':
            w('\tkt_i( L, "r", (long)kt_r );')
        elif rk == 'hn':
            w('\tkt_hn( L, "r", (const void*)kt_r );')
        elif rk == 'h':
            w('\tkt_h( L, "r", (const void*)kt_r );')
        elif rk == 'rv3':
            w('\tkt_h( L, "r", (const void*)kt_r );')
            w('\tif( kt_r ) kt_fa( L, "*r", kt_r, 3 );')
        elif rk and rk.startswith('fn:'):
            w(f'\tkt_r = ({ret})kt_fn_{rk[3:]}_wrap( (void*)kt_r );')
            w('\tkt_h( L, "r", (const void*)kt_r );')
        elif rk and rk.startswith('cb:'):
            w('\tkt_h( L, "r", (const void*)kt_r );')
        for a in f['args']:
            s = log_out(a)
            if s:
                w('\t' + s)
        w('\tkt_end( L );')
        for p in f['post']:
            if p == 'retire':
                w(f'\tkt_retire( (const void*){f["args"][0]["name"]} );')
            elif p == 'body_add':
                w('\tkt_body_add( (void*)kt_r );')
            elif p == 'body_remove':
                w(f'\tkt_body_remove( (void*){f["args"][0]["name"]} );')
            elif p == 'snapshot':
                w(f'\tkt_snapshot( (void*){f["args"][0]["name"]} );')
        if rk is not None:
            w('\treturn kt_r;')
        w('}')
        if stock_only:
            w('#endif')
        w('')
    # Stock: the hook of each function, and the sites.
    w('#if KT_STOCK')
    w('static void* const kt_fn_hook[KT_NFN] = {')
    for f in funcs:
        w(f'\t(void*)&kt_hook_{f["name"]},')
    w('};')
    w('#endif')
    w('')
    return '\n'.join(L) + '\n'


def emit_replay(funcs, wrap_names):
    """KarmaReplayGen.inc: a function per traced Karma function that makes the call a trace line describes (its
    arguments by name, handles through the replay's map), for Source/KarmaTrace/KarmaReplay.cpp."""
    L = []
    w = L.append
    w('/* KarmaReplayGen.inc: generated by tools/test/karma-trace/gen.py; do not edit. */')
    names = []
    for f in funcs:
        name = f['name']
        if name not in wrap_names:
            continue
        names.append(name)
        w(f'static void kr_{name}( KrEvent& E )')
        w('{')
        args = []
        post = []
        for idx, a in enumerate(f['args']):
            k, n, t = a['kind'], a['name'], a['type']
            bt = base_type(t)
            if k == 'f':
                w(f'\tMeReal {n} = kr_f( E, "{n}", {idx} );')
                args.append(n)
            elif k == 'i':
                w(f'\tlong {n} = kr_i( E, "{n}", {idx} );')
                args.append(f'({bt}){n}')
            elif k == 's':
                w(f'\tconst char* {n} = kr_s( E, "{n}", {idx} );')
                args.append(n)
            elif k in ('v3', 'v4', 'm3'):
                cnt = {'v3': 3, 'v4': 4, 'm3': 9}[k]
                w(f'\tMeReal {n}[16]; kr_fa( E, "{n}", {idx}, {n}, {cnt} );')
                args.append(f'({bt}){n}' if bt.endswith('*') else n if k != 'm3' else f'(MeReal(*)[3]){n}')
            elif k == 'm4':
                # (Karma may keep the pointer: McdModelSetTransformPtr)
                w(f'\tMeReal* {n} = kr_persistent( 16 ); kr_fa( E, "{n}", {idx}, {n}, 16 );')
                args.append(f'(MeReal(*)[4]){n}')
            elif k == 'v3n':
                w(f'\tMeReal* {n} = kr_persistent( 3*kr_i( E, "{a["count"]}", {idx}+1 ) ); kr_fa( E, "{n}", {idx}, {n}, 3*kr_i( E, "{a["count"]}", {idx}+1 ) );')
                args.append(f'(const MeVector3*){n}')
            elif k and k.endswith(' out'):
                kk = k[:-4]
                if kk == 'h':
                    w(f'\tvoid* {n} = 0;')
                    args.append(f'({bt})&{n}')
                    post.append(f'\tkr_result( E, "{n}", {n} );')
                else:
                    w(f'\tMeReal {n}[16];')
                    args.append(n if kk in ('v3', 'v4') else f'(MeReal(*)[{3 if kk == "m3" else 4}]){n}')
            elif k and k.startswith('cb:'):
                args.append(f'({bt})kr_cb_{k[3:]}()')
            else:
                w(f'\tvoid* {n} = kr_h( E, "{n}", {idx} );')
                args.append(f'({bt}){n}')
        if name in REVISION:
            args = [a.replace('(MdtSkeletalID)', '(MdtSkeletalGlmID)') for a in args]
        call = f'{REVISION.get(name, name)}( {", ".join(args)} )'
        rk = f['rkind']
        if rk in ('h', 'hn', 'rv3') or (rk and (rk.startswith('fn:') or rk.startswith('cb:'))):
            w(f'\tvoid* kr_r = (void*){call};')
            w('\tkr_result( E, "r", kr_r );')
        elif rk is None:
            w(f'\t{call};')
        else:
            w(f'\t(void){call};')
        for x in post:
            w(x)
        w('}')
        w('')
    w('static const KrFn kr_fns[] = {')
    for n in names:
        w(f'\t{{ "{n}", kr_{n} }},')
    w('};')
    return '\n'.join(L) + '\n'


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument('--native-build', required=True, help='a native build folder (its package archives)')
    ap.add_argument('--retail', default=os.path.join(WORK, 'retail', 'System'))
    ap.add_argument('--karma-names', default=os.path.join(WORK, 'analysis', 'karma'))
    ap.add_argument('--sdk', default=os.path.join(WORK, 'deps', 'metoolkit-karma-decomp', 'metoolkit', 'include'))
    ap.add_argument('--out', default=os.path.join(REPO, 'Source', 'KarmaTrace'))
    ap.add_argument('--report', action='store_true')
    o = ap.parse_args()

    protos = parse_headers(o.sdk)
    native = sorted({REVISION_SDK.get(n, n) for n in native_boundary(o.native_build)})
    stock = stock_boundary(o.retail, o.karma_names)

    # The function set: the native boundary, and every stock target named by a function the native set has (a
    # folded address's other names are logged as its label); stock-only targets are added too.
    nat = [n for n in native if n not in NOT_WRAPPED]
    names = list(nat)
    for dll, ss in stock.items():
        for a, (ns, placed) in ss.items():
            if not any(n in names for n in ns):
                for n in ns:
                    if n not in names and n not in NOT_WRAPPED:
                        names.append(n)
    funcs, skipped = [], []
    for n in sorted(set(names)):
        if n in CDECL:
            r, p = CDECL[n]
            f = annotate(n, r, p)
        elif n in protos:
            r, p, _ = protos[n]
            f = annotate(n, r, p)
        else:
            f = None
        if f is None:
            skipped.append(n)
        else:
            funcs.append(f)
    fnames = {f['name'] for f in funcs}

    # Stock sites.
    site_list = collections.OrderedDict()
    brel = {dll: base_relocs(os.path.join(o.retail, f'{dll}.dll'), d['base']) for dll, d in DLLS.items()}
    refused = []
    for dll, ss in stock.items():
        lst = []
        for a in sorted(ss):
            ns, placed = ss[a]
            inset = [n for n in ns if n in fnames]
            if not inset:
                refused.append(f'{dll} {a:#x} {"|".join(ns)}: no prototype')
                continue
            # The label: the names of the address that the engine's side calls (the native boundary's), else all.
            lab = [n for n in inset if n in nat] or inset
            if (dll, a) in PLACED:
                lab = list(PLACED[(dll, a)])
            lab = sorted(lab, key=lambda n: n not in PRIMARY)
            code, relocs = prologue(os.path.join(o.retail, f'{dll}.dll'), a)
            if code is not None:
                # Bytes the loader changes when it moves the DLL (absolute addresses): not compared at run time.
                mask = 0
                for k in range(len(code)):
                    if a + k in brel[dll]:
                        mask |= 0xf << k
                code = (code, mask)
            if code is None:
                refused.append(f'{dll} {a:#x} {"|".join(lab)}: {relocs}')
                continue
            code, mask = code
            lst.append(dict(addr=a, fn=lab[0], label='|'.join(lab) + ('~' if placed else ''), bytes=code, mask=mask,
                            relocs=relocs))
        site_list[dll] = lst

    if o.report:
        print(f'native boundary: {len(native)} symbols, {len(nat)} functions wrapped')
        print('functions without a prototype (not traced):', ' '.join(skipped))
        stock_names = set()
        for dll, lst in site_list.items():
            print(f'== {dll}: {len(lst)} sites')
            for s in lst:
                stock_names |= set(s['label'].rstrip('~').split('|'))
                print(f'  {s["addr"]:#x} {len(s["bytes"])}{" R" if s["relocs"] else ""} {s["label"]}')
        print('refused:', *refused, sep='\n  ')
        print('native-only (the stock engine and Golem call no such function directly):')
        print('  ' + ' '.join(n for n in nat if n not in stock_names))
        print('stock-only:', ' '.join(sorted(n for n in stock_names if n not in nat)))
        return

    os.makedirs(o.out, exist_ok=True)
    text = emit(funcs, site_list, UTIL_STOCK, nat, refused)
    hdr = ['/* Stock sites refused: */'] + [f'/*   {r} */' for r in refused] + \
          ['/* Functions without a prototype (not traced): ' + ' '.join(skipped) + ' */', '']
    open(os.path.join(o.out, 'KarmaTraceGen.inc'), 'w').write(text.replace('\n\n', '\n' + '\n'.join(hdr) + '\n', 1))
    wrapped = [REVISION.get(f['name'], f['name']) for f in funcs if f['name'] in nat]
    open(os.path.join(o.out, 'KarmaTraceWrap.txt'), 'w').write('\n'.join(wrapped) + '\n')
    open(os.path.join(o.out, 'KarmaReplayGen.inc'), 'w').write(emit_replay(funcs, nat))
    print(f'gen.py: {len(funcs)} functions ({len(wrapped)} wrapped natively), '
          f'{sum(len(v) for v in site_list.values())} stock sites, {len(refused)} refused')


if __name__ == '__main__':
    main()
