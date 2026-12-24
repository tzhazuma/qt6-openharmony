// Copyright (C) 2026 tzhazuma
// SPDX-License-Identifier: LicenseRef-Qt-Commercial OR LGPL-3.0-only OR GPL-2.0-only OR GPL-3.0-only

#ifndef QOHOSINTEGRATION_H
#define QOHOSINTEGRATION_H

#include <qpa/qplatformintegration.h>
#include <QtCore/QLoggingCategory>
#include <QtCore/QPointF>
#include <QtCore/QScopedPointer>
#include <QtGui/QOpenGLContext>
#include <QtGui/QSurfaceFormat>

#include <EGL/egl.h>
#include <ace/xcomponent/native_interface_xcomponent.h>
#include <native_window/external_window.h>

QT_BEGIN_NAMESPACE

class QOhosBackingStore;
class QOhosClipboard;
class QOhosEventDispatcher;
class QOhosFontDatabase;
class QOhosInputContext;
class QOhosNativeInterface;
class QOhosServices;
class QOhosTheme;
class QOhosWindow;
class QOhosScreen;
class QPointingDevice;

Q_DECLARE_LOGGING_CATEGORY(lcQpaOhos)

// OpenHarmony (OHOS) QPlatformIntegration.
//
// The platform consists of a single OHNativeWindow-backed surface delivered by an ArkUI
// XComponent. See qohosnativeinterface.h for the host-side attach entry point.
class QOhosIntegration : public QPlatformIntegration
{
public:
    explicit QOhosIntegration(const QStringList &paramList);
    ~QOhosIntegration() override;

    static QOhosIntegration *instance();
    static const QLoggingCategory &loggingCategory();

    // QPlatformIntegration
    bool hasCapability(Capability cap) const override;
    QPlatformWindow *createPlatformWindow(QWindow *window) const override;
    QPlatformBackingStore *createPlatformBackingStore(QWindow *window) const override;
#ifndef QT_NO_OPENGL
    QPlatformOpenGLContext *createPlatformOpenGLContext(QOpenGLContext *context) const override;
    QPlatformOffscreenSurface *createPlatformOffscreenSurface(QOffscreenSurface *surface) const override;
#endif
    QAbstractEventDispatcher *createEventDispatcher() const override;
    QPlatformFontDatabase *fontDatabase() const override;
    QPlatformClipboard *clipboard() const override;
    QPlatformInputContext *inputContext() const override;
    QPlatformServices *services() const override;
    QPlatformNativeInterface *nativeInterface() const override;
    QPlatformTheme *createPlatformTheme(const QString &name) const override;
    QStringList themeNames() const override;
    QVariant styleHint(StyleHint hint) const override;
    Qt::KeyboardModifiers queryKeyboardModifiers() const override;
#ifndef QT_NO_OPENGL
    QOpenGLContext::OpenGLModuleType openGLModuleType() override;
#endif
    void initialize() override;
    void destroy() override;
    void sync() override;

    // XComponent / surface lifecycle (called on the Qt main thread by QOhosXComponent).
    void handleSurfaceCreated(OHNativeWindow *nativeWindow, const QSize &size);
    void handleSurfaceChanged(const QSize &size);
    void handleSurfaceDestroyed();

    // Input (called on the Qt main thread by QOhosXComponent).
    void handleTouchEvent(const OH_NativeXComponent_TouchEvent &event);
    void handleMouseEvent(const OH_NativeXComponent_MouseEvent &event);
    void handleHoverEvent(bool hover);
    void handleKeyEvent(int ohosKey, bool pressed);
    void handleFocusEvent(bool focused);

    // State shared with QOhosWindow / QOhosNativeInterface.
    OHNativeWindow *nativeWindow() const { return m_nativeWindow; }
    QSize surfaceSize() const { return m_surfaceSize; }
    QOhosWindow *primaryWindow() const { return m_primaryWindow; }
    void clearPrimaryWindow(QOhosWindow *window);
    void setScreenSize(const QSize &size);

    EGLDisplay eglDisplay() const;
    EGLDisplay ensureEglDisplay() const;

private:
    void parseParameters(const QStringList &paramList);
    void updatePrimaryScreenSize(const QSize &size);

    static QOhosIntegration *s_instance;

    mutable EGLDisplay m_eglDisplay = EGL_NO_DISPLAY;
    mutable bool m_eglInitialized = false;

    QOhosScreen *m_screen = nullptr;
    QOhosWindow *m_primaryWindow = nullptr;
    OHNativeWindow *m_nativeWindow = nullptr;
    QSize m_surfaceSize;

    QSize m_initialSize = QSize(1080, 2340);
    int m_initialLogicalDpi = 96;
    qreal m_initialDevicePixelRatio = 1.0;
    qreal m_initialRefreshRate = 60.0;

    mutable QScopedPointer<QOhosFontDatabase> m_fontDatabase;
    mutable QScopedPointer<QOhosClipboard> m_clipboard;
    mutable QScopedPointer<QOhosInputContext> m_inputContext;
    mutable QScopedPointer<QOhosServices> m_services;
    mutable QScopedPointer<QOhosNativeInterface> m_nativeInterface;
    mutable QScopedPointer<QOhosTheme> m_theme;

    QPointingDevice *m_touchDevice = nullptr;
    QPointingDevice *m_mouseDevice = nullptr;
    Qt::KeyboardModifiers m_keyModifiers = Qt::NoModifier;
    Qt::MouseButtons m_mouseButtons = Qt::NoButton;
    QPointF m_lastMousePos;
    QPointF m_lastGlobalMousePos;
    bool m_focused = false;
};

QT_END_NAMESPACE

#endif // QOHOSINTEGRATION_H
