# Qt 6.8.3 OpenHarmony cross-build report

- Upstream base: `qt/qtbase` tag `v6.8.3` (commit `c07c2d5a527a644d36e7853d55132ae38921682f`)
- Target: OpenHarmony 5.0 (API 12), `aarch64-unknown-linux-ohos` (musl libc), OHOS NDK Clang 15.0.4
- Green CI run: [Build qtbase 6.8.3 for OpenHarmony (aarch64) run 51524592467](https://github.com/tzhazuma/qt6-openharmony/actions/runs/51524592467) (`conclusion: success`)
- Patch: `patches/qtbase-6.8.3-ohos.patch` (applies with `git apply` on pristine `qtbase` `v6.8.3`)

## Build pipeline (scripts/build-qtbase-ohos.sh)

Two-stage Qt cross build on `ubuntu-latest`:
1. Host stage: build native x86_64 host Qt Core/Gui + host tools (`moc`, `rcc`, `qmake`, `qtpaths`, cmake tools) from the same patched source (needed because `moc`/`rcc` must run on the build machine).
2. Cross stage: configure `qtbase` with `toolchains/ohos-aarch64-toolchain.cmake` and `mkspecs/linux-ohos-clang` (plus `ohos` mkspec mapping), pointing `QT_HOST_PATH` at stage 1 and `QT_QPA_DEFAULT_PLATFORM=ohos` / `-platform ohos`. Disabled non-essential modules (network/sql/xml/dbus/widgets/examples/tests) to keep CI time and memory bounded.
3. `scripts/verify_ohos_artifacts.py` audits ELF headers, `NEEDED` shared libraries, `libc++_shared.so` symbols, Qt sibling-library symbols, glibc-only symbols, and unresolved non-weak undefined symbols.

## CI ELF & symbol audit (from run 51524592467)

| File | Size | NEEDED | Undefined | from libc++ | from Qt | glibc-only | unresolved non-weak | Result |
|---|---|---|---|---|---|---|---|---|
| `libQt6Core.so` (`libQt6Core.so.6.8.3`) | 8,413,208 | `libz.so`, `libc++_shared.so`, `libc.so` | 314 | 76 | 0 | 0 | 0 | OK |
| `libQt6Gui.so` (`libQt6Gui.so.6.8.3`) | 10,449,096 | `libGLESv2.so`, `libEGL.so`, `libQt6Core.so.6`, `libz.so`, `libc++_shared.so`, `libc.so` | 1199 | 18 | 1061 | 0 | 0 | OK |
| `libqohos.so` (`plugins/platforms/libqohos.so`) | 200,672 | `libEGL.so`, `libnative_window.so`, `libace_ndk.z.so`, `libnative_vsync.so`, `libhilog_ndk.z.so`, `libQt6Gui.so.6`, `libQt6Core.so.6`, `libGLESv2.so`, `libc++_shared.so`, `libc.so` | 381 | 9 | 329 | 0 | 0 | OK |
| `smoke` (link check executable, built & linked on CI) | 23,272 | `libQt6Gui.so.6`, `libQt6Core.so.6`, `libGLESv2.so`, `libEGL.so`, `libc++_shared.so`, `libc.so` | 47 | 4 | 36 | 0 | 0 | OK |

## Archive contents of `qtbase-6.8.3-ohos-aarch64.tar.gz`

- `lib/libQt6Core.so.6.8.3`
- `lib/libQt6Gui.so.6.8.3`
- `plugins/platforms/libqohos.so`

Note: deploy alongside OpenHarmony NDK's `libc++_shared.so` (in `$OHOS_SDK/native/llvm/lib/aarch64-linux-ohos/c++/libc++_shared.so`) and `libz.so` from the OHOS sysroot. A minimal consumer QML/Widget app also needs `libQt6Widgets`/`libQt6Qml` cross-built if widgets/QML UI is desired (this milestone targets Core+Gui+QPA plugin). GUI runtime still requires hosting inside an ArkUI `XComponent` via `qt_ohos_attach_xcomponent(OH_NativeXComponent*)` and linking an ArkTS/NAPI shell — **not tested on any device or emulator**.
