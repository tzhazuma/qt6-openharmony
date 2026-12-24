// Copyright (C) 2026 tzhazuma
// SPDX-License-Identifier: LicenseRef-Qt-Commercial OR LGPL-3.0-only OR GPL-2.0-only OR GPL-3.0-only

#ifndef QOHOSFONTDATABASE_H
#define QOHOSFONTDATABASE_H

#include <QtGui/private/qfreetypefontdatabase_p.h>

QT_BEGIN_NAMESPACE

// FreeType backed font database. Qt's bundled FreeType (src/3rdparty/freetype) is used
// because the OpenHarmony public SDK sysroot does not ship a FreeType development package;
// only Qt's own HHFontEngineFT consumes the bundled library.
//
// OHOS system fonts live in /system/fonts (HarmonyOS Sans et al.). The directory can be
// overridden with QT_QPA_FONTDIR.
class QOhosFontDatabase : public QFreeTypeFontDatabase
{
public:
    QOhosFontDatabase();

    void populateFontDatabase() override;
    QString fontDir() const override;
};

QT_END_NAMESPACE

#endif // QOHOSFONTDATABASE_H
