// Copyright (C) 2026 tzhazuma
// SPDX-License-Identifier: LicenseRef-Qt-Commercial OR LGPL-3.0-only OR GPL-2.0-only OR GPL-3.0-only
//
// OpenHarmony (OHOS) platform integration plugin entry point.
//
// The plugin is modeled after Qt's own QPA plugins (minimal/offscreen/android) and
// the OpenHarmony Qt ports published by OpenHarmony SIG Qt and the upstream Qt OHOS
// port (see README.md for references and license notes).

#include <qpa/qplatformintegrationplugin.h>
#include "qohosintegration.h"

QT_BEGIN_NAMESPACE

using namespace Qt::StringLiterals;

class QOhosIntegrationPlugin : public QPlatformIntegrationPlugin
{
    Q_OBJECT
    Q_PLUGIN_METADATA(IID QPlatformIntegrationFactoryInterface_iid FILE "ohos.json")

public:
    QPlatformIntegration *create(const QString &system, const QStringList &paramList) override;
};

QPlatformIntegration *QOhosIntegrationPlugin::create(const QString &system, const QStringList &paramList)
{
    if (!system.compare("ohos"_L1, Qt::CaseInsensitive))
        return new QOhosIntegration(paramList);

    return nullptr;
}

QT_END_NAMESPACE

#include "main.moc"
