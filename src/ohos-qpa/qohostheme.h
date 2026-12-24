// Copyright (C) 2026 tzhazuma
// SPDX-License-Identifier: LicenseRef-Qt-Commercial OR LGPL-3.0-only OR GPL-2.0-only OR GPL-3.0-only

#ifndef QOHOSTHEME_H
#define QOHOSTHEME_H

#include <qpa/qplatformtheme.h>

#include <QtCore/QHash>
#include <QtGui/QFont>
#include <QtGui/QPalette>

QT_BEGIN_NAMESPACE

// Minimal platform theme. System colors/fonts are the Qt defaults with HarmonyOS Sans
// preferred for the UI font when it is present in /system/fonts. Native OHOS dialogs and
// menus are not implemented (usePlatformNativeDialog() returns false; Qt falls back to
// Qt-drawn widgets/dialogs).
class QOhosTheme : public QPlatformTheme
{
public:
    explicit QOhosTheme();
    ~QOhosTheme() override;

    const QPalette *palette(Palette type = SystemPalette) const override;
    const QFont *font(Font type = SystemFont) const override;
    QVariant themeHint(ThemeHint hint) const override;
    bool usePlatformNativeDialog(DialogType type) const override;
    QPlatformDialogHelper *createPlatformDialogHelper(DialogType type) const override;
    Qt::ColorScheme colorScheme() const override;
    const QPlatformTheme *theme() const { return this; }

private:
    QPalette m_palette;
    QFont m_systemFont;
    QFont m_fixedFont;
    QHash<int, QFont> m_fonts;
};

QT_END_NAMESPACE

#endif // QOHOSTHEME_H
