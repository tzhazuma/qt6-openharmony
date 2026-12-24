// Copyright (C) 2026 tzhazuma
// SPDX-License-Identifier: LicenseRef-Qt-Commercial OR LGPL-3.0-only OR GPL-2.0-only OR GPL-3.0-only

#include "qohosxcomponent.h"
#include "qohosintegration.h"

#include <QtCore/QCoreApplication>
#include <QtCore/QMetaObject>
#include <QtCore/QThread>

#include <functional>

QT_BEGIN_NAMESPACE

namespace {

// Runs @p fn on the Qt main thread. XComponent callbacks are normally delivered on the
// ArkUI main thread which is also the NAPI/Qt thread, but hop through the event queue if
// they ever arrive from another thread.
void runOnMainThread(QObject *context, std::function<void()> fn)
{
    QCoreApplication *app = QCoreApplication::instance();
    if (!app || QThread::currentThread() == app->thread())
        fn();
    else
        QMetaObject::invokeMethod(context, std::move(fn), Qt::QueuedConnection);
}

} // namespace

QOhosXComponent *QOhosXComponent::instance()
{
    static QOhosXComponent *s_instance = nullptr;
    if (!s_instance)
        s_instance = new QOhosXComponent;
    return s_instance;
}

QOhosXComponent::QOhosXComponent()
{
    if (QCoreApplication *app = QCoreApplication::instance())
        moveToThread(app->thread());
}

QOhosXComponent::~QOhosXComponent() = default;

QOhosXComponent *QOhosXComponent::selfFor(OH_NativeXComponent *component)
{
    QOhosXComponent *self = instance();
    if (!self || !component || self->m_component != component)
        return nullptr;
    return self;
}

QSize QOhosXComponent::querySize(OH_NativeXComponent *component, const void *window)
{
    uint64_t width = 0;
    uint64_t height = 0;
    if (OH_NativeXComponent_GetXComponentSize(component, window, &width, &height)
            != OH_NATIVEXCOMPONENT_RESULT_SUCCESS) {
        return QSize();
    }
    return QSize(int(width), int(height));
}

bool QOhosXComponent::attach(OH_NativeXComponent *component)
{
    if (!component)
        return false;

    QOhosXComponent *self = instance();
    if (self->m_component == component && self->m_callbacksRegistered)
        return true;

    if (self->m_component && self->m_component != component)
        detach(self->m_component);

    self->m_component = component;

    static OH_NativeXComponent_Callback callbacks = []() {
        OH_NativeXComponent_Callback cb{};
        cb.OnSurfaceCreated = &QOhosXComponent::onSurfaceCreated;
        cb.OnSurfaceChanged = &QOhosXComponent::onSurfaceChanged;
        cb.OnSurfaceDestroyed = &QOhosXComponent::onSurfaceDestroyed;
        cb.DispatchTouchEvent = &QOhosXComponent::dispatchTouchEvent;
        return cb;
    }();

    static OH_NativeXComponent_MouseEvent_Callback mouseCallbacks = {
        &QOhosXComponent::dispatchMouseEvent,
        &QOhosXComponent::dispatchHoverEvent,
    };

    const int32_t cbResult = OH_NativeXComponent_RegisterCallback(component, &callbacks);
    const int32_t mouseResult =
        OH_NativeXComponent_RegisterMouseEventCallback(component, &mouseCallbacks);
    OH_NativeXComponent_RegisterKeyEventCallback(component, &QOhosXComponent::dispatchKeyEvent);
    OH_NativeXComponent_RegisterFocusEventCallback(component, &QOhosXComponent::onFocusEvent);
    OH_NativeXComponent_RegisterBlurEventCallback(component, &QOhosXComponent::onBlurEvent);

    if (cbResult != OH_NATIVEXCOMPONENT_RESULT_SUCCESS) {
        qCWarning(QOhosIntegration::loggingCategory())
            << "OH_NativeXComponent_RegisterCallback failed:" << cbResult;
        self->m_component = nullptr;
        return false;
    }
    if (mouseResult != OH_NATIVEXCOMPONENT_RESULT_SUCCESS) {
        qCWarning(QOhosIntegration::loggingCategory())
            << "OH_NativeXComponent_RegisterMouseEventCallback failed:" << mouseResult;
    }

    char id[128] = {};
    uint64_t idLen = sizeof(id) - 1;
    if (OH_NativeXComponent_GetXComponentId(component, id, &idLen) == OH_NATIVEXCOMPONENT_RESULT_SUCCESS)
        qCDebug(QOhosIntegration::loggingCategory()) << "attached to XComponent" << id;
    else
        qCDebug(QOhosIntegration::loggingCategory()) << "attached to XComponent";

    self->m_callbacksRegistered = true;
    return true;
}

void QOhosXComponent::detach(OH_NativeXComponent *component)
{
    QOhosXComponent *self = instance();
    if (self->m_component != component)
        return;
    self->m_component = nullptr;
    self->m_nativeWindow = nullptr;
    self->m_callbacksRegistered = false;
}

