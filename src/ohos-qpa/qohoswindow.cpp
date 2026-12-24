// Copyright (C) 2026 tzhazuma
// SPDX-License-Identifier: LicenseRef-Qt-Commercial OR LGPL-3.0-only OR GPL-2.0-only OR GPL-3.0-only

#include "qohoswindow.h"
#include "qohosintegration.h"
#include "qohoseventdispatcher.h"

#include <qpa/qplatformscreen.h>
#include <qpa/qwindowsysteminterface.h>

#include <QtGui/QImage>
#include <QtGui/QPainter>
#include <QtGui/QRegion>
#include <QtGui/private/qwindow_p.h>

#include <native_buffer/native_buffer.h>
#include <unistd.h>
#include <sys/mman.h>

QT_BEGIN_NAMESPACE

QOhosWindow::QOhosWindow(QWindow *window)
    : QPlatformWindow(window)
{
    static WId nextWinId = 1;
    m_winId = nextWinId++;
}

QOhosWindow::~QOhosWindow()
{
    destroyEglSurfaces();
    if (QOhosEventDispatcher *dispatcher = QOhosEventDispatcher::instance())
        dispatcher->removeUpdate(this);
    if (QOhosIntegration *integration = QOhosIntegration::instance()) {
        if (integration->primaryWindow() == this)
            integration->clearPrimaryWindow(this);
    }
}

void QOhosWindow::initialize()
{
    QPlatformWindow::initialize();

    const QRect screenGeometry = screen() ? screen()->geometry() : QRect(0, 0, 1080, 2340);
    QRect requested = window()->geometry();
    if (requested.width() <= 0 || requested.height() <= 0)
        requested = QRect(QPoint(0, 0), screenGeometry.size());

    const QRect initial = QPlatformWindow::initialGeometry(window(), requested,
                                                          screenGeometry.width(),
                                                          screenGeometry.height());
    setGeometry(initial);

    if (QOhosIntegration *integration = QOhosIntegration::instance()) {
        if (OHNativeWindow *native = integration->nativeWindow())
            attachNativeWindow(native, integration->surfaceSize());
    }
}

QSize QOhosWindow::targetSize() const
{
    if (!m_surfaceSize.isEmpty())
        return m_surfaceSize;
    const QSize g = geometry().size();
    return g.isEmpty() ? QSize(1, 1) : g;
}

void QOhosWindow::setGeometry(const QRect &rect)
{
    QRect adjusted = rect;
    if (adjusted.width() <= 0)
        adjusted.setWidth(1);
    if (adjusted.height() <= 0)
        adjusted.setHeight(1);

    QPlatformWindow::setGeometry(adjusted);

    if (m_visible && !m_updating) {
        QWindowSystemInterface::handleGeometryChange(window(), adjusted);
        sendExpose();
    }
}

void QOhosWindow::setVisible(bool visible)
{
    if (visible == m_visible) {
        QPlatformWindow::setVisible(visible);
        return;
    }

    m_visible = visible;
    QPlatformWindow::setVisible(visible);

    if (visible) {
        m_active = true;
        QWindowSystemInterface::handleFocusWindowChanged(window(), Qt::ActiveWindowFocusReason);
        sendExpose();
    } else {
        m_active = false;
        m_exposePending = false;
        QWindowSystemInterface::handleExposeEvent(window(), QRegion());
        QWindowSystemInterface::handleFocusWindowChanged(nullptr, Qt::ActiveWindowFocusReason);
    }
}

void QOhosWindow::setWindowState(Qt::WindowStates state)
{
    QPlatformWindow::setWindowState(state);
    if (screen() && (state & (Qt::WindowMaximized | Qt::WindowFullScreen)))
        setGeometry(screen()->geometry());
    if (state & Qt::WindowActive) {
        m_active = true;
        QWindowSystemInterface::handleFocusWindowChanged(window(), Qt::ActiveWindowFocusReason);
    } else if (m_active) {
        m_active = false;
    }
}

void QOhosWindow::setWindowFlags(Qt::WindowFlags flags)
{
    Q_UNUSED(flags);
    // OHOS surfaces are always full-screen XComponents; window decorations are owned by OHOS.
}

void QOhosWindow::setWindowTitle(const QString &title)
{
    Q_UNUSED(title);
}

void QOhosWindow::raise()
{
    // Single native surface: raising only affects Qt-internal stacking order.
}

void QOhosWindow::lower()
{
}

void QOhosWindow::requestActivateWindow()
{
    if (!m_active) {
        m_active = true;
        QWindowSystemInterface::handleFocusWindowChanged(window(), Qt::ActiveWindowFocusReason);
    }
}

bool QOhosWindow::isExposed() const
{
    return m_visible && m_nativeWindow != nullptr;
}

bool QOhosWindow::isActive() const
{
    return m_active;
}

WId QOhosWindow::winId() const
{
    return m_winId;
}

