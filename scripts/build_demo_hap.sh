#!/usr/bin/env bash
# Build, sign and verify the Qt 6.8.3 OpenHarmony demo HAP.
#
# Pipeline:
#   1. Stage the prebuilt Qt runtime libraries into demo-app/entry/libs/arm64-v8a
#      (SONAME names matching DT_NEEDED: libQt6Core.so.6, libQt6Gui.so.6, libqohos.so,
#      libc++_shared.so).
#   2. Cross-compile demo-app/entry/src/main/cpp/napi_init.cpp -> libqtdemo.so with the
#      OpenHarmony NDK clang (naive QWindow + QBackingStore QPainter demo on top of the
#      cross-built `ohos` QPA plugin).
#   3. Run `hvigorw assembleHap` (ArkTS compile + HAP packaging of entry/libs/arm64-v8a).
#   4. Sign the unsigned HAP offline with scripts/ohos_sign.py and verify the signature.
#
# Environment:
#   QT_OHOS_LIBS_DIR   dir with libQt6Core.so.6.8.3, libQt6Gui.so.6.8.3, plugins/platforms/libqohos.so
#                      (e.g. extracted qtbase-6.8.3-ohos-aarch64.tar.gz root)
#   QT_OHOS_INCLUDE    Qt include dir   (default: $QT_OHOS_PREFIX/include)
#   QT_OHOS_MKSPECS    Qt mkspecs dir   (default: $QT_OHOS_PREFIX/mkspecs)
#   OHOS_SDK_ROOT      root holding the API-12 SDK layout: <root>/12/{native,ets,toolchains,...}
#   OHOS_NDK_ROOT      NDK dir (default: $OHOS_SDK_ROOT/12/native)
#   HVIGORW            command-line-tools/bin/hvigorw
#   HAP_SIGN_JAR       hap-sign-tool.jar (default: $OHOS_SDK_ROOT/12/toolchains/lib/hap-sign-tool.jar)
#   JAVA_HOME          JDK 17/21 (hap-sign-tool)
#   OUT_HAP            signed output (default: <repo>/dist/qt-6.8.3-qpa-ohos-arm64.hap)
set -euo pipefail

REPO_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
APP_DIR="$REPO_DIR/demo-app"
SRC_DIR="$APP_DIR/entry/src/main/cpp"
LIBDIR="$APP_DIR/entry/libs/arm64-v8a"

QT_OHOS_PREFIX="${QT_OHOS_PREFIX:-}"
QT_OHOS_LIBS_DIR="${QT_OHOS_LIBS_DIR:-$QT_OHOS_PREFIX}"
QT_OHOS_INCLUDE="${QT_OHOS_INCLUDE:-$QT_OHOS_PREFIX/include}"
QT_OHOS_MKSPECS="${QT_OHOS_MKSPECS:-$QT_OHOS_PREFIX/mkspecs}"
OHOS_SDK_ROOT="${OHOS_SDK_ROOT:-/home/azuma/harmonyos/toolchain-ci/ohos-sdk}"
OHOS_NDK_ROOT="${OHOS_NDK_ROOT:-$OHOS_SDK_ROOT/12/native}"
HVIGORW="${HVIGORW:-$(command -v hvigorw || true)}"
HAP_SIGN_JAR="${HAP_SIGN_JAR:-$OHOS_SDK_ROOT/12/toolchains/lib/hap-sign-tool.jar}"
OUT_HAP="${OUT_HAP:-$REPO_DIR/dist/qt-6.8.3-qpa-ohos-arm64.hap}"
JAVA_HOME="${JAVA_HOME:-/usr/lib/jvm/java-21-openjdk-amd64}"
BUNDLE="${BUNDLE:-org.qtproject.qt6.ohos.demo}"
VERSION_NAME="6.8.3"
VERSION_CODE="60803"

die() { echo "ERROR: $*" >&2; exit 1; }

[ -n "$QT_OHOS_INCLUDE" ] && [ -d "$QT_OHOS_INCLUDE/QtGui" ] || die "Qt include dir not found: $QT_OHOS_INCLUDE (set QT_OHOS_PREFIX or QT_OHOS_INCLUDE)"
[ -d "$QT_OHOS_LIBS_DIR/lib" ] && QT_LIB_DIR="$QT_OHOS_LIBS_DIR/lib" || QT_LIB_DIR="$QT_OHOS_LIBS_DIR"
[ -d "$QT_OHOS_LIBS_DIR/plugins/platforms" ] && QT_PLUGIN_DIR="$QT_OHOS_LIBS_DIR/plugins/platforms" || QT_PLUGIN_DIR="$QT_OHOS_LIBS_DIR"
[ -f "$QT_LIB_DIR/libQt6Core.so.6.8.3" ] || die "libQt6Core.so.6.8.3 not found in $QT_LIB_DIR"
[ -f "$QT_LIB_DIR/libQt6Gui.so.6.8.3" ] || die "libQt6Gui.so.6.8.3 not found in $QT_LIB_DIR"
[ -f "$QT_PLUGIN_DIR/libqohos.so" ] || die "libqohos.so not found in $QT_PLUGIN_DIR"
[ -d "$OHOS_SDK_ROOT/12/native/sysroot" ] || [ -d "$OHOS_NDK_ROOT/sysroot" ] || die "OHOS NDK sysroot not found under $OHOS_NDK_ROOT"
[ -n "$HVIGORW" ] && [ -x "$HVIGORW" ] || die "hvigorw not found (set HVIGORW to command-line-tools/bin/hvigorw)"
[ -f "$HAP_SIGN_JAR" ] || die "hap-sign-tool.jar not found at $HAP_SIGN_JAR"
[ -x "$JAVA_HOME/bin/java" ] || die "JAVA_HOME does not point to a JDK: $JAVA_HOME"

