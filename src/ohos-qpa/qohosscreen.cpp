// Copyright (C) 2026 tzhazuma
// SPDX-License-Identifier: LicenseRef-Qt-Commercial OR LGPL-3.0-only OR GPL-2.0-only OR GPL-3.0-only

#include "qohosscreen.h"

#include <qpa/qplatformcursor.h>

QT_BEGIN_NAMESPACE

// Minimal cursor implementation. OHOS pointer rendering is handled by the system
// (the XComponent composites its own cursor); Qt's changeCursor() requests are accepted
// but have no native setter in the public NDK.
class QOhosCursor : public QPlatformCursor
{
public:
    QOhosCursor()
    {
        QPlatformCursor::setCapabilities(Capabilities());
    }

#ifndef QT_NO_CURSOR
    void changeCursor(QCursor *windowCursor, QWindow *window) override
    {
        Q_UNUSED(windowCursor);
        Q_UNUSED(window);
    }
#endif

    QPoint pos() const override { return m_pos; }
    void setPos(const QPoint &pos) override { m_pos = pos; }

private:
    QPoint m_pos;
};

QOhosScreen::QOhosScreen()
    : m_geometry(0, 0, 1080, 2340)
    , m_name(QStringLiteral("OpenHarmony"))
    , m_cursor(new QOhosCursor)
{
    updatePhysicalSize();
}

QOhosScreen::~QOhosScreen() = default;

QPlatformCursor *QOhosScreen::cursor() const
{
    return m_cursor.data();
}

QList<QPlatformScreen *> QOhosScreen::virtualSiblings() const
{
    return { const_cast<QOhosScreen *>(this) };
}

void QOhosScreen::setGeometry(const QRect &geometry)
{
    if (geometry == m_geometry || geometry.isEmpty())
        return;
    m_geometry = geometry;
    updatePhysicalSize();
}

void QOhosScreen::setLogicalDpi(int dpi)
{
    if (dpi <= 0)
        return;
    m_logicalDpi = dpi;
    updatePhysicalSize();
}

void QOhosScreen::setDevicePixelRatio(qreal dpr)
{
    if (dpr <= 0)
        return;
    m_devicePixelRatio = dpr;
}

void QOhosScreen::setRefreshRate(qreal rate)
{
    if (rate > 0)
        m_refreshRate = rate;
}

void QOhosScreen::updatePhysicalSize()
{
    // physicalSize() is in millimetres.
    const qreal dpi = m_logicalDpi > 0 ? qreal(m_logicalDpi) : 96.0;
    m_physicalSize = QSizeF(m_geometry.width() * 25.4 / dpi, m_geometry.height() * 25.4 / dpi);
}

QT_END_NAMESPACE
