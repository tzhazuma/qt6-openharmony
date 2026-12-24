#!/usr/bin/env python3
"""Audit cross-compiled OpenHarmony (aarch64-unknown-linux-ohos, musl) ELF artifacts.

Checks, for every ELF shared object passed on the command line (or found in --artifacts dirs):
  1. ELF header: ELF64, AArch64, DYN (shared object).
  2. DT_NEEDED entries resolve against the OpenHarmony sysroot stub libraries or are
     well-known runtime libraries (libc.so, libc++_shared.so, libm.so, ...).
  3. Undefined dynamic symbols: flags glibc-only symbols (__isoc99_*, __pthread_*,
     gnu_get_libc_version, dlmopen, ...) and symbols not exported by any OHOS sysroot
     library or the runtime set.
  4. Reports dynamic SONAME / size / sha256.

Exits non-zero when a hard problem is found (wrong ELF machine, unresolved non-weak
symbol, NEEDED missing from sysroot). Writes a markdown report when --report is given.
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
    "librt.so", "libunwind.so", "libclang_rt.builtins-aarch64-android.so",
}


def run(cmd, **kw):
    return subprocess.run(cmd, capture_output=True, text=True, **kw)


def sha256_file(path):
    h = hashlib.sha256()
    with open(path, "rb") as f:
        for blk in iter(lambda: f.read(4 * 1024 * 1024), b""):
            h.update(blk)
    return h.hexdigest()


def build_sysroot_symbol_set(nm, sysroot_lib_dir: Path):
    defined = set()
    libs = sorted(sysroot_lib_dir.glob("*.so*"))
    for lib in libs:
        p = run([str(nm), "-D", "--defined-only", str(lib)])
        if p.returncode != 0:
            continue
        for line in p.stdout.splitlines():
            parts = line.split()
            if len(parts) >= 3 and parts[1] in ("T", "W", "D", "B", "R", "V", "i", "u"):
                # nm output is: <addr> <type> <name>
                defined.add(parts[2].split("@")[0])
            elif len(parts) == 2 and parts[0] in ("T", "W", "D", "B", "R", "V"):
                defined.add(parts[1].split("@")[0])
    return defined


def check_elf(readelf, nm, path: Path, sysroot_lib_dir: Path, defined_syms, have_sysroot_dep):
    res = {
        "path": str(path),
        "size": path.stat().st_size,
        "sha256": sha256_file(path),
        "problems": [],
        "needed": [],
        "needed_missing": [],
        "undefined_count": 0,
        "undefined_missing": [],
        "glibc_only": [],
    }

    hdr = run([str(readelf), "-h", str(path)])
    res["header_ok"] = ("ELF64" in hdr.stdout and "AArch64" in hdr.stdout and "DYN" in hdr.stdout)
    if not res["header_ok"]:
        res["problems"].append("ELF header is not ELF64/AArch64/DYN")

    dyn = run([str(readelf), "-d", str(path)])
    soname = None
    for line in dyn.stdout.splitlines():
        m = re.search(r"\(SONAME\).*\[(.*)\]", line)
        if m:
            soname = m.group(1)
        m = re.search(r"\(NEEDED\).*\[(.*)\]", line)
        if m:
            res["needed"].append(m.group(1))
    res["soname"] = soname

    for need in res["needed"]:
        if need in ALLOWED_RUNTIME_LIBS:
            continue
        if have_sysroot_dep and (sysroot_lib_dir / need).exists():
            continue
        if need.startswith("libQt6"):
            continue
        res["needed_missing"].append(need)

    und = run([str(nm), "-D", "--undefined-only", str(path)])
    weak_syms = set()
    undef = set()
    for line in und.stdout.splitlines():
        parts = line.split()
        if not parts:
            continue
        if len(parts) == 2 and parts[0] in ("w", "v"):
            weak_syms.add(parts[1])
            continue
        sym = parts[-1]
        if parts[0] in ("U",):
            undef.add(sym.split("@")[0])
        elif parts[0] in ("w", "v"):
            weak_syms.add(sym.split("@")[0])
    res["undefined_count"] = len(undef)
    for sym in sorted(undef):
        if any(r.match(sym) for r in GLIBC_ONLY_RE):
            res["glibc_only"].append(sym)
        if have_sysroot_dep and sym not in defined_syms:
            res["undefined_missing"].append(sym)

    if res["needed_missing"]:
        res["problems"].append(f"NEEDED libraries missing from sysroot: {res['needed_missing']}")
    if res["glibc_only"]:
        res["problems"].append(f"glibc-only symbols present: {res['glibc_only']}")
    if res["undefined_missing"]:
        res["problems"].append(f"undefined non-weak symbols not in OHOS sysroot libs: {res['undefined_missing']}")
    return res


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

    have_sysroot_dep = sysroot_lib_dir.is_dir()
    defined = build_sysroot_symbol_set(nm, sysroot_lib_dir) if have_sysroot_dep else set()
    print(f"sysroot lib dir: {sysroot_lib_dir} ({len(list(sysroot_lib_dir.glob('*.so*')))} libs, {len(defined)} defined symbols)")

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

    results = []
    failed = False
    for f in files:
        r = check_elf(readelf, nm, f, sysroot_lib_dir, defined, have_sysroot_dep)
        results.append(r)
        status = "OK" if not r["problems"] else "FAIL"
        print(f"[{status}] {f.name}: soname={r['soname']} needed={r['needed']} undef={r['undefined_count']} "
              f"glibc_only={len(r['glibc_only'])} missing={len(r['undefined_missing'])}")
        for prob in r["problems"]:
            failed = True
            print(f"    - {prob}")

    if a.report:
        lines = ["# OpenHarmony ELF artifact audit", "",
                 f"- NDK: `{ndk}`",
                 f"- sysroot libs: `{sysroot_lib_dir}`",
                 f"- sysroot defined dynamic symbols: {len(defined)}", "",
                 "| File | Size | SONAME | NEEDED | Undefined | glibc-only | Missing | Result |",
                 "|---|---|---|---|---|---|---|---|"]
        for r in results:
            res = "OK" if not r["problems"] else "FAIL"
            lines.append(f"| `{Path(r['path']).name}` | {r['size']} | `{r['soname']}` | "
                         f"{', '.join('`'+n+'`' for n in r['needed'])} | {r['undefined_count']} | "
                         f"{len(r['glibc_only'])} | {len(r['undefined_missing'])} | {res} |")
        lines.append("")
        for r in results:
            lines.append(f"## `{Path(r['path']).name}`")
            lines.append("")
            lines.append(f"- sha256: `{r['sha256']}`")
            lines.append(f"- GLIBC-only symbols: {r['glibc_only'] or 'none'}")
            lines.append(f"- Undefined symbols not in OHOS sysroot libs: {r['undefined_missing'] or 'none'}")
            lines.append("")
        Path(a.report).write_text("\n".join(lines), encoding="utf-8")
        print(f"Report written to {a.report}")

    return 1 if failed else 0


if __name__ == "__main__":
    sys.exit(main())
