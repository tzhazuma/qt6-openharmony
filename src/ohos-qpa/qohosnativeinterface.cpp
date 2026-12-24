// Copyright (C) 2026 tzhazuma
// SPDX-License-Identifier: LicenseRef-Qt-Commercial OR LGPL-3.0-only OR GPL-2.0-only OR GPL-3.0-only

#include "qohosnativeinterface.h"
#include "qohosintegration.h"
#include "qohoswindow.h"
#include "qohosxcomponent.h"

#include <QtGui/QScreen>
#include <QtGui/QWindow>

QT_BEGIN_NAMESPACE

QOhosNativeInterface::QOhosNativeInterface() = default;

QOhosNativeInterface::~QOhosNativeInterface() = default;

void *QOhosNativeInterface::nativeResourceForIntegration(const QByteArray &resource)
{
    if (resource == "nativewindow" || resource == "ohosnativewindow")
        return QOhosXComponent::instance()->nativeWindow();
    if (resource == "xcomponent" || resource == "ohosxcomponent")
        return QOhosXComponent::instance()->component();
    if (resource == "egldisplay") {
        if (QOhosIntegration *integration = QOhosIntegration::instance())
            return reinterpret_cast<void *>(integration->eglDisplay());
        return nullptr;
    }
    return nullptr;
}

void *QOhosNativeInterface::nativeResourceForWindow(const QByteArray &resource, QWindow *window)
{
    if (!window)
        return nullptr;
    if (resource == "nativewindow" || resource == "ohosnativewindow") {
        if (auto *platformWindow = static_cast<QOhosWindow *>(window->handle()))
            return platformWindow->nativeWindow();
    }
    if (resource == "xcomponent" || resource == "ohosxcomponent")
        return QOhosXComponent::instance()->component();
    return nullptr;
}

void *QOhosNativeInterface::nativeResourceForContext(const QByteArray &resource,
                                                     QOpenGLContext *context)
{
    Q_UNUSED(context);
    if (resource == "egldisplay") {
        if (QOhosIntegration *integration = QOhosIntegration::instance())
            return reinterpret_cast<void *>(integration->eglDisplay());
    }
    return nullptr;
}

void *QOhosNativeInterface::nativeResourceForScreen(const QByteArray &resource, QScreen *screen)
{
    Q_UNUSED(screen);
    if (resource == "xcomponent" || resource == "ohosxcomponent")
        return QOhosXComponent::instance()->component();
    return nullptr;
}

QFunctionPointer QOhosNativeInterface::platformFunction(const QByteArray &functionName) const
{
    if (functionName == "qt_ohos_attach_xcomponent")
        return reinterpret_cast<QFunctionPointer>(&qt_ohos_attach_xcomponent);
    if (functionName == "qt_ohos_detach_xcomponent")
        return reinterpret_cast<QFunctionPointer>(&qt_ohos_detach_xcomponent);
    if (functionName == "qt_ohos_native_window")
        return reinterpret_cast<QFunctionPointer>(&qt_ohos_native_window);
    return nullptr;
}

QT_END_NAMESPACE

extern "C" {

Q_DECL_EXPORT int qt_ohos_attach_xcomponent(OH_NativeXComponent *component)
{
    return QOhosXComponent::instance()->attach(component) ? 0 : -1;
}

Q_DECL_EXPORT int qt_ohos_detach_xcomponent(OH_NativeXComponent *component)
{
    QOhosXComponent::instance()->detach(component);
    return 0;
}

Q_DECL_EXPORT OHNativeWindow *qt_ohos_native_window()
{
    return QOhosXComponent::instance()->nativeWindow();
}

} // extern "C"
