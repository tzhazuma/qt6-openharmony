# Qt 6.8.3 OpenHarmony (OHOS) QPA port

Bringing upstream Qt **6.8.3** (`qtbase`) to OpenHarmony 5.0 (API 12) for
`aarch64-unknown-linux-ohos` (musl, OHOS NDK Clang 15) by adding a compact `ohos` platform
plugin (QPA) plus the minimal `qtbase` integration needed to configure/build it.

This repository is a patch bundle + cross-compilation CI, modelled on the public
OpenHarmony SIG Qt port (Qt 5.15.x / 6.5.6 patches) and Qt's upstream OHOS platform
plugin that landed in Qt 6.12. It is an **independent, clean-room-style adaptation to the
Qt 6.8.3 QPA API** — no proprietary Huawei/Qt commercial code is used.

## Status

| Item | State |
|---|---|
| Patch against pristine `qtbase` v6.8.3 | `patches/qtbase-6.8.3-ohos.patch` — `git apply --check` clean on tag `v6.8.3` (`c07c2d5a527a644d36e7853d55132ae38921682f`) |
| QPA plugin source (self-contained, reviewable) | `src/ohos-qpa/` (mirrored inside the patch as `src/plugins/platforms/ohos/`) |
| CI cross-build (`libQt6Core`, `libQt6Gui`, `libqohos.so`) | see workflow `Build qtbase 6.8.3 for OpenHarmony (aarch64)` and `docs/qt683-build-report.md` |
| Device / emulator runtime test | **not done** — this work verifies cross-compilation and linking only (see *Scope and limitations*) |
| GitHub Release | `qtbase-6.8.3-ohos-patches-v1` (patch bundle, build script, cross-built `.so`, `SHA256SUMS.txt`, ELF audit) |

## Sources and references

Upstream / reference material used while designing the port (all public):

