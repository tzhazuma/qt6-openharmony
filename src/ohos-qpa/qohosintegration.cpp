// Copyright (C) 2026 tzhazuma
// SPDX-License-Identifier: LicenseRef-Qt-Commercial OR LGPL-3.0-only OR GPL-2.0-only OR GPL-3.0-only

#include "qohosintegration.h"
#include "qohosbackingstore.h"
#include "qohosclipboard.h"
#include "qohoseglcontext.h"
#include "qohoseventdispatcher.h"
#include "qohosfontdatabase.h"
#include "qohosinputcontext.h"
#include "qohoskeyconverter.h"
#include "qohosnativeinterface.h"
#include "qohosservices.h"
#include "qohostheme.h"
#include "qohoswindow.h"
#include "qohosscreen.h"
#include "qohosxcomponent.h"

#include <qpa/qplatforminputcontext.h>
#include <qpa/qplatformoffscreensurface.h>
#include <qpa/qplatformopenglcontext.h>
#include <qpa/qplatformservices.h>
#include <qpa/qplatformtheme.h>
#include <qpa/qwindowsysteminterface.h>

#include <QtCore/QEventLoop>
#include <QtCore/QStringList>
#include <QtGui/QGuiApplication>
#include <QtGui/QInputDevice>
#include <QtGui/QOffscreenSurface>
#include <QtGui/QOpenGLContext>
#include <QtGui/QPointingDevice>
#include <QtGui/QScreen>
#include <QtGui/QWindow>
#include <QtGui/private/qeglpbuffer_p.h>
#include <QtGui/private/qguiapplication_p.h>

QT_BEGIN_NAMESPACE

Q_LOGGING_CATEGORY(lcQpaOhos, "qt.qpa.ohos")

QOhosIntegration *QOhosIntegration::s_instance = nullptr;

QOhosIntegration::QOhosIntegration(const QStringList &paramList)
{
    s_instance = this;

    parseParameters(paramList);

    m_screen = new QOhosScreen;
    m_screen->setGeometry(QRect(QPoint(0, 0), m_initialSize));
    m_screen->setLogicalDpi(m_initialLogicalDpi);
    m_screen->setDevicePixelRatio(m_initialDevicePixelRatio);
    m_screen->setRefreshRate(m_initialRefreshRate);
    QWindowSystemInterface::handleScreenAdded(m_screen, true);

    // Create the XComponent bridge eagerly so that it is ready before qt_ohos_attach_xcomponent().
    QOhosXComponent::instance();
}

QOhosIntegration::~QOhosIntegration()
{
    if (m_screen) {
        QWindowSystemInterface::handleScreenRemoved(m_screen);
        m_screen = nullptr;
    }
    if (s_instance == this)
        s_instance = nullptr;
}

QOhosIntegration *QOhosIntegration::instance()
{
    return s_instance;
}

const QLoggingCategory &QOhosIntegration::loggingCategory()
{
    return lcQpaOhos();
}

void QOhosIntegration::parseParameters(const QStringList &paramList)
{
    // Supported QPA parameters:
    //   -platform ohos:size=1080x2340,dpi=320,dpr=1.0,refresh=60
    for (const QString &param : paramList) {
        const int eq = param.indexOf(u'=');
        const QString key = eq > 0 ? param.left(eq).trimmed() : param.trimmed();
        const QString value = eq > 0 ? param.mid(eq + 1).trimmed() : QString();

        if (key == "size" || key == "geometry") {
            const QStringList wh = value.split(u'x', Qt::SkipEmptyParts);
            if (wh.size() == 2) {
                bool okW = false;
                bool okH = false;
                const int w = wh.at(0).toInt(&okW);
                const int h = wh.at(1).toInt(&okH);
                if (okW && okH && w > 0 && h > 0)
                    m_initialSize = QSize(w, h);
            }
        } else if (key == "dpi") {
            bool ok = false;
            const int dpi = value.toInt(&ok);
            if (ok && dpi > 0)
                m_initialLogicalDpi = dpi;
        } else if (key == "dpr") {
            bool ok = false;
            const qreal dpr = value.toDouble(&ok);
            if (ok && dpr > 0)
                m_initialDevicePixelRatio = dpr;
        } else if (key == "refresh") {
            bool ok = false;
            const qreal refresh = value.toDouble(&ok);
            if (ok && refresh > 0)
                m_initialRefreshRate = refresh;
        }
    }
}

bool QOhosIntegration::hasCapability(QPlatformIntegration::Capability cap) const
{
    switch (cap) {
    case ThreadedPixmaps:
        return true;
    case MultipleWindows:
        return true;
    case OpenGL:
        return true;
    case AllGLFunctionsQueryable:
        return true;
    case WindowActivation:
        return true;
    case RhiBasedRendering:
        return false;
    case PaintEvents:
        return false;
    default:
        return QPlatformIntegration::hasCapability(cap);
    }
}

