#!/usr/bin/env python3
"""One-shot import of the Unreal II XMP source drop into the engine-u2 layout.

Reads   <repo>/../source-drops/U2XMP_all/depot, or $U2_XMP_SOURCES (never written)
Writes  <repo>/Source, <repo>/Thirdparty, <repo>/Engine/Config, <repo>/Engine/UIScripts

Rules:
  * only text files are imported; binaries (import textures, icons, prebuilt libs, content) stay in the drop
  * code files get CRLF -> LF, bytes otherwise untouched (the sources are Latin-1)
  * Windows-native project files (.vcproj/.sln/.rc/...) are copied byte for byte
  * UnrealScript (.uc, .upkg) is imported: the drop is the only source of the XMP packages
The script refuses to overwrite: it is the record of how the first commit was made, not a sync tool.
"""
import os
import sys

REPO = os.path.abspath(os.path.join(os.path.dirname(__file__), "..", ".."))
DROP = os.path.abspath(os.environ.get("U2_XMP_SOURCES")
                       or os.path.join(REPO, "..", "source-drops", "U2XMP_all", "depot"))

SOURCE_DIRS = """
Core Engine Editor UnrealEd Window WinDrv D3DDrv IpDrv UWeb Fire Launch UCC ALAudio
UI Legend ParticleSystems U2 Pawns Weapons Vehicles Deployables !BuildAll !BuildEngine
""".split()
SOURCE_ROOT_FILES = ["U2XMP.sln"]

# drop folder -> (Thirdparty name, subfolders to take; None = all)
THIRDPARTY_DIRS = {
    "Feast": ("Feast", ["Inc"]),
    "IFC": ("IFC", ["Inc"]),
    "RoQ": ("RoQ", ["Inc"]),
    "OpenAL": ("OpenAL", ["Inc"]),
    "nvTriStrip": ("nvTriStrip", ["Inc", "Src"]),
    "nvDXT": ("nvDXT", ["Inc"]),
    "DirectX8": ("DirectX8", ["Inc"]),
    "metoolkit": ("metoolkit", ["include"]),
    "Vorbis": ("Vorbis", ["Inc", "ogg/src", "ogg/include", "vorbis/lib", "vorbis/include"]),
    "zlib": ("zlib", None),
}

CONFIG_EXT = {".ini", ".int"}

LF_EXT = {".h", ".hpp", ".cpp", ".c", ".inl", ".inc", ".uc", ".upkg", ".txt", ".ui", ".vsh", ".psh"}
RAW_EXT = {".vcproj", ".sln", ".ucproject", ".rc", ".rc2", ".def", ".idl", ".bat", ".dsp", ".dsw", ".ini", ".int"}
LF_NAMES = {"makefile"}

stats = {"lf": 0, "raw": 0, "skipped": 0}
skipped_ext = {}


def classify(name):
    base = name.lower()
    ext = os.path.splitext(base)[1]
    if base in LF_NAMES or base.startswith("makefile") or ext in LF_EXT:
        return "lf"
    if ext in RAW_EXT:
        return "raw"
    return None


def copy(src, dst, mode):
    if os.path.exists(dst):
        sys.exit(f"refusing to overwrite {dst}")
    os.makedirs(os.path.dirname(dst), exist_ok=True)
    with open(src, "rb") as f:
        data = f.read()
    if mode == "lf":
        data = data.replace(b"\r\n", b"\n")
    with open(dst, "wb") as f:
        f.write(data)
    stats[mode] += 1


def import_tree(src_root, dst_root):
    for cur, dirs, files in os.walk(src_root):
        dirs.sort()
        for name in sorted(files):
            src = os.path.join(cur, name)
            mode = classify(name)
            if mode is None:
                stats["skipped"] += 1
                ext = os.path.splitext(name)[1].lower()
                skipped_ext[ext] = skipped_ext.get(ext, 0) + 1
                continue
            copy(src, os.path.join(dst_root, os.path.relpath(src, src_root)), mode)


def main():
    if not os.path.isdir(DROP):
        sys.exit(f"source drop not found: {DROP}")
    for d in SOURCE_DIRS:
        import_tree(os.path.join(DROP, d), os.path.join(REPO, "Source", d))
    for f in SOURCE_ROOT_FILES:
        copy(os.path.join(DROP, f), os.path.join(REPO, "Source", f), "raw")
    for d, (name, subs) in THIRDPARTY_DIRS.items():
        if subs is None:
            import_tree(os.path.join(DROP, d), os.path.join(REPO, "Thirdparty", name))
        else:
            for sub in subs:
                import_tree(os.path.join(DROP, d, sub), os.path.join(REPO, "Thirdparty", name, sub))
    for name in sorted(os.listdir(os.path.join(DROP, "System"))):
        if os.path.splitext(name)[1].lower() in CONFIG_EXT:
            copy(os.path.join(DROP, "System", name), os.path.join(REPO, "Engine", "Config", name), "raw")
    import_tree(os.path.join(DROP, "UIScripts"), os.path.join(REPO, "Engine", "UIScripts"))
    print(f"imported: {stats['lf']} LF-normalised, {stats['raw']} raw; skipped {stats['skipped']} non-text files")
    print("skipped by extension:", ", ".join(f"{k or '(none)'}={v}" for k, v in sorted(skipped_ext.items())))


if __name__ == "__main__":
    main()