| Source | What was used |
|---|---|
| `qt/qtbase` tag `v6.8.3` (`c07c2d5a527a644d36e7853d55132ae38921682f`) | Base source, QPA interfaces (`src/gui/kernel/qplatform*.h`, `qeglplatformcontext_p.h`, `qfreetypefontdatabase_p.h`), reference plugins `minimal`, `offscreen`, `android`, `linuxfb` |
| [OpenHarmony SIG Qt](https://gitcode.com/openharmony-sig/qt) (archived Gitee: `openharmony-sig/qt`), commit `717dc7b` | Approach and OHOS concepts: `patch/v6.5.6/qtbase.patch` (Qt 6.5.6 OHOS port: `mkspecs/ohos-clang`, `src/plugins/platforms/openharmony/`, XComponent/NativeWindow handling), `patch/v5.15.12/qtbase.patch`, `patch/v5.15.17/qtbase.patch`, `script/build_qt/qt6_build.py` (host-then-cross two-stage build), `script/configure.json` |
| `qt/qtbase` `6.12` / `dev`: `src/plugins/platforms/ohos/` and `src/gui/platform/ohos/` | Upstream OHOS QPA plugin reference (`qohoseglplatformcontext`, `qohoseventdispatcher`, EGL window surface creation on `OHNativeWindow`, CMake plugin layout) |
| OpenHarmony 5.0.0-Release SDK (public) | `native` component: Clang 15.0.4 `aarch64-unknown-linux-ohos` toolchain, musl sysroot, NDK headers & stub libs (`libEGL.so`, `libGLESv2.so`, `libGLESv3.so`, `libnative_window.so`, `libace_ndk.z.so`, `libnative_vsync.so`, `libhilog_ndk.z.so`) |

Details and license notes: see [NOTICE.md](NOTICE.md).

## What the patch does

`patches/qtbase-6.8.3-ohos.patch` applies cleanly with `git apply` to pristine `qtbase`
6.8.3 and contains:

**New files**

- `src/plugins/platforms/ohos/` — the `ohos` QPA plugin (`libqohos.so`):
  - `CMakeLists.txt`, `ohos.json`, `main.cpp` — plugin registration (`QOhosIntegrationPlugin`, key `"ohos"`), links `EGL::EGL` + `native_window`, `ace_ndk.z`, `native_vsync`, `hilog_ndk.z`.
  - `qohosintegration.{h,cpp}` — `QPlatformIntegration`: single screen, window/backing store/GL context/offscreen surface creation, font DB, clipboard, input context, services, theme, capabilities, EGL display bring-up (`eglGetDisplay(EGL_DEFAULT_DISPLAY)` + `eglInitialize` + `eglBindAPI(EGL_OPENGL_ES_API)`), input device registration and OHOS event translation.
  - `qohoswindow.{h,cpp}` — `QPlatformWindow` on an `OHNativeWindow`:
    - raster path: `OH_NativeWindow_NativeWindowRequestBuffer` → `OH_NativeWindow_GetBufferHandleFromNative` → `mmap`/copy → `OH_NativeWindow_NativeWindowFlushBuffer` (RGBA_8888, dirty region), abort on failure;
    - GL path: `eglCreateWindowSurface(display, config, (EGLNativeWindowType)OHNativeWindow*, {EGL_RENDER_BUFFER, EGL_BACK_BUFFER, EGL_NONE})`, recreated on surface resize;
    - surface lifecycle: `attachNativeWindow()` / `updateSurfaceSize()` / `detachNativeWindow()` driven by XComponent callbacks; `SET_BUFFER_GEOMETRY`/`SET_FORMAT` via `OH_NativeWindow_NativeWindowHandleOpt`;
    - vsync-synchronised `requestUpdate()` → `deliverUpdateRequest()`.
  - `qohosscreen.{h,cpp}` — `QPlatformScreen` (32-bit ARGB32_Premultiplied, DPI/DPR/refresh configurable via `-platform ohos:size=WxH,dpi=...,dpr=...,refresh=...`), minimal `QPlatformCursor`.
  - `qohosbackingstore.{h,cpp}` — raster `QPlatformBackingStore` (QImage + scroll + flush to `QOhosWindow::flushRaster`).
  - `qohoseglcontext.{h,cpp}` — `QOhosEGLContext : QEGLPlatformContext`; maps `QOhosWindow` to its EGL window surface, `QEGLPbuffer` to pbuffers.
  - `qohoseventdispatcher.{h,cpp}` — `QOhosEventDispatcher : QUnixEventDispatcherQPA` using `OH_NativeVSync_Create` / `OH_NativeVSync_RequestFrame` for frame callbacks that deliver UpdateRequests on the Qt thread (`QMetaObject::invokeMethod`), falling back to the Unix poll dispatcher.
  - `qohosfontdatabase.{h,cpp}` — `QOhosFontDatabase : QFreeTypeFontDatabase` using Qt's bundled FreeType; scans `/system/fonts` (overridable via `QT_QPA_FONTDIR`), including `*.ttc`.
  - `qohostheme.{h,cpp}` — minimal `QPlatformTheme` (HarmonyOS Sans / Fusion defaults, no native dialogs).
  - `qohosclipboard.{h,cpp}` — in-process clipboard via Qt's generic `QPlatformClipboard` storage.
  - `qohosinputcontext.{h,cpp}` — QPA input context stub (soft keyboard / IME bridge deferred).
  - `qohosservices.{h,cpp}` — `QPlatformServices` (`desktopEnvironment() == "OHOS"`, no URL launching).
  - `qohosnativeinterface.{h,cpp}` — `QPlatformNativeInterface` + exported C entry points:
    `qt_ohos_attach_xcomponent(OH_NativeXComponent*)`, `qt_ohos_detach_xcomponent()`, `qt_ohos_native_window()`.
  - `qohosxcomponent.{h,cpp}` — registers `OH_NativeXComponent_RegisterCallback` (OnSurfaceCreated/Changed/Destroyed, DispatchTouchEvent), mouse/hover, key and focus/blur callbacks; queries the surface size with `OH_NativeXComponent_GetXComponentSize`; converts `OH_NativeXComponent_TouchEvent` / `MouseEvent` / `KeyEvent` for Qt and hops to the Qt main thread when needed.
  - `qohoskeyconverter.{h,cpp}` — OHOS `KEY_*` → `Qt::Key` / text / modifiers.
- `mkspecs/linux-ohos-clang/` — `qmake.conf` and `qplatformdefs.h` for the `aarch64-unknown-linux-ohos` triple (used by `-xplatform linux-ohos-clang` for qmake companion files).

**Small integration changes to existing files**

- `cmake/QtPlatformSupport.cmake` — `qt_set01(OHOS ...)` from `CMAKE_C_COMPILER_TARGET`/`CMAKE_CXX_COMPILER_TARGET` matching `ohos`, or explicit `-DOHOS=ON`.
- `src/gui/CMakeLists.txt` — default QPA platform `ohos` when `OHOS` is set (also selectable with `-qpa ohos`).
- `src/plugins/platforms/CMakeLists.txt` — `if(OHOS) add_subdirectory(ohos)`.
- `src/corelib/global/qsystemdetection.h` — `Q_OS_OHOS` (and `Q_OS_LINUX`, since OHOS clang also defines `__linux__` and Qt's POSIX/Linux code paths apply).

## QPA plugin architecture

```
 ArkTS page (XComponent)
        │  native side: OH_NativeXComponent_GetNativeXComponent()
        ▼
 qt_ohos_attach_xcomponent()  ──► QOhosXComponent  (callbacks: surface, touch, mouse, key, focus)
                                        │  (posted to Qt main thread)
                                        ▼
                                 QOhosIntegration ── QOhosScreen
                                        │  ├─ QOhosWindow (OHNativeWindow; raster flush / EGL surface)
                                        │  ├─ QOhosBackingStore (QImage → NativeWindowBuffer)
                                        │  ├─ QOhosEGLContext : QEGLPlatformContext (libEGL/libGLESv2)
                                        │  ├─ QOhosEventDispatcher : QUnixEventDispatcherQPA + OH_NativeVSync
                                        │  ├─ QOhosFontDatabase : QFreeTypeFontDatabase (/system/fonts)
                                        │  ├─ QOhosTheme / QOhosClipboard / QOhosInputContext / QOhosServices
                                        │  └─ QOhosNativeInterface (nativeResourceFor* + C entry points)
```

Host glue usage (the application's native library that owns the XComponent):

```cpp
#include <qohosnativeinterface.h>   // from src/ohos-qpa/ (or your own extern "C" declaration)
// in the XComponent napi callback:
OH_NativeXComponent *component = OH_NativeXComponent_GetNativeXComponent(exportInstance);
qt_ohos_attach_xcomponent(component);   // exported by libqohos.so (the ohos QPA plugin)
```

## Building

### CI (recommended)

`.github/workflows/build-qtbase-ohos.yml` (ubuntu-latest, 240 min timeout):

1. downloads the public OpenHarmony 5.0.0-Release SDK (`native` component, SHA-256 verified, cached);
2. downloads `qtbase` v6.8.3 tarball (SHA-256 pinned), applies `patches/qtbase-6.8.3-ohos.patch`;
3. **Stage 1** — host build (x86_64 Linux) of qtbase Core+Gui+tools (`moc`, `rcc`, `qmake`, `qvkgen`, `qtpaths`, …) into `$WORK/host`;
4. **Stage 2** — cross build for `aarch64-unknown-linux-ohos` using `toolchains/ohos-aarch64-toolchain.cmake` and `-DQT_HOST_PATH=$WORK/host`, producing `libQt6Core.so.6.8.3`, `libQt6Gui.so.6.8.3`, `plugins/platforms/libqohos.so`;
5. compiles & links `tests/smoke` against the installed Qt;
6. audits every `.so` (and the smoke binary) with `scripts/verify_ohos_artifacts.py`: ELF64/AArch64/DYN, `DT_NEEDED` resolution against OHOS sysroot stubs, undefined symbol audit for glibc-only symbols;
7. uploads the `.so` bundle, ELF audit report and `SHA256SUMS.txt`.

### Locally (WSL/Linux)

```bash
export OHOS_NDK_ROOT=/path/to/ohos-sdk/native   # contains llvm/ and sysroot/
python3 scripts/setup_ohos_sdk.py --root /path/to/ohos-sdk   # or point OHOS_NDK_ROOT yourself
scripts/build-qtbase-ohos.sh --work .work --jobs "$(nproc)"
```

The script performs the same fetch → patch → host build → cross build → install sequence.
Exact configure flags used for the cross build:

```
configure -prefix .work/ohos -release -opensource -confirm-license
  -xplatform linux-ohos-clang
  -DCMAKE_TOOLCHAIN_FILE=toolchains/ohos-aarch64-toolchain.cmake
  -DQT_HOST_PATH=.work/host
  -qpa ohos -opengl es2
  -no-dbus -no-openssl
  -no-feature-network -no-feature-sql -no-feature-xml
  -no-widgets -no-feature-testlib -no-feature-printsupport
  -no-feature-eglfs -no-feature-linuxfb -no-xcb -no-feature-vulkan
  -no-feature-fontconfig -no-feature-glib -no-feature-icu -no-feature-cups
  -no-feature-libinput -no-feature-tslib -no-feature-mtdev
  -nomake examples -nomake tests
```

## Demo HAP: Qt 6.8.3 on the `ohos` QPA plugin

Release: **<https://github.com/tzhazuma/qt6-openharmony/releases/tag/qt6.8.3-ohos-demo-hap-v1>**
(`qt6.8.3-ohos-demo-hap-v1`, OpenHarmony 5.0.0 / API 12 stage-model HAP, bundle
`org.qtproject.qt6.ohos.demo`, version 6.8.3 / 60803).

| Release asset | Size (bytes) | SHA-256 |
|---|---:|---|
| `qt-6.8.3-qpa-ohos-arm64.hap` | 16,383,765 | `f8d5512631d0dd1c6e1694d6450c69099a9052b17ff6b49131333fb4767262e7` |
| `qtbase-6.8.3-ohos-devheaders.tar.gz` | 2,041,857 | `e11acd59cb435809be00d6a92e9a57535560f47309c70a0d2cae784a52c25b77` |
| `SHA256SUMS.txt` | 196 | `f03b63c0023bee471b436bb8997f9db7388421f757b6198c7ac3851ea8683fdf` |

`SHA256SUMS.txt` lists both binaries for `sha256sum -c`. The dev-headers tarball
(`include/` + `mkspecs/` from the verified cross-build prefix) is what the CI workflow uses
to compile the NAPI bridge against the runtime tarball from
[`qtbase-6.8.3-ohos-patches-v1`](https://github.com/tzhazuma/qt6-openharmony/releases/tag/qtbase-6.8.3-ohos-patches-v1).

### What is in the HAP

- `ets/modules.abc` — ArkTS page `Index.ets`: a full-screen
  `XComponent({ type: SURFACE, libraryname: 'qtdemo' })` plus an ArkUI overlay bar
  (Pause/Play, Add ball, Reset, Hue slider, Speed slider) wired to NAPI exports.
  `EntryAbility` calls `qtdemo.start(filesDir)` on the ArkUI main thread and then pumps the
  Qt event loop with a 16 ms `setInterval(() => qtdemo.pump())` (no blocking `exec()`).
- `libs/arm64-v8a/`:
  - `libqtdemo.so` (125,712 bytes) — NAPI bridge: stages `libqohos.so` under
    `<filesDir>/qtplugins/platforms/`, sets `QT_QPA_PLATFORM=ohos` /
    `QT_QPA_PLATFORM_PLUGIN_PATH`, `QCoreApplication::addLibraryPath()`, constructs
    `QGuiApplication` with `-platform ohos`, calls `qt_ohos_attach_xcomponent()` with the
    `OH_NativeXComponent` from the XComponent NAPI exports, and owns a `QWindow` subclass
    with `QSurface::RasterSurface` + `QBackingStore`.
  - `libQt6Core.so.6` (6,466,056) and `libQt6Gui.so.6` (8,153,416) — the cross-built Qt 6.8.3
    libraries with SONAME names matching `DT_NEEDED` (identical to the
    `qtbase-6.8.3-ohos-aarch64.tar.gz` assets).
  - `libqohos.so` (117,512, stripped by hvigor) — the `ohos` QPA platform plugin from
    `src/ohos-qpa/`.
  - `libc++_shared.so` (1,262,104) — stock NDK STL, byte-identical to
    `<NDK>/llvm/lib/aarch64-linux-ohos/libc++_shared.so`.

### How it renders

All UI is drawn by Qt: `QGuiApplication` → QPA plugin `ohos` → `QOhosXComponent`
(surface/touch/mouse/key callbacks registered on the `OH_NativeXComponent`) →
`QOhosWindow` (CPU-mapped `OHNativeWindowBuffer` via `OH_NativeWindow_NativeWindowRequestBuffer`
/ `NativeWindowFlushBuffer`) → `QOhosBackingStore` + `QPainter`. The demo scene
(`demo-app/entry/src/main/cpp/demo_scene.h`) paints gradients, a conical-gradient orb,
animated `QPainterPath` sparklines, a physics ball field, antialiased text, a live FPS
counter and Qt-drawn buttons/slider with `QPainter`; a 16 ms `QTimer` advances the scene and
flushes it through the backing store while `qtdemo.pump()` drives Qt's event loop. Touch
input arrives through the QPA plugin's XComponent callback → `QOhosIntegration::handleTouchEvent`
→ Qt touch → synthesized mouse events → `DemoWindow` hit-testing; the ArkUI overlay calls
`qtdemo.setHue()`, `setSpeed()`, `setPaused()`, `addBall()`, `reset()` to change the same
scene state.

**QtWidgets is not included.** The cross build was configured with `-no-widgets`, so this
first HAP uses **QtCore + QtGui only** (`QGuiApplication` + `QWindow` + `QBackingStore` +
`QPainter`). Widgets support would need a separate cross build with `-widgets`.

### Building / signing the demo HAP

- **CI**: `.github/workflows/build-qt-hap-demo.yml` (`workflow_dispatch`,
  `permissions: contents: write`; optional `publish=true` input uploads the rebuilt HAP
  and a refreshed `SHA256SUMS.txt` to the release). The workflow downloads
  `qtbase-6.8.3-ohos-aarch64.tar.gz` from `qtbase-6.8.3-ohos-patches-v1` and
  `qtbase-6.8.3-ohos-devheaders.tar.gz` from `qt6.8.3-ohos-demo-hap-v1`, sets up the public
  OpenHarmony 5.0.0 SDK + command-line-tools (`scripts/setup_ohos_toolchain.py`), then runs
  `scripts/build_demo_hap.sh` and `scripts/verify_demo_hap.py`.
- **Locally** (WSL/Linux):

  ```bash
  export QT_OHOS_PREFIX=/path/to/ohos-install   # include/, mkspecs/, lib/, plugins/platforms/
  export OHOS_SDK_ROOT=/path/to/ohos-sdk        # contains 12/{native,toolchains,ets,...}
  export HVIGORW=/path/to/command-line-tools/bin/hvigorw
  export JAVA_HOME=/usr/lib/jvm/java-21-openjdk-amd64
  bash scripts/build_demo_hap.sh                 # stages libs, builds libqtdemo.so, hvigorw assembleHap, signs
  python3 scripts/verify_demo_hap.py --hap dist/qt-6.8.3-qpa-ohos-arm64.hap \
      --ndk "$OHOS_SDK_ROOT/12/native" \
      --jar "$OHOS_SDK_ROOT/12/toolchains/lib/hap-sign-tool.jar" --work build/verify
  ```

  `scripts/build_demo_hap.sh` copies `libQt6Core.so.6.8.3` → `libQt6Core.so.6`,
  `libQt6Gui.so.6.8.3` → `libQt6Gui.so.6`, `plugins/platforms/libqohos.so` and the NDK
  `libc++_shared.so` into `demo-app/entry/libs/arm64-v8a/`, cross-compiles
  `demo-app/entry/src/main/cpp/napi_init.cpp` into `libqtdemo.so` with the NDK clang++
  (Core + Gui headers, `-Wl,-rpath,$ORIGIN`), runs
  `hvigorw assembleHap --mode module -p product=default -p buildMode=release`, and signs
  offline with `scripts/ohos_sign.py` (`signing/` public materials + `hap-sign-tool.jar`).

### Signing boundary

The HAP is signed offline with the **public OpenHarmony debug signing materials**
(`signing/OpenHarmony.p12`, the public root/sub CA and `UnsgnedReleasedProfileTemplate.json`;
bundle `org.qtproject.qt6.ohos.demo`). That is suitable for **OpenHarmony developer / test
devices** that trust the public OpenHarmony root CA. **Retail HarmonyOS NEXT devices require
a developer profile and certificate issued through Huawei's AppGallery Connect flow**; this
HAP is not signed for them and will not install on retail NEXT devices.

### Verification status

- **Verified** (on the asset downloaded back from the release URL, not just the local copy):
  - Local sha256 == GitHub API asset `digest` == `SHA256SUMS.txt` entry:
    `f8d5512631d0dd1c6e1694d6450c69099a9052b17ff6b49131333fb4767262e7` (16,383,765 bytes).
  - `hap-sign-tool.jar verify-app` → `verify-app success`, `Digest verify result: true`
    (SHA-256).
  - `ets/modules.abc` present (13,204 bytes); `libs/arm64-v8a/` contains `libqtdemo.so`,
    `libQt6Core.so.6`, `libQt6Gui.so.6`, `libqohos.so`, `libc++_shared.so` — all ELF64 AArch64.
  - NEEDED closure: **0** unpackaged non-system `DT_NEEDED` entries; `scripts/verify_ohos_artifacts.py`
    reports **0** unresolvable non-weak undefined symbols for all four Qt/demo libraries and
    0 glibc-only symbols; `libc++_shared.so` is byte-identical to the stock NDK STL.
- **CI reproducibility**: workflow run [51638762997](https://github.com/tzhazuma/qt6-openharmony/actions/runs/51638762997)
  (`.github/workflows/build-qt-hap-demo.yml`, `workflow_dispatch`, all steps green) downloaded
  the prebuilt Qt runtime + dev headers, set up the public OpenHarmony 5.0.0 SDK, rebuilt
  `libqtdemo.so` with the NDK clang, repackaged with `hvigorw assembleHap`, signed offline and
  ran `scripts/verify_demo_hap.py` on a clean `ubuntu-latest` runner (CI-built HAP:
  16,383,548 bytes, sha256 `012f1bfca6d442464a5bbc54c0517ebba29c346f0d354f0185f855c3798dfdb0`,
  verification PASS; uploaded as workflow artifact). The size/hash differ from the released
  asset only through zip/ArkTS packaging metadata; the released HAP was built from the same
  `demo-app/` sources at commit `3e2e4f8`.
- **Not tested on a physical device or emulator.** The XComponent surface hand-off, QPA
  raster flush, event pumping and touch routing have been compile/link/package-verified
  only; runtime behaviour on an OpenHarmony/HarmonyOS device has not been observed.

## Verification results

See [docs/qt683-build-report.md](docs/qt683-build-report.md) for the latest CI numbers
(build timings, exact flags, artifact sizes, ELF/NEEDED/undefined-symbol audit, checksums).

## Scope and limitations (honest list)

- **Verified**: the patch applies to pristine `qtbase` 6.8.3; the host stage builds; the
  cross build produces `libQt6Core`, `libQt6Gui` and `libqohos.so` for
  `aarch64-unknown-linux-ohos`; the installed Qt can be consumed by an OHOS cross
  CMake project; ELF headers, `DT_NEEDED` and undefined symbols are audited.
- **Not runtime-tested**: the plugin has not been executed on an OpenHarmony/HarmonyOS
  device or emulator in this work. Rendering (raster flush + EGL), vsync timing and input
  translation are implemented against the public NDK headers/stubs but unverified at runtime.
- **Single XComponent surface**: the plugin maps one ArkUI XComponent to the primary Qt
  window; additional Qt windows are tracked by Qt but share the same OHOS surface.
- **Not implemented**: soft keyboard / IME integration (needs OHOS IME/ArkUI text-input
  APIs beyond the NDK subset linked here), cross-app clipboard (pasteboard), native menus,
  dialogs, system tray, accessibility, drag & drop, Vulkan, widgets/network/sql/xml
  modules (disabled in this build; widgets can be enabled with `--enable-widgets`).
- **Input**: touch, mouse, hover and hardware key events are translated from the XComponent
  callbacks; stylus tilt, gestures and IME composition are not handled.
- **Fonts**: Qt's bundled FreeType is used (the public OHOS sysroot has no FreeType
  development files); `/system/fonts` is scanned at runtime.

## License and compliance

- Qt itself is licensed under LGPL-3.0 / GPL-2.0 / GPL-3.0 / commercial. All files added
  or modified by the patch keep Qt's SPDX header style; new files are offered under
  `LicenseRef-Qt-Commercial OR LGPL-3.0-only OR GPL-2.0-only OR GPL-3.0-only` (i.e.
  LGPLv3-or-later / GPLv2-or-later). No proprietary Qt commercial or Huawei source was used.
- This repository contains only patches (not Qt source). To build, you fetch Qt sources
  yourself from the official upstream. Redistributing binaries built from the patch
  (`libQt6Core.so`, `libQt6Gui.so`, `libqohos.so`) is done under LGPLv3; source code is the
  upstream Qt 6.8.3 tarball plus the patch in this repository (both publicly available).
- The OpenHarmony SIG Qt repository is Apache-2.0 licensed; it was consulted as a design
  reference (OHOS APIs/sequence), and no code was copied verbatim. See [NOTICE.md](NOTICE.md).