QPlatformWindow *QOhosIntegration::createPlatformWindow(QWindow *window) const
{
    auto *platformWindow = new QOhosWindow(window);
    if (!m_primaryWindow)
        const_cast<QOhosIntegration *>(this)->m_primaryWindow = platformWindow;
    return platformWindow;
}

void QOhosIntegration::clearPrimaryWindow(QOhosWindow *window)
{
    if (m_primaryWindow == window)
        m_primaryWindow = nullptr;
}

QPlatformBackingStore *QOhosIntegration::createPlatformBackingStore(QWindow *window) const
{
    return new QOhosBackingStore(window);
}

#ifndef QT_NO_OPENGL
QPlatformOpenGLContext *QOhosIntegration::createPlatformOpenGLContext(QOpenGLContext *context) const
{
    const EGLDisplay display = ensureEglDisplay();
    if (display == EGL_NO_DISPLAY)
        return nullptr;

    QSurfaceFormat format = context->format();
    if (format.renderableType() == QSurfaceFormat::DefaultRenderableType)
        format.setRenderableType(QSurfaceFormat::OpenGLES);
    if (format.majorVersion() <= 0)
        format.setVersion(2, 0);

    return new QOhosEGLContext(format, context->shareHandle(), display);
}

QPlatformOffscreenSurface *QOhosIntegration::createPlatformOffscreenSurface(QOffscreenSurface *surface) const
{
    const EGLDisplay display = ensureEglDisplay();
    if (display == EGL_NO_DISPLAY)
        return nullptr;
    return new QEGLPbuffer(display, surface->requestedFormat(), surface);
}
#endif // QT_NO_OPENGL

QAbstractEventDispatcher *QOhosIntegration::createEventDispatcher() const
{
    return new QOhosEventDispatcher;
}

QPlatformFontDatabase *QOhosIntegration::fontDatabase() const
{
    if (!m_fontDatabase)
        m_fontDatabase.reset(new QOhosFontDatabase);
    return m_fontDatabase.data();
}

QPlatformClipboard *QOhosIntegration::clipboard() const
{
#ifndef QT_NO_CLIPBOARD
    if (!m_clipboard)
        m_clipboard.reset(new QOhosClipboard);
    return m_clipboard.data();
#else
    return nullptr;
#endif
}

QPlatformInputContext *QOhosIntegration::inputContext() const
{
    if (!m_inputContext)
        m_inputContext.reset(new QOhosInputContext);
    return m_inputContext.data();
}

QPlatformServices *QOhosIntegration::services() const
{
    if (!m_services)
        m_services.reset(new QOhosServices);
    return m_services.data();
}

QPlatformNativeInterface *QOhosIntegration::nativeInterface() const
{
    if (!m_nativeInterface)
        m_nativeInterface.reset(new QOhosNativeInterface);
    return m_nativeInterface.data();
}

QPlatformTheme *QOhosIntegration::createPlatformTheme(const QString &name) const
{
    if (name.isEmpty() || !name.compare(QStringLiteral("ohos"), Qt::CaseInsensitive)) {
        if (!m_theme)
            m_theme.reset(new QOhosTheme);
        return m_theme.data();
    }
    return nullptr;
}

QStringList QOhosIntegration::themeNames() const
{
    return { QStringLiteral("ohos") };
}

QVariant QOhosIntegration::styleHint(StyleHint hint) const
{
    switch (hint) {
    case CursorFlashTime:
        return 500;
    case KeyboardAutoRepeatRate:
        return 30;
    case ShowIsFullScreen:
        return true;
    case SetFocusOnTouchRelease:
        return true;
    case ShowShortcutsInContextMenus:
        return true;
    default:
        return QPlatformIntegration::styleHint(hint);
    }
}

Qt::KeyboardModifiers QOhosIntegration::queryKeyboardModifiers() const
{
    return m_keyModifiers;
}

#ifndef QT_NO_OPENGL
QOpenGLContext::OpenGLModuleType QOhosIntegration::openGLModuleType()
{
    return QOpenGLContext::LibGLES;
}
#endif

void QOhosIntegration::initialize()
{
    QPlatformIntegration::initialize();

    if (!m_touchDevice) {
        m_touchDevice = new QPointingDevice(
            QStringLiteral("ohos-touchscreen"), 1,
            QInputDevice::DeviceType::TouchScreen,
            QPointingDevice::PointerType::Finger,
            QPointingDevice::Capability::Position
                | QPointingDevice::Capability::Area
                | QPointingDevice::Capability::Pressure
                | QPointingDevice::Capability::NormalizedPosition,
            10, 0);
        QWindowSystemInterface::registerInputDevice(m_touchDevice);
    }
    if (!m_mouseDevice) {
        m_mouseDevice = new QPointingDevice(
            QStringLiteral("ohos-mouse"), 2,
            QInputDevice::DeviceType::Mouse,
            QPointingDevice::PointerType::Generic,
            QPointingDevice::Capability::Position
                | QPointingDevice::Capability::Hover
                | QPointingDevice::Capability::Scroll,
            1, 8);
        QWindowSystemInterface::registerInputDevice(m_mouseDevice);
    }
}