void QOhosWindow::propagateSizeHints()
{
}

QSurfaceFormat QOhosWindow::format() const
{
    QSurfaceFormat fmt = QPlatformWindow::format();
    if (fmt.renderableType() == QSurfaceFormat::DefaultRenderableType) {
        fmt.setRenderableType(QSurfaceFormat::OpenGLES);
        fmt.setVersion(2, 0);
    }
    return fmt;
}

void QOhosWindow::requestUpdate()
{
    // Defer the update request to the next OHOS vsync tick instead of using the
    // default 5ms timer. QOhosEventDispatcher delivers UpdateRequest via
    // deliverPendingUpdate().
    if (QOhosEventDispatcher *dispatcher = QOhosEventDispatcher::instance())
        dispatcher->requestUpdate(this);
    else
        QPlatformWindow::requestUpdate();
}

void QOhosWindow::deliverPendingUpdate()
{
    if (hasPendingUpdateRequest())
        deliverUpdateRequest();
}

void QOhosWindow::invalidateSurface()
{
    destroyEglSurfaces();
    if (m_visible)
        sendExpose();
}

void QOhosWindow::sendExpose()
{
    if (!m_visible)
        return;
    if (!m_nativeWindow) {
        m_exposePending = true;
        return;
    }
    m_exposePending = false;
    QWindowSystemInterface::handleExposeEvent(window(), QRegion(QRect(QPoint(0, 0), targetSize())));
}

void QOhosWindow::configureNativeWindow()
{
    if (!m_nativeWindow)
        return;
    const QSize size = targetSize();
    if (size == m_configuredSize)
        return;
    OH_NativeWindow_NativeWindowHandleOpt(m_nativeWindow, SET_BUFFER_GEOMETRY,
                                          size.width(), size.height());
    OH_NativeWindow_NativeWindowHandleOpt(m_nativeWindow, SET_FORMAT,
                                          NATIVEBUFFER_PIXEL_FMT_RGBA_8888);
    m_configuredSize = size;
}

void QOhosWindow::attachNativeWindow(OHNativeWindow *nativeWindow, const QSize &size)
{
    if (m_nativeWindow != nativeWindow) {
        destroyEglSurfaces();
        m_nativeWindow = nativeWindow;
        m_configuredSize = QSize();
    }

    if (!size.isEmpty())
        updateSurfaceSize(size);

    if (!m_nativeWindow)
        return;

    configureNativeWindow();
    if (m_visible || m_exposePending)
        sendExpose();
}

void QOhosWindow::updateSurfaceSize(const QSize &size)
{
    if (size.isEmpty() || size == m_surfaceSize)
        return;
    m_surfaceSize = size;

    if (QOhosIntegration *integration = QOhosIntegration::instance())
        integration->setScreenSize(size);

    const QRect newGeometry(QPoint(0, 0), size);
    m_updating = true;
    QPlatformWindow::setGeometry(newGeometry);
    m_updating = false;

    // An EGLWindowSurface is tied to the buffer geometry at creation time; recreate it.
    destroyEglSurfaces();
    configureNativeWindow();

    if (m_visible) {
        QWindowSystemInterface::handleGeometryChange(window(), newGeometry);
        if (m_nativeWindow)
            QWindowSystemInterface::handleExposeEvent(window(), QRegion(QRect(QPoint(0, 0), size)));
    }
}

void QOhosWindow::detachNativeWindow()
{
    destroyEglSurfaces();
    m_nativeWindow = nullptr;
    m_configuredSize = QSize();
    if (m_visible) {
        m_exposePending = true;
        QWindowSystemInterface::handleExposeEvent(window(), QRegion());
    }
}

EGLSurface QOhosWindow::eglSurface(EGLDisplay display, EGLConfig config)
{
    if (!m_nativeWindow || config == nullptr)
        return EGL_NO_SURFACE;

    const auto it = m_eglSurfaces.constFind(config);
    if (it != m_eglSurfaces.constEnd() && it.value() != EGL_NO_SURFACE && m_eglDisplay == display)
        return it.value();
    if (it != m_eglSurfaces.constEnd())
        destroyEglSurfaces();

    configureNativeWindow();

    const EGLint attribs[] = {
        EGL_RENDER_BUFFER, EGL_BACK_BUFFER,
        EGL_NONE
    };
    EGLSurface surface = eglCreateWindowSurface(
        display, config,
        reinterpret_cast<EGLNativeWindowType>(m_nativeWindow),
        attribs);
    if (surface == EGL_NO_SURFACE) {
        qCWarning(QOhosIntegration::loggingCategory()) << "eglCreateWindowSurface failed, EGL error"
                                                       << Qt::hex << eglGetError();
        return EGL_NO_SURFACE;
    }

    m_eglDisplay = display;
    m_eglSurfaces.insert(config, surface);
    return surface;
}

