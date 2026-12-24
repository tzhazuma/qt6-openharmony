// Copyright (C) 2026 tzhazuma
// SPDX-License-Identifier: LicenseRef-Qt-Commercial OR LGPL-3.0-only OR GPL-2.0-only OR GPL-3.0-only

#ifndef QOHOSKEYCONVERTER_H
#define QOHOSKEYCONVERTER_H

#include <QtCore/qnamespace.h>
#include <QtCore/qstring.h>

QT_BEGIN_NAMESPACE

// Translates OH_NativeXComponent_KeyCode values (ace/xcomponent/native_xcomponent_key_event.h)
// into Qt key codes, keyboard modifiers and text.
namespace QOhosKeyConverter {

bool isModifierKey(int ohosKey);
Qt::KeyboardModifiers modifiersForKey(int ohosKey);
Qt::Key toQtKey(int ohosKey);
QString toQtText(int ohosKey, Qt::KeyboardModifiers modifiers);

} // namespace QOhosKeyConverter

QT_END_NAMESPACE

#endif // QOHOSKEYCONVERTER_H
