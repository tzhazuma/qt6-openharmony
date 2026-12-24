# Notices and source references

This project produces a port patch (`patches/qtbase-6.8.3-ohos.patch`) against upstream
Qt `qtbase` 6.8.3 and a small set of helper scripts. It does not redistribute Qt source in
this repository; the patch is designed to be applied to the official Qt 6.8.3 release.

## Qt (qtbase 6.8.3)

- Project: https://www.qt.io / https://code.qt.io/cgit/qt/qtbase.git / https://github.com/qt/qtbase
- Tag: `v6.8.3` (annotated tag `4606ef4436469d631d8f15f5a312c9af206ecc43`,
  commit `c07c2d5a527a644d36e7853d55132ae38921682f`)
- Official tarball: `qtbase-everywhere-src-6.8.3.tar.xz`, md5 `540e9665dbfd9a2cf98e6e4b4aa4bb98`
  (from `https://download.qt.io/official_releases/qt/6.8/6.8.3/submodules/md5sums.txt`)
- GitHub tag tarball: `https://github.com/qt/qtbase/archive/refs/tags/v6.8.3.tar.gz`,
  sha256 `cea5c8f2c20d9cbd684f8a402721e63b87a2886e906f6ec7e0f7e1ff69c83206`
- License: LGPL-3.0-only / GPL-2.0-only / GPL-3.0-only / commercial. Modified Qt files
  keep their original copyright and SPDX headers.

## OpenHarmony SIG Qt (reference only, Apache-2.0)

- Repository: https://gitcode.com/openharmony-sig/qt (formerly https://gitee.com/openharmony-sig/qt),
  commit `717dc7b` (shallow clone `master`), license: Apache License 2.0.
- Files consulted: `patch/v6.5.6/qtbase.patch` (Qt 6.5.6 OHOS port including
  `mkspecs/ohos-clang/*`, `src/plugins/platforms/openharmony/*`), `patch/v5.15.12/qtbase.patch`,
  `patch/v5.15.17/qtbase.patch`, `script/configure.json`, `script/build_qt/qt6_build.py`,
  `script/build_qt/config.py`.
- Used to understand OpenHarmony integration mechanisms: XComponent callbacks
  (`OH_NativeXComponent_Callback`, `OnSurfaceCreated/Changed/Destroyed`, `DispatchTouchEvent`),
  the use of `OHNativeWindow` from the callback `window` pointer, `OH_NativeVSync`,
  host-then-cross two-stage Qt 6 build, and which OHOS NDK libraries expose which APIs.
- No code from this repository is copied into the patch; the Qt 6.8.3 QPA plugin in
  `src/plugins/platforms/ohos/` is written against the Qt 6.8.3 QPA headers and the public
  OpenHarmony NDK headers.

## Qt upstream OHOS platform plugin (reference only)

- Repository: https://github.com/qt/qtbase, branch `6.12` / `dev`:
  `src/plugins/platforms/ohos/` (files such as `qohoseglplatformcontext.cpp`,
  `qohoseventdispatcher.cpp`, `render/qohosegl.cpp`, `qohosplatformnativeinterface.h`)
  and `src/gui/platform/ohos/`.
- License: Qt commercial / LGPL-3.0-only / GPL-2.0-only / GPL-3.0-only.
- Used as a reference for how Qt's own OHOS plugin creates EGL window surfaces on an
  `OHNativeWindow` (`eglCreateWindowSurface`), bases its event dispatcher on
  `QUnixEventDispatcherQPA`, and uses `nativeResourceForWindow`. The plugin here is a
  substantially smaller Qt 6.8-compatible implementation (no NAPI/ArkTS runtime glue, no
  ArkUI node embedding) and uses Qt 6.8.3's QPA API only.

## OpenHarmony 5.0.0-Release SDK

- Public SDK: `https://mirrors.huaweicloud.com/openharmony/os/5.0.0-Release/ohos-sdk-windows_linux-public.tar.gz`
  sha256 `f06a2a8ae38a3cf01c583557f5a4bb1e6e3626df975599aa71f4a59e9af70ecc`.
- NDK headers (`native_window/external_window.h`, `ace/xcomponent/native_interface_xcomponent.h`,
  `native_vsync/native_vsync.h`, `EGL/egl.h`, `native_buffer/native_buffer.h`, ...) are
  Apache-2.0 licensed by the OpenHarmony project; only public NDK APIs are called.

## Script provenance

- `scripts/setup_ohos_sdk.py` is a trimmed variant of
  `harmonyos-ports/scripts/setup_ohos_toolchain.py` from the author's own
  `harmonyos-ports` workspace (parallel range download + SHA-256 verification of the public
  OpenHarmony SDK), limited to the `native` component.