void QOhosXComponent::onSurfaceCreated(OH_NativeXComponent *component, void *window)
{
    QOhosXComponent *self = selfFor(component);
    if (!self)
        return;

    const QSize size = querySize(component, window);
    auto *nativeWindow = reinterpret_cast<OHNativeWindow *>(window);
    runOnMainThread(self, [self, nativeWindow, size]() {
        self->m_nativeWindow = nativeWindow;
        self->m_surfaceSize = size;
        if (QOhosIntegration *integration = QOhosIntegration::instance())
            integration->handleSurfaceCreated(nativeWindow, size);
    });
}

void QOhosXComponent::onSurfaceChanged(OH_NativeXComponent *component, void *window)
{
    QOhosXComponent *self = selfFor(component);
    if (!self)
        return;

    const QSize size = querySize(component, window);
    runOnMainThread(self, [self, size]() {
        self->m_surfaceSize = size;
        if (QOhosIntegration *integration = QOhosIntegration::instance())
            integration->handleSurfaceChanged(size);
    });
}

void QOhosXComponent::onSurfaceDestroyed(OH_NativeXComponent *component, void *window)
{
    Q_UNUSED(window);
    QOhosXComponent *self = selfFor(component);
    if (!self)
        return;

    runOnMainThread(self, [self]() {
        self->m_nativeWindow = nullptr;
        if (QOhosIntegration *integration = QOhosIntegration::instance())
            integration->handleSurfaceDestroyed();
    });
}

void QOhosXComponent::dispatchTouchEvent(OH_NativeXComponent *component, void *window)
{
    QOhosXComponent *self = selfFor(component);
    if (!self)
        return;

    OH_NativeXComponent_TouchEvent event{};
    if (OH_NativeXComponent_GetTouchEvent(component, window, &event)
            != OH_NATIVEXCOMPONENT_RESULT_SUCCESS) {
        qCWarning(QOhosIntegration::loggingCategory()) << "OH_NativeXComponent_GetTouchEvent failed";
        return;
    }

    runOnMainThread(self, [event]() {
        if (QOhosIntegration *integration = QOhosIntegration::instance())
            integration->handleTouchEvent(event);
    });
}

void QOhosXComponent::dispatchMouseEvent(OH_NativeXComponent *component, void *window)
{
    QOhosXComponent *self = selfFor(component);
    if (!self)
        return;

    OH_NativeXComponent_MouseEvent event{};
    if (OH_NativeXComponent_GetMouseEvent(component, window, &event)
            != OH_NATIVEXCOMPONENT_RESULT_SUCCESS) {
        return;
    }

    runOnMainThread(self, [event]() {
        if (QOhosIntegration *integration = QOhosIntegration::instance())
            integration->handleMouseEvent(event);
    });
}

void QOhosXComponent::dispatchHoverEvent(OH_NativeXComponent *component, bool isHover)
{
    QOhosXComponent *self = selfFor(component);
    if (!self)
        return;

    runOnMainThread(self, [isHover]() {
        if (QOhosIntegration *integration = QOhosIntegration::instance())
            integration->handleHoverEvent(isHover);
    });
}

void QOhosXComponent::dispatchKeyEvent(OH_NativeXComponent *component, void *window)
{
    Q_UNUSED(window);
    QOhosXComponent *self = selfFor(component);
    if (!self)
        return;

    OH_NativeXComponent_KeyEvent *keyEvent = nullptr;
    if (OH_NativeXComponent_GetKeyEvent(component, &keyEvent) != OH_NATIVEXCOMPONENT_RESULT_SUCCESS
            || !keyEvent) {
        return;
    }

    OH_NativeXComponent_KeyAction action = OH_NATIVEXCOMPONENT_KEY_ACTION_UNKNOWN;
    OH_NativeXComponent_KeyCode code = KEY_UNKNOWN;
    if (OH_NativeXComponent_GetKeyEventAction(keyEvent, &action) != OH_NATIVEXCOMPONENT_RESULT_SUCCESS
            || OH_NativeXComponent_GetKeyEventCode(keyEvent, &code) != OH_NATIVEXCOMPONENT_RESULT_SUCCESS) {
        return;
    }

    const int ohosKey = int(code);
    const bool pressed = action == OH_NATIVEXCOMPONENT_KEY_ACTION_DOWN;
    runOnMainThread(self, [ohosKey, pressed]() {
        if (QOhosIntegration *integration = QOhosIntegration::instance())
            integration->handleKeyEvent(ohosKey, pressed);
    });
}

void QOhosXComponent::onFocusEvent(OH_NativeXComponent *component, void *window)
{
    Q_UNUSED(window);
    QOhosXComponent *self = selfFor(component);
    if (!self)
        return;
    runOnMainThread(self, []() {
        if (QOhosIntegration *integration = QOhosIntegration::instance())
            integration->handleFocusEvent(true);
    });
}

void QOhosXComponent::onBlurEvent(OH_NativeXComponent *component, void *window)
{
    Q_UNUSED(window);
    QOhosXComponent *self = selfFor(component);
    if (!self)
        return;
    runOnMainThread(self, []() {
        if (QOhosIntegration *integration = QOhosIntegration::instance())
            integration->handleFocusEvent(false);
    });
}

QT_END_NAMESPACE
