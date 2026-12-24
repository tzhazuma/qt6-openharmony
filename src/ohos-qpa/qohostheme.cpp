// Copyright (C) 2026 tzhazuma
// SPDX-License-Identifier: LicenseRef-Qt-Commercial OR LGPL-3.0-only OR GPL-2.0-only OR GPL-3.0-only

#include "qohostheme.h"

#include <QtCore/QVariant>
#include <QtGui/QFontDatabase>
#include <qpa/qplatformdialoghelper.h>

QT_BEGIN_NAMESPACE

QOhosTheme::QOhosTheme()
{
    m_palette = QPalette();

    m_systemFont.setFamilies({ QStringLiteral("HarmonyOS Sans SC"),
                               QStringLiteral("HarmonyOS Sans"),
                               QStringLiteral("sans-serif") });
    m_systemFont.setPointSizeF(10.0);

    m_fixedFont.setFamilies({ QStringLiteral("HarmonyOS Sans Mono"),
                              QStringLiteral("monospace") });
    m_fixedFont.setStyleHint(QFont::Monospace);
    m_fixedFont.setPointSizeF(10.0);

    m_fonts.insert(QPlatformTheme::SystemFont, m_systemFont);
    m_fonts.insert(QPlatformTheme::FixedFont, m_fixedFont);
    m_fonts.insert(QPlatformTheme::SmallFont, m_systemFont);
    m_fonts.insert(QPlatformTheme::MiniFont, m_systemFont);
    m_fonts.insert(QPlatformTheme::TitleBarFont, m_systemFont);
    m_fonts.insert(QPlatformTheme::MenuFont, m_systemFont);
    m_fonts.insert(QPlatformTheme::MenuBarFont, m_systemFont);
    m_fonts.insert(QPlatformTheme::MenuItemFont, m_systemFont);
    m_fonts.insert(QPlatformTheme::MessageBoxFont, m_systemFont);
    m_fonts.insert(QPlatformTheme::LabelFont, m_systemFont);
    m_fonts.insert(QPlatformTheme::TipLabelFont, m_systemFont);
    m_fonts.insert(QPlatformTheme::StatusBarFont, m_systemFont);
    m_fonts.insert(QPlatformTheme::PushButtonFont, m_systemFont);
    m_fonts.insert(QPlatformTheme::HeaderViewFont, m_systemFont);
    m_fonts.insert(QPlatformTheme::ListViewFont, m_systemFont);
    m_fonts.insert(QPlatformTheme::ListBoxFont, m_systemFont);
    m_fonts.insert(QPlatformTheme::ComboMenuItemFont, m_systemFont);
    m_fonts.insert(QPlatformTheme::ComboLineEditFont, m_systemFont);
    m_fonts.insert(QPlatformTheme::CheckBoxFont, m_systemFont);
    m_fonts.insert(QPlatformTheme::RadioButtonFont, m_systemFont);
    m_fonts.insert(QPlatformTheme::ToolButtonFont, m_systemFont);
    m_fonts.insert(QPlatformTheme::ItemViewFont, m_systemFont);
    m_fonts.insert(QPlatformTheme::TabButtonFont, m_systemFont);
    m_fonts.insert(QPlatformTheme::EditorFont, m_systemFont);
    m_fonts.insert(QPlatformTheme::GroupBoxTitleFont, m_systemFont);
}

QOhosTheme::~QOhosTheme() = default;

const QPalette *QOhosTheme::palette(Palette type) const
{
    if (type == SystemPalette)
        return &m_palette;
    return QPlatformTheme::palette(type);
}

const QFont *QOhosTheme::font(Font type) const
{
    const auto it = m_fonts.constFind(int(type));
    if (it != m_fonts.constEnd())
        return &it.value();
    return nullptr;
}

QVariant QOhosTheme::themeHint(ThemeHint hint) const
{
    switch (hint) {
    case QPlatformTheme::KeyboardScheme:
        return QVariant(int(QPlatformTheme::X11KeyboardScheme));
    case QPlatformTheme::StyleNames:
        return QVariant(QStringList { QStringLiteral("Fusion") });
    case QPlatformTheme::DialogButtonBoxLayout:
        return QVariant(QPlatformDialogHelper::AndroidLayout);
    case QPlatformTheme::ShowShortcutsInContextMenus:
        return QVariant(true);
    case QPlatformTheme::ContextMenuOnMouseRelease:
        return QVariant(true);
    default:
        return QPlatformTheme::themeHint(hint);
    }
}

bool QOhosTheme::usePlatformNativeDialog(DialogType type) const
{
    Q_UNUSED(type);
    return false;
}

QPlatformDialogHelper *QOhosTheme::createPlatformDialogHelper(DialogType type) const
{
    Q_UNUSED(type);
    return nullptr;
}

Qt::ColorScheme QOhosTheme::colorScheme() const
{
    return Qt::ColorScheme::Unknown;
}

QT_END_NAMESPACE
