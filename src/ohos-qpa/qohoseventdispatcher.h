// Copyright (C) 2026 tzhazuma
// SPDX-License-Identifier: LicenseRef-Qt-Commercial OR LGPL-3.0-only OR GPL-2.0-only OR GPL-3.0-only

#ifndef QOHOSEVENTDISPATCHER_H
#define QOHOSEVENTDISPATCHER_H

#include <QtGui/private/qunixeventdispatcher_qpa_p.h>
#include <QtCore/QList>
#include <QtCore/QPointer>

#include <native_vsync/native_vsync.h>

QT_BEGIN_NAMESPACE

class QOhosWindow;

// Event dispatcher for the OHOS platform: a QEventDispatcherUNIX (poll + eventfd/timerfd
// based; works on OpenHarmony musl) augmented with an OH_NativeVSync frame callback that
// drives UpdateRequest delivery for windows (QOhosWindow::requestUpdate()).
class QOhosEventDispatcher : public QUnixEventDispatcherQPA
{
    Q_OBJECT

public:
    explicit QOhosEventDispatcher(QObject *parent = nullptr);
    ~QOhosEventDispatcher() override;

    static QOhosEventDispatcher *instance();

    bool processEvents(QEventLoop::ProcessEventsFlags flags) override;

    // Schedules a vsync-synchronised update request for @p window.
    void requestUpdate(QOhosWindow *window);

    // Exposed for QOhosIntegration (used by queryKeyboardModifiers() etc. via dispatcher).
    QEventLoop::ProcessEventsFlags flags() const { return m_processFlags; }

private Q_SLOTS:
    void processFrame();

private:
    static void frameCallback(long long timestamp, void *data);
    void ensureFrameRequested();

    OH_NativeVSync *m_vsync = nullptr;
    bool m_frameRequested = false;
    bool m_framePending = false;
    QEventLoop::ProcessEventsFlags m_processFlags;
    QList<QPointer<QOhosWindow>> m_pendingUpdates;
};

QT_END_NAMESPACE

#endif // QOHOSEVENTDISPATCHER_H
