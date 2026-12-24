// Copyright (C) 2026 tzhazuma
// SPDX-License-Identifier: LicenseRef-Qt-Commercial OR LGPL-3.0-only OR GPL-2.0-only OR GPL-3.0-only

#include "qohosclipboard.h"

QT_BEGIN_NAMESPACE

QOhosClipboard::QOhosClipboard() = default;

QOhosClipboard::~QOhosClipboard() = default;

QMimeData *QOhosClipboard::mimeData(QClipboard::Mode mode)
{
    if (mode != QClipboard::Clipboard)
        return nullptr;
    return QPlatformClipboard::mimeData(mode);
}

void QOhosClipboard::setMimeData(QMimeData *data, QClipboard::Mode mode)
{
    if (mode != QClipboard::Clipboard)
        return;
    QPlatformClipboard::setMimeData(data, mode);
}

bool QOhosClipboard::supportsMode(QClipboard::Mode mode) const
{
    return mode == QClipboard::Clipboard;
}

bool QOhosClipboard::ownsMode(QClipboard::Mode mode) const
{
    // The backing storage is in-process, so the application owns the data it set.
    return mode == QClipboard::Clipboard;
}

QT_END_NAMESPACE
