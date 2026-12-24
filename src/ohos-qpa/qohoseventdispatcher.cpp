// Copyright (C) 2026 tzhazuma
// SPDX-License-Identifier: LicenseRef-Qt-Commercial OR LGPL-3.0-only OR GPL-2.0-only OR GPL-3.0-only

#include "qohoseventdispatcher.h"
#include "qohoswindow.h"
#include "qohosintegration.h"

#include <qpa/qwindowsysteminterface.h>

#include <QtCore/QCoreApplication>
#include <QtCore/QMetaObject>
#include <QtCore/QThread>

#include <cstring>

QT_BEGIN_NAMESPACE

static QOhosEventDispatcher *s_instance = nullptr;

QOhosEventDispatcher::QOhosEventDispatcher(QObject *parent)
    : QUnixEventDispatcherQPA(parent)
{
    s_instance = this;

    static const char vsyncName[] = "qt6-ohos-vsync";
    m_vsync = OH_NativeVSync_Create(vsyncName, unsigned(std::strlen(vsyncName)));
    if (!m_vsync)
        qCWarning(QOhosIntegration::loggingCategory()) << "OH_NativeVSync_Create failed;"
                                                         " falling back to timer-based updates";
}

QOhosEventDispatcher::~QOhosEventDispatcher()
{
    if (m_vsync) {
        OH_NativeVSync_Destroy(m_vsync);
        m_vsync = nullptr;
    }
    if (s_instance == this)
        s_instance = nullptr;
}

QOhosEventDispatcher *QOhosEventDispatcher::instance()
{
    return s_instance;
}

bool QOhosEventDispatcher::processEvents(QEventLoop::ProcessEventsFlags flags)
{
    return QUnixEventDispatcherQPA::processEvents(flags);
}

void QOhosEventDispatcher::requestUpdate(QOhosWindow *window)
{
    if (!window)
        return;

    if (!m_vsync) {
        // No vsync service available: fall back to a queued delivery on the Qt event loop.
        QMetaObject::invokeMethod(window->window(), [window]() {
            if (window->hasPendingUpdateRequest())
                window->deliverUpdateRequest();
        }, Qt::QueuedConnection);
        return;
    }

    if (!m_pendingUpdates.contains(window))
        m_pendingUpdates.append(window);
    ensureFrameRequested();
}

void QOhosEventDispatcher::removeUpdate(QOhosWindow *window)
{
    m_pendingUpdates.removeAll(window);
}

void QOhosEventDispatcher::ensureFrameRequested()
{
    if (!m_vsync || m_frameRequested)
        return;
    m_frameRequested = true;
    if (OH_NativeVSync_RequestFrame(m_vsync, &QOhosEventDispatcher::frameCallback, this) != 0) {
        m_frameRequested = false;
        qCWarning(QOhosIntegration::loggingCategory()) << "OH_NativeVSync_RequestFrame failed";
    }
}

void QOhosEventDispatcher::frameCallback(long long timestamp, void *data)
{
    Q_UNUSED(timestamp);
    auto *dispatcher = static_cast<QOhosEventDispatcher *>(data);
    // Invoked on the OHOS vsync thread: hop over to the Qt main thread.
    QMetaObject::invokeMethod(dispatcher, "processFrame", Qt::QueuedConnection);
}

void QOhosEventDispatcher::processFrame()
{
    m_frameRequested = false;

    const QList<QOhosWindow *> pending = m_pendingUpdates;
    m_pendingUpdates.clear();
    for (QOhosWindow *window : pending) {
        if (window)
            window->deliverPendingUpdate();
    }

    if (!m_pendingUpdates.isEmpty())
        ensureFrameRequested();
}

QT_END_NAMESPACE
