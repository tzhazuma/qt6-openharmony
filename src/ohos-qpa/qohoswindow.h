// Copyright (C) 2026 tzhazuma
// SPDX-License-Identifier: LicenseRef-Qt-Commercial OR LGPL-3.0-only OR GPL-2.0-only OR GPL-3.0-only

#ifndef QOHOSWINDOW_H
#define QOHOSWINDOW_H

#include <qpa/qplatformwindow.h>

#include <QtCore/QHash>
#include <QtCore/QSize>
#include <QtGui/QSurfaceFormat>

#include <EGL/egl.h>
#include <native_window/external_window.h>

QT_BEGIN_NAMESPACE

// QPlatformWindow implementation backed by an OpenHarmony OHNativeWindow (the surface
// owned by the ArkUI XComponent that the application attached via qt_ohos_attach_xcomponent()).
//
// Two presentation paths are supported:
//   - Raster: QOhosBackingStore (or Qt's raster backing store) flushes into a CPU-mapped
//     OHNativeWindowBuffer obtained through OH_NativeWindow_NativeWindowRequestBuffer().
//   - OpenGL ES: QOhosEGLContext creates an EGLWindowSurface wrapping the OHNativeWindow,
//     which the OHOS EGL implementation composits directly.
class QOhosWindow : public QPlatformWindow
{
public:
    explicit QOhosWindow(QWindow *window);
    ~QOhosWindow() override;

    void initialize() override;

    void setGeometry(const QRect &rect) override;
    void setVisible(bool visible) override;
    void setWindowState(Qt::WindowStates state) override;
    void setWindowFlags(Qt::WindowFlags flags) override;
    void setWindowTitle(const QString &title) override;
    void raise() override;
    void lower() override;
    void requestActivateWindow() override;
    bool isExposed() const override;
    bool isActive() const override;
    WId winId() const override;
    void propagateSizeHints() override;
    QSurfaceFormat format() const override;
    void requestUpdate() override;
    void invalidateSurface() override;

    OHNativeWindow *nativeWindow() const { return m_nativeWindow; }
    QSize surfaceSize() const { return m_surfaceSize; }

    // Called from QOhosIntegration when the XComponent surface lifecycle changes.
    void attachNativeWindow(OHNativeWindow *nativeWindow, const QSize &size);
    void updateSurfaceSize(const QSize &size);
    void detachNativeWindow();

    // Called by QOhosEGLContext.
    EGLSurface eglSurface(EGLDisplay display, EGLConfig config);
    void destroyEglSurfaces();
    bool hasEglSurfaces() const { return !m_eglSurfaces.isEmpty(); }

    // Called by QOhosBackingStore.
    void flushRaster(const QImage &image, const QRegion &region, const QPoint &offset);

    // Called by QOhosEventDispatcher on a vsync tick.
    void deliverPendingUpdate();

private:
    QSize targetSize() const;
    void configureNativeWindow();
    void sendExpose();

    OHNativeWindow *m_nativeWindow = nullptr;
    EGLDisplay m_eglDisplay = EGL_NO_DISPLAY;
    QHash<EGLConfig, EGLSurface> m_eglSurfaces;
    QSize m_surfaceSize;
    QSize m_configuredSize;
    WId m_winId = 0;
    bool m_visible = false;
    bool m_active = false;
    bool m_exposePending = false;
    bool m_updating = false;
};

QT_END_NAMESPACE

#endif // QOHOSWINDOW_H
