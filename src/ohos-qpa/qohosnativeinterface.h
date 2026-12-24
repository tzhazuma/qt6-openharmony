// Copyright (C) 2026 tzhazuma
// SPDX-License-Identifier: LicenseRef-Qt-Commercial OR LGPL-3.0-only OR GPL-2.0-only OR GPL-3.0-only

#ifndef QOHOSNATIVEINTERFACE_H
#define QOHOSNATIVEINTERFACE_H

#include <qpa/qplatformnativeinterface.h>
#include <QtCore/qglobal.h>

#include <native_window/external_window.h>
#include <ace/xcomponent/native_interface_xcomponent.h>

QT_BEGIN_NAMESPACE

// QPlatformNativeInterface for the OHOS QPA plugin. Besides Qt's nativeResourceFor*()
// lookups it is reachable via QGuiApplication::platformNativeInterface().
class QOhosNativeInterface : public QPlatformNativeInterface
{
public:
    QOhosNativeInterface();
    ~QOhosNativeInterface() override;

    void *nativeResourceForIntegration(const QByteArray &resource) override;
    void *nativeResourceForWindow(const QByteArray &resource, QWindow *window) override;
    void *nativeResourceForContext(const QByteArray &resource, QOpenGLContext *context) override;
    void *nativeResourceForScreen(const QByteArray &resource, QScreen *screen) override;
    QFunctionPointer platformFunction(const QByteArray &functionName) const override;
};

QT_END_NAMESPACE

// Public C entry points exported by the QPA plugin (libqohos.so).
//
// Host glue (the native side of an ArkTS XComponent, e.g. a NAPI module compiled into the
// HAP) calls qt_ohos_attach_xcomponent() with the OH_NativeXComponent obtained from
// OH_NativeXComponent_GetNativeXComponent(exportInstance) once the XComponent is created.
// The plugin then installs its surface/input callbacks and drives Qt from them.
extern "C" {

Q_DECL_EXPORT int qt_ohos_attach_xcomponent(OH_NativeXComponent *component);
Q_DECL_EXPORT int qt_ohos_detach_xcomponent(OH_NativeXComponent *component);
Q_DECL_EXPORT OHNativeWindow *qt_ohos_native_window();

} // extern "C"

#endif // QOHOSNATIVEINTERFACE_H
