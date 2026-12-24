# Copyright (C) 2026 tzhazuma
# SPDX-License-Identifier: LicenseRef-Qt-Commercial OR LGPL-3.0-only OR GPL-2.0-only OR GPL-3.0-only

#####################################################################
## QOhosIntegrationPlugin Plugin:
#####################################################################

qt_find_package(EGL)

if(NOT TARGET EGL::EGL AND NOT EGL_LIBRARY)
    message(FATAL_ERROR "The OpenHarmony QPA plugin requires libEGL (EGL::EGL) from the OpenHarmony sysroot")
endif()

# Public OpenHarmony NDK shared libraries (stubs shipped in the OHOS SDK sysroot).
#   native_window : OH_NativeWindow_* (external_window.h)
#   ace_ndk.z     : OH_NativeXComponent_* (native_interface_xcomponent.h)
#   native_vsync  : OH_NativeVSync_* (native_vsync.h)
#   hilog_ndk.z   : OH_LOG_Print (log.h)
set(OHOS_NDK_LIBS
    native_window
    ace_ndk.z
    native_vsync
    hilog_ndk.z
)

qt_internal_add_plugin(QOhosIntegrationPlugin
    OUTPUT_NAME qohos
    PLUGIN_TYPE platforms
    DEFAULT_IF "ohos" IN_LIST QT_QPA_PLATFORMS
    SOURCES
        main.cpp
        qohosintegration.h qohosintegration.cpp
        qohoswindow.h qohoswindow.cpp
        qohosscreen.h qohosscreen.cpp
        qohosbackingstore.h qohosbackingstore.cpp
        qohoseglcontext.h qohoseglcontext.cpp
        qohoseventdispatcher.h qohoseventdispatcher.cpp
        qohosfontdatabase.h qohosfontdatabase.cpp
        qohostheme.h qohostheme.cpp
        qohosclipboard.h qohosclipboard.cpp
        qohosinputcontext.h qohosinputcontext.cpp
        qohosservices.h qohosservices.cpp
        qohosnativeinterface.h qohosnativeinterface.cpp
        qohosxcomponent.h qohosxcomponent.cpp
        qohoskeyconverter.h qohoskeyconverter.cpp
    DEFINES
        # Makes <EGL/eglplatform.h> use "struct NativeWindow *" (i.e. OHNativeWindow *)
        # as EGLNativeWindowType instead of falling back to the desktop X11 typedefs.
        OHOS_PLATFORM
    LIBRARIES
        Qt::Core
        Qt::CorePrivate
        Qt::Gui
        Qt::GuiPrivate
        EGL::EGL
        ${OHOS_NDK_LIBS}
)

## Scopes:
#####################################################################

qt_internal_extend_target(QOhosIntegrationPlugin CONDITION NOT QT_FEATURE_opengl
    LIBRARIES
        EGL::EGL
)
