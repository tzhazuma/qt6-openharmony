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
