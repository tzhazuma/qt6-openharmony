// Copyright (C) 2026 tzhazuma
// SPDX-License-Identifier: LicenseRef-Qt-Commercial OR LGPL-3.0-only OR GPL-2.0-only OR GPL-3.0-only

#include "qohosfontdatabase.h"

#include <QtCore/QDir>
#include <QtCore/QFileInfo>

QT_BEGIN_NAMESPACE

QOhosFontDatabase::QOhosFontDatabase() = default;

QString QOhosFontDatabase::fontDir() const
{
    const QString envDir = QString::fromLocal8Bit(qgetenv("QT_QPA_FONTDIR"));
    if (!envDir.isEmpty())
        return envDir;
    return QStringLiteral("/system/fonts");
}

void QOhosFontDatabase::populateFontDatabase()
{
    const QString dirPath = fontDir();
    // QFreeTypeFontDatabase::populateFontDatabase() scans fontDir() for *.ttf/*.otf/*.pfa/*.pfb.
    QFreeTypeFontDatabase::populateFontDatabase();

    // OHOS also ships font collections (*.ttc); register them as well.
    const QDir dir(dirPath);
    if (!dir.exists())
        return;
    const QFileInfoList collections = dir.entryInfoList({ QStringLiteral("*.ttc") }, QDir::Files);
    for (const QFileInfo &fi : collections) {
        const QByteArray file = QFile::encodeName(fi.absoluteFilePath());
        QFreeTypeFontDatabase::addTTFile(QByteArray(), file);
    }
}

QT_END_NAMESPACE