CXX="$OHOS_NDK_ROOT/llvm/bin/aarch64-unknown-linux-ohos-clang++"
SYSROOT="$OHOS_NDK_ROOT/sysroot"
LCXX_SHARED="$OHOS_NDK_ROOT/llvm/lib/aarch64-linux-ohos/libc++_shared.so"
[ -x "$CXX" ] || die "NDK clang++ not found: $CXX"
[ -f "$LCXX_SHARED" ] || die "libc++_shared.so not found: $LCXX_SHARED"

echo "== [1/5] staging runtime libraries into demo-app/entry/libs/arm64-v8a"
mkdir -p "$LIBDIR"
rm -f "$LIBDIR"/libQt6Core.so* "$LIBDIR"/libQt6Gui.so* "$LIBDIR"/libqohos.so "$LIBDIR"/libqtdemo.so "$LIBDIR"/libc++_shared.so
cp -f "$QT_LIB_DIR/libQt6Core.so.6.8.3" "$LIBDIR/libQt6Core.so.6"
cp -f "$QT_LIB_DIR/libQt6Gui.so.6.8.3" "$LIBDIR/libQt6Gui.so.6"
cp -f "$QT_PLUGIN_DIR/libqohos.so" "$LIBDIR/libqohos.so"
cp -f "$LCXX_SHARED" "$LIBDIR/libc++_shared.so"

echo "== [2/5] cross-compiling libqtdemo.so (NAPI bridge, Core + Gui raster QPainter)"
"$CXX" --target=aarch64-linux-ohos --sysroot="$SYSROOT" \
    -std=c++17 -O2 -DNDEBUG -fPIC -fno-lto -pthread \
    -funwind-tables -fstack-protector-strong -D__MUSL__ \
    -I"$QT_OHOS_INCLUDE" -I"$QT_OHOS_INCLUDE/QtCore" -I"$QT_OHOS_INCLUDE/QtGui" -I"$QT_OHOS_MKSPECS" \
    -shared -o "$LIBDIR/libqtdemo.so" "$SRC_DIR/napi_init.cpp" \
    -L"$LIBDIR" -l:libQt6Gui.so.6 -l:libQt6Core.so.6 \
    -lEGL -lGLESv2 -lace_napi.z -lhilog_ndk.z -lace_ndk.z -lnative_window -lz -ldl -lm -lunwind \
    -Wl,-rpath,'$ORIGIN' -Wl,-soname,libqtdemo.so -Wl,--build-id=sha1 -Wl,-z,noexecstack
"$OHOS_NDK_ROOT/llvm/bin/llvm-strip" --strip-unneeded "$LIBDIR/libqtdemo.so"
ls -la "$LIBDIR"

echo "== [3/5] hvigorw assembleHap"
cd "$APP_DIR"
printf 'sdk.dir=%s\n' "$OHOS_SDK_ROOT" > local.properties
export DEVECO_SDK_HOME="$OHOS_SDK_ROOT"
export OHOS_BASE_SDK_HOME="$OHOS_SDK_ROOT"
if [ -z "${DEVECO_NODE_HOME:-}" ]; then
    NODE_BIN="$(command -v node)"
    DEVECO_NODE_HOME="$(dirname "$(dirname "$(readlink -f "$NODE_BIN")")")"
fi
export DEVECO_NODE_HOME
export JAVA_HOME
export PATH="$JAVA_HOME/bin:$(dirname "$NODE_BIN"):$PATH"
"$HVIGORW" assembleHap --mode module -p product=default -p module=entry@default -p buildMode=release --no-daemon

UNSIGNED="$APP_DIR/entry/build/default/outputs/default/entry-default-unsigned.hap"
[ -f "$UNSIGNED" ] || die "unsigned HAP not produced at $UNSIGNED"

echo "== [4/5] signing + verifying (scripts/ohos_sign.py)"
mkdir -p "$(dirname "$OUT_HAP")"
rm -f "$OUT_HAP"
export PATH="$JAVA_HOME/bin:$PATH"
python3 "$REPO_DIR/scripts/ohos_sign.py" \
    --unsigned "$UNSIGNED" \
    --out "$OUT_HAP" \
    --bundle "$BUNDLE" \
    --version-name "$VERSION_NAME" \
    --version-code "$VERSION_CODE" \
    --min-api 12 \
    --materials "$REPO_DIR/signing" \
    --jar "$HAP_SIGN_JAR" \
    --work "$REPO_DIR/build/sign-work"

echo "== [5/5] result"
ls -la "$OUT_HAP"
sha256sum "$OUT_HAP"
echo "BUILD_AND_SIGN_OK $OUT_HAP"
