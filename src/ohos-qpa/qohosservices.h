// Copyright (C) 2026 tzhazuma
// SPDX-License-Identifier: LicenseRef-Qt-Commercial OR LGPL-3.0-only OR GPL-2.0-only OR GPL-3.0-only

#ifndef QOHOSSERVICES_H
#define QOHOSSERVICES_H

#include <qpa/qplatformservices.h>

QT_BEGIN_NAMESPACE

// Platform services. openUrl()/openDocument() always fail (return false): launching URLs
// or documents on OHOS goes through the ArkTS Ability/Want mechanism which is not part of
// the NDK subset linked here.
class QOhosServices : public QPlatformServices
{
public:
    QOhosServices();
    ~QOhosServices() override;

    bool openUrl(const QUrl &url) override;
    bool openDocument(const QUrl &url) override;
    QByteArray desktopEnvironment() const override;
};

QT_END_NAMESPACE

#endif // QOHOSSERVICES_H
