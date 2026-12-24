// Copyright (C) 2026 tzhazuma
// SPDX-License-Identifier: LicenseRef-Qt-Commercial OR LGPL-3.0-only OR GPL-2.0-only OR GPL-3.0-only

#include "qohosservices.h"

#include <QtCore/QUrl>

QT_BEGIN_NAMESPACE

QOhosServices::QOhosServices() = default;

QOhosServices::~QOhosServices() = default;

bool QOhosServices::openUrl(const QUrl &url)
{
    Q_UNUSED(url);
    return false;
}

bool QOhosServices::openDocument(const QUrl &url)
{
    Q_UNUSED(url);
    return false;
}

QByteArray QOhosServices::desktopEnvironment() const
{
    return QByteArrayLiteral("OHOS");
}

QT_END_NAMESPACE
