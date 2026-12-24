// Copyright (C) 2026 tzhazuma
// SPDX-License-Identifier: LicenseRef-Qt-Commercial OR LGPL-3.0-only OR GPL-2.0-only OR GPL-3.0-only

#ifndef QOHOSBACKINGSTORE_H
#define QOHOSBACKINGSTORE_H

#include <qpa/qplatformbackingstore.h>

#include <QtGui/QImage>

QT_BEGIN_NAMESPACE

// Raster backing store for the OHOS QPA plugin. Paints into a QImage which is copied into
// an OHNativeWindowBuffer when flushed (see QOhosWindow::flushRaster()).
class QOhosBackingStore : public QPlatformBackingStore
{
public:
    explicit QOhosBackingStore(QWindow *window);
    ~QOhosBackingStore() override;

    QPaintDevice *paintDevice() override;
    void flush(QWindow *window, const QRegion &region, const QPoint &offset) override;
    void resize(const QSize &size, const QRegion &staticContents) override;
    bool scroll(const QRegion &area, int dx, int dy) override;
    QImage toImage() const override { return m_image; }

private:
    void ensureImage(const QSize &size);

    QImage m_image;
};

QT_END_NAMESPACE

#endif // QOHOSBACKINGSTORE_H
