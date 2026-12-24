#!/usr/bin/env python3
"""Verify a signed Qt 6.8.3 OpenHarmony demo HAP end-to-end.

Checks:
  * offline HAP signature via hap-sign-tool.jar verify-app (rc=0 + "verify-app success")
  * zip layout: ets/modules.abc present, libs/arm64-v8a/{libqtdemo.so, libQt6Core.so.6,
    libQt6Gui.so.6, libqohos.so, libc++_shared.so} present and ELF64 / AArch64
  * NEEDED closure across every packaged .so against packaged libs + OHOS sysroot libs
  * undefined non-weak symbol closure (scripts/verify_ohos_artifacts.py) for the Qt/demo
    libraries; libc++_shared.so is checked to be byte-identical to the stock NDK STL
  * sha256 of the .hap

Exit code 0 only when every check passes. Writes a markdown report when --report is given.
"""
import argparse
import hashlib
import json
import os
import re
import shutil
import subprocess
import sys
import zipfile
from pathlib import Path

EXPECTED_LIBS = [
    "libqtdemo.so",
    "libQt6Core.so.6",
    "libQt6Gui.so.6",
    "libqohos.so",
    "libc++_shared.so",
]
AUDITED_LIBS = ["libqtdemo.so", "libQt6Core.so.6", "libQt6Gui.so.6", "libqohos.so"]
# OHOS system libraries that the dynamic linker provides on-device. The NDK sysroot ships
# stub .so files for most of them; these are accepted in addition to sysroot matches.
KNOWN_SYSTEM_LIBS = {
    "libc.so", "libm.so", "libdl.so", "libpthread.so", "librt.so", "libunwind.so",
    "libz.so", "libEGL.so", "libGLESv2.so", "libnative_window.so", "libnative_vsync.so",
    "libace_ndk.z.so", "libace_napi.z.so", "libhilog_ndk.z.so", "libc++_shared.so",
    "libc++.so", "libvulkan.so", "libutils.z.so", "libwindow_ndk.z.so",
}


def run(cmd, timeout=300):
    p = subprocess.run(cmd, capture_output=True, text=True, timeout=timeout)
    return p.returncode, (p.stdout or "") + (p.stderr or "")


