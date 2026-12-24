// Copyright (C) 2026 tzhazuma
// SPDX-License-Identifier: LicenseRef-Qt-Commercial OR LGPL-3.0-only OR GPL-2.0-only OR GPL-3.0-only

#ifndef QOHOSXCOMPONENT_H
#define QOHOSXCOMPONENT_H

#include <QtCore/QObject>
#include <QtCore/QSize>

#include <ace/xcomponent/native_interface_xcomponent.h>
#include <native_window/external_window.h>

QT_BEGIN_NAMESPACE

// Bridge between an ArkUI XComponent (OH_NativeXComponent) and the Qt QPA plugin.
//
// The host application creates an XComponent in its ArkTS page, obtains its
// OH_NativeXComponent via OH_NativeXComponent_GetNativeXComponent() on the native side
// and passes it to qt_ohos_attach_xcomponent() (see qohosnativeinterface.h). This class
// registers the surface lifecycle callbacks (OnSurfaceCreated/Changed/Destroyed) and the
// touch/mouse/keyboard/focus callbacks, and forwards them to QOhosIntegration on the Qt
// main thread.
class QOhosXComponent : public QObject
{
    Q_OBJECT

public:
    static QOhosXComponent *instance();

    bool attach(OH_NativeXComponent *component);
    void detach(OH_NativeXComponent *component);

    OH_NativeXComponent *component() const { return m_component; }
    OHNativeWindow *nativeWindow() const { return m_nativeWindow; }

private:
    QOhosXComponent();
    ~QOhosXComponent() override;

    static QOhosXComponent *selfFor(OH_NativeXComponent *component);
    static QSize querySize(OH_NativeXComponent *component, const void *window);

    static void onSurfaceCreated(OH_NativeXComponent *component, void *window);
    static void onSurfaceChanged(OH_NativeXComponent *component, void *window);
    static void onSurfaceDestroyed(OH_NativeXComponent *component, void *window);
    static void dispatchTouchEvent(OH_NativeXComponent *component, void *window);
    static void dispatchMouseEvent(OH_NativeXComponent *component, void *window);
    static void dispatchHoverEvent(OH_NativeXComponent *component, bool isHover);
    static void dispatchKeyEvent(OH_NativeXComponent *component, void *window);
    static void onFocusEvent(OH_NativeXComponent *component, void *window);
    static void onBlurEvent(OH_NativeXComponent *component, void *window);

    OH_NativeXComponent *m_component = nullptr;
    OHNativeWindow *m_nativeWindow = nullptr;
    QSize m_surfaceSize;
    bool m_callbacksRegistered = false;
};

QT_END_NAMESPACE

#endif // QOHOSXCOMPONENT_H
