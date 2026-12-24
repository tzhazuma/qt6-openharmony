#!/usr/bin/env python3
"""Audit cross-compiled OpenHarmony (aarch64-unknown-linux-ohos, musl) ELF artifacts.

Checks, for every ELF shared object / executable passed on the command line:
  1. ELF header: ELF64, AArch64, DYN (shared object) or EXEC/DYN (executable).
  2. DT_NEEDED entries resolve against
       - the OpenHarmony sysroot stub libraries (libEGL.so, libnative_window.so, ...),
       - well-known runtime libraries (libc.so, libc++_shared.so, libm.so, ...),
       - or another artifact passed on the command line / Qt libraries (libQt6*.so.*).
  3. Undefined dynamic symbols resolve against
       - symbols exported by OHOS sysroot libraries (libc.so, ...),
       - libc++_shared.so shipped in the OHOS NDK (bundled by the application),
       - symbols exported by sibling artifacts (libQt6Core/libQt6Gui/libqohos/...),
     and flags glibc-only symbols (__isoc99_*, __pthread_*, gnu_get_libc_version, dlmopen, ...).
  4. Reports SONAME / size / sha256.

Exits non-zero on hard problems (wrong ELF machine, unresolved non-weak symbol,
NEEDED library missing). Writes a markdown report when --report is given.
"""
import argparse
import hashlib
import os
import re
import subprocess
import sys
from pathlib import Path

GLIBC_ONLY_PATTERNS = [
    r"^__isoc99_",
    r"^__isoc23_",
    r"^__pthread_",
    r"^gnu_get_libc_version$",
    r"^dlmopen$",
    r"^__libc_",
    r"^__fprintf_chk$",
    r"^__printf_chk$",
    r"^__sprintf_chk$",
    r"^__snprintf_chk$",
    r"^__vsnprintf_chk$",
    r"^__vfprintf_chk$",
    r"^__memcpy_chk$",
    r"^__memmove_chk$",
    r"^__memset_chk$",
    r"^__strcpy_chk$",
    r"^__strncpy_chk$",
    r"^__strcat_chk$",
    r"^__strncat_chk$",
    r"^__stpcpy_chk$",
    r"^__read_chk$",
    r"^__xstat",
    r"^__fxstat",
    r"^__lxstat",
    r"^__xmknod",
    r"^secure_getenv$",
    r"^__res_",
    r"^getaddrinfo_a$",
    r"^__cxa_thread_atexit_impl$",
    r"^__error$",
    r"^__poll_chk$",
    r"^__ppoll_chk$",
    r"^__fdelt_chk$",
    r"^__getlogin_r_chk$",
    r"^__ttyname_r_chk$",
]
GLIBC_ONLY_RE = [re.compile(p) for p in GLIBC_ONLY_PATTERNS]

ALLOWED_RUNTIME_LIBS = {
    "libc.so", "libc++_shared.so", "libm.so", "libdl.so", "libpthread.so",
    "librt.so", "libunwind.so", "libz.so",
}

QT_LIB_RE = re.compile(r"^(libQt6[A-Za-z0-9_]*\.so)(\.\d+)?$")


def run(cmd):
    return subprocess.run(cmd, capture_output=True, text=True)


def sha256_file(path):
    h = hashlib.sha256()
    with open(path, "rb") as f:
        for blk in iter(lambda: f.read(4 * 1024 * 1024), b""):
            h.update(blk)
    return h.hexdigest()


def nm_dynamic_symbols(nm, path: Path, defined: bool):
    """Return (symbols, weak_symbols) from llvm-nm -D --[un]defined-only."""
    flag = "--defined-only" if defined else "--undefined-only"
    p = run([str(nm), "-D", flag, str(path)])
    syms, weak = set(), set()
    if p.returncode != 0:
        return syms, weak
    for line in p.stdout.splitlines():
        parts = line.split()
        if not parts:
            continue
        if len(parts) == 1:
            # undefined: "                 U symbol" -> symbol is parts[0]
            syms.add(parts[0].split("@")[0])
            continue
        typ = parts[-2] if len(parts) >= 3 else parts[0]
        name = parts[-1].split("@")[0]
        if defined:
            if typ in ("T", "W", "D", "B", "R", "V", "i", "u", "t", "d", "b", "r", "v"):
                if typ in ("W", "V", "w", "v"):
                    weak.add(name)
                syms.add(name)
        else:
            if typ in ("w", "v"):
                weak.add(name)
            syms.add(name)
    return syms, weak