void QOhosIntegration::destroy()
{
    m_services.reset();
    m_inputContext.reset();
    m_clipboard.reset();
    m_nativeInterface.reset();
    m_theme.reset();
    m_fontDatabase.reset();
}

void QOhosIntegration::sync()
{
    QWindowSystemInterface::flushWindowSystemEvents();
}

EGLDisplay QOhosIntegration::eglDisplay() const
{
    return m_eglDisplay;
}

EGLDisplay QOhosIntegration::ensureEglDisplay() const
{
    if (m_eglInitialized)
        return m_eglDisplay;
    m_eglInitialized = true;

    EGLDisplay display = eglGetDisplay(EGL_DEFAULT_DISPLAY);
    if (display == EGL_NO_DISPLAY) {
        qCWarning(lcQpaOhos) << "eglGetDisplay(EGL_DEFAULT_DISPLAY) failed";
        return EGL_NO_DISPLAY;
    }
    EGLint major = 0;
    EGLint minor = 0;
    if (!eglInitialize(display, &major, &minor)) {
        qCWarning(lcQpaOhos) << "eglInitialize failed:" << Qt::hex << eglGetError();
        return EGL_NO_DISPLAY;
    }
    eglBindAPI(EGL_OPENGL_ES_API);
    qCDebug(lcQpaOhos) << "EGL initialized, version" << major << '.' << minor;
    m_eglDisplay = display;
    return m_eglDisplay;
}

void QOhosIntegration::setScreenSize(const QSize &size)
{
    updatePrimaryScreenSize(size);
}

void QOhosIntegration::updatePrimaryScreenSize(const QSize &size)
{
    if (!m_screen || size.isEmpty())
        return;
    const QRect newGeometry(QPoint(0, 0), size);
    if (m_screen->geometry() == newGeometry)
        return;
    m_screen->setGeometry(newGeometry);
    if (QScreen *screen = m_screen->screen()) {
        QWindowSystemInterface::handleScreenGeometryChange(screen, newGeometry, newGeometry);
    }
}

void QOhosIntegration::handleSurfaceCreated(OHNativeWindow *nativeWindow, const QSize &size)
{
    qCDebug(lcQpaOhos) << "XComponent surface created:" << nativeWindow << size;
    m_nativeWindow = nativeWindow;
    if (!size.isEmpty()) {
        m_surfaceSize = size;
        updatePrimaryScreenSize(size);
        if (m_primaryWindow)
            m_primaryWindow->updateSurfaceSize(size);
    }
    if (m_primaryWindow)
        m_primaryWindow->attachNativeWindow(m_nativeWindow, size);
}

void QOhosIntegration::handleSurfaceChanged(const QSize &size)
{
    if (size.isEmpty())
        return;
    qCDebug(lcQpaOhos) << "XComponent surface changed:" << size;
    m_surfaceSize = size;
    updatePrimaryScreenSize(size);
    if (m_primaryWindow)
        m_primaryWindow->updateSurfaceSize(size);
}

void QOhosIntegration::handleSurfaceDestroyed()
{
    qCDebug(lcQpaOhos) << "XComponent surface destroyed";
    m_nativeWindow = nullptr;
    if (m_primaryWindow)
        m_primaryWindow->detachNativeWindow();
}

void QOhosIntegration::handleTouchEvent(const OH_NativeXComponent_TouchEvent &event)
{
    if (!m_primaryWindow)
        return;
    QWindow *window = m_primaryWindow->window();
    if (!window || !m_touchDevice)
        return;

    if (event.type == OH_NATIVEXCOMPONENT_CANCEL) {
        QWindowSystemInterface::handleTouchCancelEvent(window, m_touchDevice, m_keyModifiers);
        return;
    }

    const QSize surface = m_primaryWindow->surfaceSize();
    QList<QWindowSystemInterface::TouchPoint> points;
    points.reserve(int(event.numPoints));
    for (uint32_t i = 0; i < event.numPoints; ++i) {
        const OH_NativeXComponent_TouchPoint &tp = event.touchPoints[i];
        QWindowSystemInterface::TouchPoint point;
        point.id = tp.id;
        point.uniqueId = tp.id;
        point.pressure = tp.force > 0.0f ? qreal(tp.force) : 0.5;
        const qreal radius = tp.size > 0.0 ? qreal(tp.size) * 0.5 : 4.0;
        point.area = QRectF(tp.x - radius, tp.y - radius, radius * 2.0, radius * 2.0);
        switch (tp.type) {
        case OH_NATIVEXCOMPONENT_DOWN:
            point.state = QEventPoint::State::Pressed;
            break;
        case OH_NATIVEXCOMPONENT_UP:
            point.state = QEventPoint::State::Released;
            break;
        case OH_NATIVEXCOMPONENT_MOVE:
            point.state = QEventPoint::State::Updated;
            break;
        default:
            point.state = QEventPoint::State::Stationary;
            break;
        }
        if (!surface.isEmpty()) {
            point.normalPosition = QPointF(qreal(tp.x) / qreal(surface.width()),
                                           qreal(tp.y) / qreal(surface.height()));
        }
        points.append(point);
    }

    if (!points.isEmpty())
        QWindowSystemInterface::handleTouchEvent(window, m_touchDevice, points, m_keyModifiers);
}

