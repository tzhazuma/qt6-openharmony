// Copyright (C) 2026 tzhazuma
// SPDX-License-Identifier: LicenseRef-Qt-Commercial OR LGPL-3.0-only OR GPL-2.0-only OR GPL-3.0-only

#include "qohosbackingstore.h"
#include "qohoswindow.h"

#include <QtGui/QWindow>

QT_BEGIN_NAMESPACE

QOhosBackingStore::QOhosBackingStore(QWindow *window)
    : QPlatformBackingStore(window)
{
    ensureImage(window->size());
}

QOhosBackingStore::~QOhosBackingStore() = default;

void QOhosBackingStore::ensureImage(const QSize &size)
{
    const QSize target = size.isEmpty() ? QSize(1, 1) : size;
    if (m_image.size() == target)
        return;
    m_image = QImage(target, QImage::Format_ARGB32_Premultiplied);
    if (window())
        m_image.setDevicePixelRatio(window()->devicePixelRatio());
    m_image.fill(Qt::transparent);
}

QPaintDevice *QOhosBackingStore::paintDevice()
{
    return &m_image;
}

void QOhosBackingStore::flush(QWindow *window, const QRegion &region, const QPoint &offset)
{
    if (!window || m_image.isNull())
        return;

    auto *platformWindow = static_cast<QOhosWindow *>(window->handle());
    if (!platformWindow)
        return;

    platformWindow->flushRaster(m_image, region, offset);
}

void QOhosBackingStore::resize(const QSize &size, const QRegion &staticContents)
{
    Q_UNUSED(staticContents);
    ensureImage(size);
}

bool QOhosBackingStore::scroll(const QRegion &area, int dx, int dy)
{
    Q_UNUSED(area);
    Q_UNUSED(dx);
    Q_UNUSED(dy);
    // No accelerated scroll: report failure so that Qt repaints the exposed region.
    return false;
}

QT_END_NAMESPACE