def find_libcxx_shared(ndk: Path):
    candidates = [
        ndk / "llvm" / "lib" / "aarch64-linux-ohos" / "c++" / "libc++_shared.so",
        ndk / "llvm" / "lib" / "aarch64-linux-ohos" / "libc++_shared.so",
        ndk / "sysroot" / "usr" / "lib" / "aarch64-linux-ohos" / "libc++_shared.so",
    ]
    for c in candidates:
        if c.exists():
            return c
    return None


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--ndk", default=os.environ.get("OHOS_NDK_ROOT", ""),
                    help="OpenHarmony NDK dir (contains llvm/ and sysroot/)")
    ap.add_argument("--artifacts", nargs="*", default=[], help="ELF files or directories to check")
    ap.add_argument("--report", default="", help="Write a markdown report to this path")
    a = ap.parse_args()

    if not a.ndk or not Path(a.ndk).is_dir():
        print("ERROR: --ndk / OHOS_NDK_ROOT must point to the OpenHarmony NDK directory", file=sys.stderr)
        return 2
    ndk = Path(a.ndk)
    readelf = ndk / "llvm" / "bin" / "llvm-readelf"
    nm = ndk / "llvm" / "bin" / "llvm-nm"
    sysroot_lib_dir = ndk / "sysroot" / "usr" / "lib" / "aarch64-linux-ohos"

    have_sysroot = sysroot_lib_dir.is_dir()
    sysroot_syms = set()
    sysroot_lib_names = set()
    if have_sysroot:
        libs = sorted(sysroot_lib_dir.glob("*.so*"))
        sysroot_lib_names = {l.name for l in libs}
        for lib in libs:
            s, _ = nm_dynamic_symbols(nm, lib, defined=True)
            sysroot_syms |= s
        print(f"sysroot lib dir: {sysroot_lib_dir} ({len(libs)} libs, {len(sysroot_syms)} defined symbols)")

    libcxx = find_libcxx_shared(ndk)
    libcxx_syms = set()
    if libcxx:
        libcxx_syms, _ = nm_dynamic_symbols(nm, libcxx, defined=True)
        print(f"libc++_shared.so: {libcxx} ({len(libcxx_syms)} defined symbols)")
    else:
        print("WARNING: libc++_shared.so not found in NDK; libc++ symbols will be reported missing")

    files = []
    for item in a.artifacts:
        p = Path(item)
        if p.is_dir():
            for f in sorted(p.rglob("*.so*")):
                if f.is_file() and not f.is_symlink():
                    files.append(f)
        elif p.is_file():
            files.append(p)
    if not files:
        print("No artifacts to check", file=sys.stderr)
        return 2

    # First pass: collect headers, SONAMEs and defined symbols of all artifacts.
    results = []
    defs_by_soname = {}
    for f in files:
        hdr = run([str(readelf), "-h", str(f)])
        dyn = run([str(readelf), "-d", str(f)])
        etype = ""
        m = re.search(r"Type:\s+(\S+)", hdr.stdout)
        if m:
            etype = m.group(1)
        soname = f.name
        for line in dyn.stdout.splitlines():
            mm = re.search(r"\(SONAME\).*\[(.*)\]", line)
            if mm:
                soname = mm.group(1)
        dsyms, _ = nm_dynamic_symbols(nm, f, defined=True)
        defs_by_soname[soname] = dsyms
        if f.name != soname:
            defs_by_soname[f.name] = dsyms
        results.append({"path": f, "etype": etype, "soname": soname, "header": hdr.stdout})

    failed = False
    for r in results:
        f = r["path"]
        hdr = r["header"]
        dyn = run([str(readelf), "-d", str(f)])
        needed = []
        for line in dyn.stdout.splitlines():
            mm = re.search(r"\(NEEDED\).*\[(.*)\]", line)
            if mm:
                needed.append(mm.group(1))

        res = {
            "path": str(f),
            "name": f.name,
            "size": f.stat().st_size,
            "sha256": sha256_file(f),
            "soname": r["soname"],
            "etype": r["etype"],
            "needed": needed,
            "needed_missing": [],
            "problems": [],
            "glibc_only": [],
            "undefined_missing": [],
            "undefined_count": 0,
            "undefined_from_qtsiblings": 0,
            "undefined_from_libcxx": 0,
        }

        is_exe = "EXEC" in r["etype"]
        header_ok = ("ELF64" in hdr and "AArch64" in hdr and ("DYN" in r["etype"] or is_exe))
        res["header_ok"] = header_ok
        if not header_ok:
            res["problems"].append(f"unexpected ELF header/type: {r['etype']}")

        for need in needed:
            if need in ALLOWED_RUNTIME_LIBS:
                continue
            if have_sysroot and need in sysroot_lib_names:
                continue
            if need in defs_by_soname:          # sibling artifact (libQt6Core.so.6, ...)
                continue
            if QT_LIB_RE.match(need):           # Qt libraries not part of this artifact set
                continue
            res["needed_missing"].append(need)

        undef, weak = nm_dynamic_symbols(nm, f, defined=False)
        # Sibling defined symbols reachable through DT_NEEDED
        sibling_syms = set()
        for need in needed:
            sibling_syms |= defs_by_soname.get(need, set())
        own_syms = defs_by_soname.get(r["soname"], set())

        res["undefined_count"] = len(undef)
        for sym in sorted(undef):
            if sym in sysroot_syms or sym in own_syms:
                continue
            if sym in sibling_syms:
                res["undefined_from_qtsiblings"] += 1
                continue
            if sym in libcxx_syms:
                res["undefined_from_libcxx"] += 1
                continue
            if any(rx.match(sym) for rx in GLIBC_ONLY_RE):
                res["glibc_only"].append(sym)
            if sym in weak:
                continue  # weak undefined symbols may stay unresolved
            res["undefined_missing"].append(sym)

        if res["needed_missing"]:
            res["problems"].append(f"NEEDED libraries missing: {res['needed_missing']}")
        if res["glibc_only"]:
            res["problems"].append(f"glibc-only symbols present: {res['glibc_only']}")
        if res["undefined_missing"]:
            res["problems"].append(f"unresolved non-weak undefined symbols: {res['undefined_missing']}")

        results[results.index(r)] = res
        status = "OK" if not res["problems"] else "FAIL"
        print(f"[{status}] {f.name}: {r['etype']} soname={res['soname']} size={res['size']} "
              f"needed={res['needed']} undef={res['undefined_count']} "
              f"(from libc++={res['undefined_from_libcxx']}, from Qt siblings={res['undefined_from_qtsiblings']}) "
              f"glibc_only={len(res['glibc_only'])} unresolved={len(res['undefined_missing'])}")
        for prob in res["problems"]:
            failed = True
            print(f"    - {prob}")

    if a.report:
        lines = ["# OpenHarmony ELF artifact audit", "",
                 f"- NDK: `{ndk}`",
                 f"- sysroot libs: `{sysroot_lib_dir}`",
                 f"- sysroot defined dynamic symbols: {len(sysroot_syms)}",
                 f"- libc++_shared.so: `{libcxx}` ({len(libcxx_syms)} defined dynamic symbols)", "",
                 "| File | Type | Size | SONAME | NEEDED | Undefined | from libc++ | from Qt | glibc-only | unresolved | Result |",
                 "|---|---|---|---|---|---|---|---|---|---|---|"]
        for r in results:
            res = "OK" if not r["problems"] else "FAIL"
            lines.append(f"| `{r['name']}` | {r['etype']} | {r['size']} | `{r['soname']}` | "
                         f"{', '.join('`'+n+'`' for n in r['needed'])} | {r['undefined_count']} | "
                         f"{r['undefined_from_libcxx']} | {r['undefined_from_qtsiblings']} | "
                         f"{len(r['glibc_only'])} | {len(r['undefined_missing'])} | {res} |")
        lines.append("")
        for r in results:
            lines.append(f"## `{r['name']}`")
            lines.append("")
            lines.append(f"- sha256: `{r['sha256']}`")
            lines.append(f"- ELF header OK (ELF64 / AArch64): {r['header_ok']}")
            lines.append(f"- GLIBC-only symbols: {r['glibc_only'] or 'none'}")
            lines.append(f"- Unresolved non-weak undefined symbols: {r['undefined_missing'] or 'none'}")
            lines.append("")
        Path(a.report).write_text("\n".join(lines), encoding="utf-8")
        print(f"Report written to {a.report}")

    return 1 if failed else 0


if __name__ == "__main__":
    sys.exit(main())