static Qt::MouseButton ohosButtonToQt(int button)
{
    switch (button) {
    case OH_NATIVEXCOMPONENT_LEFT_BUTTON:
        return Qt::LeftButton;
    case OH_NATIVEXCOMPONENT_RIGHT_BUTTON:
        return Qt::RightButton;
    case OH_NATIVEXCOMPONENT_MIDDLE_BUTTON:
        return Qt::MiddleButton;
    case OH_NATIVEXCOMPONENT_BACK_BUTTON:
        return Qt::BackButton;
    case OH_NATIVEXCOMPONENT_FORWARD_BUTTON:
        return Qt::ForwardButton;
    default:
        return Qt::NoButton;
    }
}

void QOhosIntegration::handleMouseEvent(const OH_NativeXComponent_MouseEvent &event)
{
    if (!m_primaryWindow)
        return;
    QWindow *window = m_primaryWindow->window();
    if (!window)
        return;

    m_lastMousePos = QPointF(event.x, event.y);
    m_lastGlobalMousePos = QPointF(event.screenX, event.screenY);

    QEvent::Type type = QEvent::None;
    Qt::MouseButton button = Qt::NoButton;
    switch (event.action) {
    case OH_NATIVEXCOMPONENT_MOUSE_PRESS:
        type = QEvent::MouseButtonPress;
        button = ohosButtonToQt(event.button);
        if (button != Qt::NoButton)
            m_mouseButtons |= button;
        break;
    case OH_NATIVEXCOMPONENT_MOUSE_RELEASE:
        type = QEvent::MouseButtonRelease;
        button = ohosButtonToQt(event.button);
        if (button != Qt::NoButton)
            m_mouseButtons &= ~button;
        break;
    case OH_NATIVEXCOMPONENT_MOUSE_MOVE:
        type = QEvent::MouseMove;
        break;
    default:
        return;
    }

    QWindowSystemInterface::handleMouseEvent(window, m_lastMousePos, m_lastGlobalMousePos,
                                             m_mouseButtons, button, type, m_keyModifiers);
}

void QOhosIntegration::handleHoverEvent(bool hover)
{
    if (!m_primaryWindow)
        return;
    QWindow *window = m_primaryWindow->window();
    if (!window)
        return;
    if (hover)
        QWindowSystemInterface::handleEnterEvent(window, m_lastMousePos, m_lastGlobalMousePos);
    else
        QWindowSystemInterface::handleLeaveEvent(window);
}

void QOhosIntegration::handleKeyEvent(int ohosKey, bool pressed)
{
    if (!m_primaryWindow)
        return;
    QWindow *window = m_primaryWindow->window();
    if (!window)
        return;

    if (QOhosKeyConverter::isModifierKey(ohosKey)) {
        const Qt::KeyboardModifiers mod = QOhosKeyConverter::modifiersForKey(ohosKey);
        if (pressed)
            m_keyModifiers |= mod;
        else
            m_keyModifiers &= ~mod;
    }

    const Qt::Key key = QOhosKeyConverter::toQtKey(ohosKey);
    if (key == Qt::Key_unknown)
        return;

    const QEvent::Type type = pressed ? QEvent::KeyPress : QEvent::KeyRelease;
    const QString text = pressed ? QOhosKeyConverter::toQtText(ohosKey, m_keyModifiers)
                                 : QString();
    QWindowSystemInterface::handleKeyEvent(window, type, key, m_keyModifiers, text, false, 1);
}

void QOhosIntegration::handleFocusEvent(bool focused)
{
    if (m_focused == focused)
        return;
    m_focused = focused;
    if (!m_primaryWindow)
        return;
    QWindowSystemInterface::handleFocusWindowChanged(
        focused ? m_primaryWindow->window() : nullptr, Qt::ActiveWindowFocusReason);
}

QT_END_NAMESPACE