def sha256_file(path: Path) -> str:
    h = hashlib.sha256()
    with open(path, "rb") as f:
        for blk in iter(lambda: f.read(1024 * 1024), b""):
            h.update(blk)
    return h.hexdigest()


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--hap", required=True)
    ap.add_argument("--ndk", default=os.environ.get("OHOS_NDK_ROOT", ""))
    ap.add_argument("--jar", default="")
    ap.add_argument("--work", required=True, help="directory for extraction + scratch files")
    ap.add_argument("--report", default="")
    ap.add_argument("--expect-sha256", default="", help="optional expected sha256 of the HAP")
    a = ap.parse_args()

    hap = Path(a.hap).resolve()
    ndk = Path(a.ndk).resolve()
    work = Path(a.work).resolve()
    work.mkdir(parents=True, exist_ok=True)
    readelf = ndk / "llvm" / "bin" / "llvm-readelf"
    sysroot_lib_dir = ndk / "sysroot" / "usr" / "lib" / "aarch64-linux-ohos"
    sysroot_lib_names = {p.name for p in sysroot_lib_dir.glob("*.so*")} if sysroot_lib_dir.is_dir() else set()
    stock_libcxx = ndk / "llvm" / "lib" / "aarch64-linux-ohos" / "libc++_shared.so"

    lines = []
    problems = []

    def log(msg):
        print(msg, flush=True)
        lines.append(msg)

    log(f"# Qt 6.8.3 OpenHarmony demo HAP verification")
    log("")
    log(f"- HAP: `{hap}`")
    log(f"- size: {hap.stat().st_size} bytes")
    hap_sha = sha256_file(hap)
    log(f"- sha256: `{hap_sha}`")
    if a.expect_sha256 and a.expect_sha256.lower() != hap_sha:
        problems.append(f"sha256 mismatch: expected {a.expect_sha256}, got {hap_sha}")
        log(f"- EXPECTED sha256: `{a.expect_sha256}` -> MISMATCH")
    log("")

    # 1. signature verification
    if a.jar:
        chain = work / "verify-chain.cer"
        prof = work / "verify-profile-out.p7b"
        rc, out = run(["java", "-jar", a.jar, "verify-app", "-inFile", str(hap),
                       "-outCertChain", str(chain), "-outProfile", str(prof)], timeout=180)
        ok = rc == 0 and "verify-app success" in out and "Verify success" in out
        log(f"- signature: hap-sign-tool verify-app rc={rc} -> {'OK' if ok else 'FAIL'}")
        for ln in out.splitlines():
            if "Digest verify result" in ln or "verify-app" in ln or "Verify success" in ln:
                log(f"  - `{ln.strip()}`")
        if not ok:
            problems.append("hap-sign-tool verify-app failed")
    else:
        log("- signature: skipped (no --jar)")
    log("")

    # 2. extract
    extract = work / "extract"
    if extract.exists():
        shutil.rmtree(extract)
    extract.mkdir(parents=True)
    with zipfile.ZipFile(hap) as z:
        names = z.namelist()
        z.extractall(extract)
    log(f"- zip entries: {len(names)}")

    modules_abc = extract / "ets" / "modules.abc"
    if modules_abc.is_file() and modules_abc.stat().st_size > 0:
        log(f"- ets/modules.abc: present ({modules_abc.stat().st_size} bytes) OK")
    else:
        problems.append("ets/modules.abc missing")
        log("- ets/modules.abc: MISSING")

    libdir = extract / "libs" / "arm64-v8a"
    present = sorted(p.name for p in libdir.iterdir()) if libdir.is_dir() else []
    log(f"- libs/arm64-v8a: {', '.join('`' + n + '`' for n in present)}")
    for want in EXPECTED_LIBS:
        if want not in present:
            problems.append(f"missing packaged library: {want}")
            log(f"  - MISSING: `{want}`")

    # 3. ELF headers + NEEDED closure
    needed_map = {}
    for name in present:
        p = libdir / name
        rc, out = run([str(readelf), "-h", str(p)])
        is_elf64 = "ELF64" in out
        is_aarch64 = "AArch64" in out
        if not (is_elf64 and is_aarch64):
            problems.append(f"{name}: not ELF64 AArch64")
        rc, dyn = run([str(readelf), "-d", str(p)])
        needed = re.findall(r"\(NEEDED\).*\[(.*?)\]", dyn)
        needed_map[name] = needed
        missing = []
        for n in needed:
            if n in present or n in sysroot_lib_names or n in KNOWN_SYSTEM_LIBS:
                continue
            missing.append(n)
        status = "OK" if (is_elf64 and is_aarch64 and not missing) else "FAIL"
        log(f"  - `{name}`: ELF64={is_elf64} AArch64={is_aarch64} NEEDED=[{', '.join(needed)}] "
            f"unpackaged-non-system={missing or 'none'} -> {status}")
        if missing:
            problems.append(f"{name}: unpackaged non-system NEEDED: {missing}")

    # 4. undefined symbol closure for Qt/demo libs via verify_ohos_artifacts.py
    audit_script = Path(__file__).resolve().parent / "verify_ohos_artifacts.py"
    audit_report = work / "elf-audit.md"
    audit_targets = [str(libdir / n) for n in AUDITED_LIBS if (libdir / n).is_file()]
    rc, out = run([sys.executable, str(audit_script), "--ndk", str(ndk),
                   "--artifacts", *audit_targets, "--report", str(audit_report)], timeout=300)
    for ln in out.splitlines():
        if ln.startswith("[") or "unresolved" in ln or "sysroot lib dir" in ln:
            log(f"  - {ln}")
    log(f"- undefined-symbol audit (scripts/verify_ohos_artifacts.py) rc={rc} -> {'OK' if rc == 0 else 'FAIL'}")
    if rc != 0:
        problems.append("verify_ohos_artifacts.py reported problems")
    log("")

    # 5. libc++_shared.so must be the stock NDK STL
    lcxx = libdir / "libc++_shared.so"
    if lcxx.is_file() and stock_libcxx.is_file():
        s1, s2 = sha256_file(lcxx), sha256_file(stock_libcxx)
        ok = s1 == s2
        log(f"- libc++_shared.so == stock NDK STL: {'OK' if ok else 'DIFFERENT'} (`{s1}`)")
        if not ok:
            problems.append("libc++_shared.so differs from stock NDK libc++_shared.so")
        log("")

    log(f"## Result: {'PASS' if not problems else 'FAIL'}")
    for p in problems:
        log(f"- PROBLEM: {p}")

    if a.report:
        Path(a.report).write_text("\n".join(lines) + "\n", encoding="utf-8")
        print(f"report written to {a.report}")
    print(json.dumps({"hap": str(hap), "size": hap.stat().st_size, "sha256": hap_sha,
                      "libs": present, "result": "PASS" if not problems else "FAIL",
                      "problems": problems}))
    return 0 if not problems else 1


if __name__ == "__main__":
    sys.exit(main())