void QOhosWindow::destroyEglSurfaces()
{
    for (EGLSurface surface : std::as_const(m_eglSurfaces)) {
        if (surface != EGL_NO_SURFACE && m_eglDisplay != EGL_NO_DISPLAY) {
            eglMakeCurrent(m_eglDisplay, EGL_NO_SURFACE, EGL_NO_SURFACE, EGL_NO_CONTEXT);
            eglDestroySurface(m_eglDisplay, surface);
        }
    }
    m_eglSurfaces.clear();
    m_eglDisplay = EGL_NO_DISPLAY;
}

void QOhosWindow::flushRaster(const QImage &image, const QRegion &region, const QPoint &offset)
{
    if (!m_nativeWindow || image.isNull() || hasEglSurfaces())
        return;

    configureNativeWindow();

    OHNativeWindowBuffer *buffer = nullptr;
    int fenceFd = -1;
    int32_t ret = OH_NativeWindow_NativeWindowRequestBuffer(m_nativeWindow, &buffer, &fenceFd);
    if (ret != 0 || buffer == nullptr) {
        qCWarning(QOhosIntegration::loggingCategory()) << "NativeWindowRequestBuffer failed:" << ret;
        return;
    }
    // The renderer is a synchronous CPU producer: wait for (and close) any acquire fence.
    if (fenceFd >= 0) {
        ::close(fenceFd);
        fenceFd = -1;
    }

    BufferHandle *handle = OH_NativeWindow_GetBufferHandleFromNative(buffer);
    if (!handle) {
        OH_NativeWindow_NativeWindowAbortBuffer(m_nativeWindow, buffer);
        return;
    }

    uint8_t *mappedBase = nullptr;
    bool munmapNeeded = false;
    uint8_t *dst = static_cast<uint8_t *>(handle->virAddr);
    if (!dst && handle->fd >= 0 && handle->size > 0) {
        void *addr = mmap(nullptr, size_t(handle->size), PROT_READ | PROT_WRITE,
                          MAP_SHARED, handle->fd, 0);
        if (addr == MAP_FAILED) {
            OH_NativeWindow_NativeWindowAbortBuffer(m_nativeWindow, buffer);
            return;
        }
        dst = static_cast<uint8_t *>(addr);
        mappedBase = dst;
        munmapNeeded = true;
    }
    if (!dst) {
        OH_NativeWindow_NativeWindowAbortBuffer(m_nativeWindow, buffer);
        return;
    }

    QImage source = image;
    if (source.format() != QImage::Format_RGBA8888)
        source = source.convertToFormat(QImage::Format_RGBA8888);

    const int bufferWidth = handle->width > 0 ? handle->width : targetSize().width();
    const int bufferHeight = handle->height > 0 ? handle->height : targetSize().height();
    const int dstStride = handle->stride > 0 ? handle->stride : bufferWidth * 4;
    const int srcStride = source.bytesPerLine();
    const int copyWidth = qMin(bufferWidth, source.width());
    const int copyHeight = qMin(bufferHeight, source.height());

    QRegion dirty = region.isEmpty() ? QRegion(QRect(QPoint(0, 0), targetSize())) : region;
    const QRect bounds = dirty.boundingRect().translated(-offset).intersected(
        QRect(0, 0, copyWidth, copyHeight));
    if (bounds.isEmpty()) {
        OH_NativeWindow_NativeWindowAbortBuffer(m_nativeWindow, buffer);
        if (munmapNeeded)
            munmap(mappedBase, size_t(handle->size));
        return;
    }

    const int y0 = bounds.y();
    const int y1 = bounds.y() + bounds.height();
    const int x0 = bounds.x();
    const int widthBytes = bounds.width() * 4;
    for (int y = y0; y < y1; ++y) {
        const uint8_t *src = source.constScanLine(y) + x0 * 4;
        uint8_t *d = dst + size_t(y) * size_t(dstStride) + size_t(x0) * 4;
        memcpy(d, src, size_t(widthBytes));
    }

    if (munmapNeeded)
        munmap(mappedBase, size_t(handle->size));

    Region dirtyRegion{};
    dirtyRegion.rectNumber = 1;
    Region::Rect dirtyRect{};
    dirtyRect.x = bounds.x();
    dirtyRect.y = bounds.y();
    dirtyRect.w = uint32_t(bounds.width());
    dirtyRect.h = uint32_t(bounds.height());
    dirtyRegion.rects = &dirtyRect;

    ret = OH_NativeWindow_NativeWindowFlushBuffer(m_nativeWindow, buffer, -1, dirtyRegion);
    if (ret != 0) {
        qCWarning(QOhosIntegration::loggingCategory()) << "NativeWindowFlushBuffer failed:" << ret;
        OH_NativeWindow_NativeWindowAbortBuffer(m_nativeWindow, buffer);
    }
}

QT_END_NAMESPACE
