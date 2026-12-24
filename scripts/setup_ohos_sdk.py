#!/usr/bin/env python3
"""Download the public OpenHarmony 5.0.0-Release SDK and lay out its native (NDK) component.

This is a trimmed variant of harmonyos-ports ``scripts/setup_ohos_toolchain.py`` that only
needs the ``native`` component (Clang 15 toolchain + musl sysroot + NDK stub libraries).

Output layout:
    <root>/sdk/native/llvm/bin/aarch64-unknown-linux-ohos-clang(++)
    <root>/sdk/native/sysroot/usr/include/...   (EGL/GLES/native_window/ace, ...)
    <root>/sdk/native/sysroot/usr/lib/aarch64-linux-ohos/...

Prints ``OHOS_NDK_ROOT=<path>`` on success. Uses parallel HTTP range requests with
byte-offset resume and verifies the SDK tarball SHA-256 before extraction.
"""
import argparse
import hashlib
import math
import os
import shutil
import subprocess
import sys
import threading
import time
from concurrent.futures import ThreadPoolExecutor
from pathlib import Path

SDK_URL = "https://mirrors.huaweicloud.com/openharmony/os/5.0.0-Release/ohos-sdk-windows_linux-public.tar.gz"
SDK_SHA256 = "f06a2a8ae38a3cf01c583557f5a4bb1e6e3626df975599aa71f4a59e9af70ecc"
SDK_SIZE = 2666450421
NATIVE_VERSION_DIR = "5.0.0.71-Release"


def log(msg):
    print(msg, flush=True)


def sha256_file(path):
    h = hashlib.sha256()
    with open(path, "rb") as f:
        for blk in iter(lambda: f.read(32 * 1024 * 1024), b""):
            h.update(blk)
    return h.hexdigest()


