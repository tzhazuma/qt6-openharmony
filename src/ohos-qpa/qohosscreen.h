// Copyright (C) 2026 tzhazuma
// SPDX-License-Identifier: LicenseRef-Qt-Commercial OR LGPL-3.0-only OR GPL-2.0-only OR GPL-3.0-only

#ifndef QOHOSSCREEN_H
#define QOHOSSCREEN_H

#include <qpa/qplatformscreen.h>

#include <QtCore/QScopedPointer>
#include <QtCore/QSize>

QT_BEGIN_NAMESPACE

class QOhosCursor;

// A single-screen model matching the XComponent-driven OHOS surface. The geometry is updated
// from OH_NativeXComponent_GetXComponentSize() when the XComponent surface is created/resized.
class QOhosScreen : public QPlatformScreen
{
public:
    QOhosScreen();
    ~QOhosScreen() override;

    QRect geometry() const override { return m_geometry; }
    int depth() const override { return 32; }
    QImage::Format format() const override { return QImage::Format_ARGB32_Premultiplied; }
    QSizeF physicalSize() const override { return m_physicalSize; }
    QDpi logicalDpi() const override { return QDpi(m_logicalDpi, m_logicalDpi); }
    QDpi logicalBaseDpi() const override { return QDpi(96, 96); }
    qreal devicePixelRatio() const override { return m_devicePixelRatio; }
    qreal refreshRate() const override { return m_refreshRate; }
    Qt::ScreenOrientation nativeOrientation() const override { return Qt::PrimaryOrientation; }
    Qt::ScreenOrientation orientation() const override { return Qt::PrimaryOrientation; }
    QString name() const override { return m_name; }
    QString manufacturer() const override { return QStringLiteral("OpenHarmony"); }
    QString model() const override { return QStringLiteral("OpenHarmony"); }
    QPlatformCursor *cursor() const override;
    QList<QPlatformScreen *> virtualSiblings() const override;

    void setGeometry(const QRect &geometry);
    void setLogicalDpi(int dpi);
    void setDevicePixelRatio(qreal dpr);
    void setRefreshRate(qreal rate);

private:
    void updatePhysicalSize();

    QRect m_geometry;
    QSizeF m_physicalSize;
    int m_logicalDpi = 96;
    qreal m_devicePixelRatio = 1.0;
    qreal m_refreshRate = 60.0;
    QString m_name;
    QScopedPointer<QOhosCursor> m_cursor;
};

QT_END_NAMESPACE

#endif // QOHOSSCREEN_H