def download_parallel(dest: Path, workers: int):
    if dest.exists() and dest.stat().st_size == SDK_SIZE and sha256_file(dest) == SDK_SHA256:
        log("[sdk] tarball already present and sha256 OK, skipping download")
        return
    tmpdir = dest.parent / (dest.name + ".chunks")
    tmpdir.mkdir(parents=True, exist_ok=True)
    chunk = math.ceil(SDK_SIZE / workers)
    specs = [(i, i * chunk, min(SDK_SIZE - 1, (i + 1) * chunk - 1)) for i in range(workers)]
    stop_hb = threading.Event()

    def heartbeat():
        while not stop_hb.is_set():
            total = 0
            for i, _, _ in specs:
                p = tmpdir / f"part_{i:02d}"
                if p.exists():
                    total += p.stat().st_size
            log(f"[sdk] downloaded {total/1048576:.0f}/{SDK_SIZE/1048576:.0f} MiB ({total*100/SDK_SIZE:.1f}%)")
            stop_hb.wait(30)

    def fetch(spec):
        i, start, end = spec
        pf = tmpdir / f"part_{i:02d}"
        want = end - start + 1
        cur = pf.stat().st_size if pf.exists() else 0
        if cur > want:
            pf.unlink()
            cur = 0
        stall = 0
        while cur < want:
            abs_from = start + cur
            buf = tmpdir / f"part_{i:02d}.buf"
            buf.unlink(missing_ok=True)
            p = subprocess.run(
                ["curl", "-sS", "--connect-timeout", "20", "--max-time", "300",
                 "--range", f"{abs_from}-{end}", "-w", "%{http_code}", "-o", str(buf), SDK_URL],
                capture_output=True, text=True)
            code = (p.stdout or "").strip()[-3:]
            got = buf.stat().st_size if buf.exists() else 0
            if code == "200" and abs_from != start:
                # Server ignored the Range header: restart this chunk from 0.
                shutil.copyfile(buf, pf)
                buf.unlink(missing_ok=True)
                cur = pf.stat().st_size
                continue
            if got == 0:
                stall += 1
                if stall >= 12:
                    raise RuntimeError(f"chunk {i} stalled at {cur}/{want}: {p.stderr[-300:]}")
                time.sleep(5)
                continue
            stall = 0
            got = min(got, want - cur)
            with open(buf, "rb") as src, open(pf, "ab") as dst:
                remaining = got
                while remaining > 0:
                    b = src.read(min(4 * 1024 * 1024, remaining))
                    if not b:
                        break
                    dst.write(b)
                    remaining -= len(b)
            buf.unlink(missing_ok=True)
            cur = pf.stat().st_size
        if cur != want:
            raise RuntimeError(f"chunk {i} size mismatch {cur} != {want}")

    hb = threading.Thread(target=heartbeat, daemon=True)
    hb.start()
    t0 = time.time()
    try:
        with ThreadPoolExecutor(max_workers=workers) as ex:
            futs = [ex.submit(fetch, s) for s in specs]
            for f in futs:
                f.result()
    finally:
        stop_hb.set()
        hb.join(timeout=3)

    assembling = dest.with_suffix(".assembling")
    with open(assembling, "wb") as out:
        for i, _, _ in specs:
            with open(tmpdir / f"part_{i:02d}", "rb") as inp:
                shutil.copyfileobj(inp, out, length=16 * 1024 * 1024)
    os.replace(assembling, dest)
    got = sha256_file(dest)
    if got != SDK_SHA256:
        raise RuntimeError(f"SDK sha256 mismatch: {got} != {SDK_SHA256}")
    log(f"[sdk] tarball assembled and sha256 verified in {time.time()-t0:.0f}s")
    shutil.rmtree(tmpdir, ignore_errors=True)


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--root", default=".ohos-sdk", help="Output root directory")
    ap.add_argument("--workers", type=int, default=12)
    ap.add_argument("--skip-unpack", action="store_true", help="Only download tarball")
    a = ap.parse_args()

    root = Path(a.root).resolve()
    dl = root / "downloads"
    dl.mkdir(parents=True, exist_ok=True)
    marker = root / "native" / "llvm" / "bin" / "aarch64-unknown-linux-ohos-clang++"

    if marker.exists():
        log("[sdk] native toolchain already unpacked")
        log(f"OHOS_NDK_ROOT={root / 'native'}")
        return

    tarball = dl / "ohos-sdk-windows_linux-public.tar.gz"
    if not a.skip_unpack:
        download_parallel(tarball, a.workers)

        log("[sdk] extracting native component archive")
        pkgdir = root / "pkg"
        pkgdir.mkdir(parents=True, exist_ok=True)
        # The tarball contains linux/<component>-linux-x64-<version>.zip members.
        members = subprocess.run(["tar", "-tzf", str(tarball)], capture_output=True, text=True, check=True).stdout.splitlines()
        native_member = next(m for m in members if m.startswith("linux/native-linux-x64-") and m.endswith(".zip"))
        log(f"[sdk] member: {native_member}")
        subprocess.run(["tar", "-xzf", str(tarball), "-C", str(pkgdir), native_member], check=True)
        zip_path = pkgdir / native_member
        unzip_dir = root / "unpack-native"
        if unzip_dir.exists():
            shutil.rmtree(unzip_dir)
        unzip_dir.mkdir(parents=True)
        subprocess.run(["unzip", "-q", "-o", str(zip_path), "-d", str(unzip_dir)], check=True)
        zip_path.unlink()

        candidates = list(unzip_dir.rglob("oh-uni-package.json"))
        if not candidates:
            raise RuntimeError("oh-uni-package.json not found in native zip")
        native_dir = candidates[0].parent
        dst = root / "native"
        if dst.exists() or dst.is_symlink():
            shutil.rmtree(dst) if dst.is_dir() and not dst.is_symlink() else dst.unlink()
        shutil.move(str(native_dir), str(dst))
        shutil.rmtree(unzip_dir, ignore_errors=True)

        for sub in ("llvm/bin", "build-tools", "build"):
            p = dst / sub
            if p.exists():
                for f in p.rglob("*"):
                    if f.is_file():
                        f.chmod(f.stat().st_mode | 0o111)
        # Keep the tarball if it is cached by the caller; otherwise it can be removed to save space.
        if os.environ.get("REMOVE_SDK_TARBALL") == "1":
            tarball.unlink(missing_ok=True)

    if not marker.exists():
        raise RuntimeError(f"native toolchain missing after unpack: {marker}")
    log(f"OHOS_NDK_ROOT={root / 'native'}")


if __name__ == "__main__":
    sys.exit(main())
