// Copyright (C) 2026 tzhazuma
// SPDX-License-Identifier: LicenseRef-Qt-Commercial OR LGPL-3.0-only OR GPL-2.0-only OR GPL-3.0-only

#include "qohoskeyconverter.h"

#include <ace/xcomponent/native_xcomponent_key_event.h>

QT_BEGIN_NAMESPACE

namespace QOhosKeyConverter {

bool isModifierKey(int ohosKey)
{
    switch (ohosKey) {
    case KEY_SHIFT_LEFT:
    case KEY_SHIFT_RIGHT:
    case KEY_CTRL_LEFT:
    case KEY_CTRL_RIGHT:
    case KEY_ALT_LEFT:
    case KEY_ALT_RIGHT:
    case KEY_META_LEFT:
    case KEY_META_RIGHT:
        return true;
    default:
        return false;
    }
}

Qt::KeyboardModifiers modifiersForKey(int ohosKey)
{
    switch (ohosKey) {
    case KEY_SHIFT_LEFT:
    case KEY_SHIFT_RIGHT:
        return Qt::ShiftModifier;
    case KEY_CTRL_LEFT:
    case KEY_CTRL_RIGHT:
        return Qt::ControlModifier;
    case KEY_ALT_LEFT:
    case KEY_ALT_RIGHT:
        return Qt::AltModifier;
    case KEY_META_LEFT:
    case KEY_META_RIGHT:
        return Qt::MetaModifier;
    default:
        return Qt::NoModifier;
    }
}

Qt::Key toQtKey(int ohosKey)
{
    switch (ohosKey) {
    case KEY_0: return Qt::Key_0;
    case KEY_1: return Qt::Key_1;
    case KEY_2: return Qt::Key_2;
    case KEY_3: return Qt::Key_3;
    case KEY_4: return Qt::Key_4;
    case KEY_5: return Qt::Key_5;
    case KEY_6: return Qt::Key_6;
    case KEY_7: return Qt::Key_7;
    case KEY_8: return Qt::Key_8;
    case KEY_9: return Qt::Key_9;
    case KEY_STAR: return Qt::Key_Asterisk;
    case KEY_POUND: return Qt::Key_NumberSign;
    case KEY_DPAD_UP: return Qt::Key_Up;
    case KEY_DPAD_DOWN: return Qt::Key_Down;
    case KEY_DPAD_LEFT: return Qt::Key_Left;
    case KEY_DPAD_RIGHT: return Qt::Key_Right;
    case KEY_DPAD_CENTER: return Qt::Key_Return;
    case KEY_A: return Qt::Key_A;
    case KEY_B: return Qt::Key_B;
    case KEY_C: return Qt::Key_C;
    case KEY_D: return Qt::Key_D;
    case KEY_E: return Qt::Key_E;
    case KEY_F: return Qt::Key_F;
    case KEY_G: return Qt::Key_G;
    case KEY_H: return Qt::Key_H;
    case KEY_I: return Qt::Key_I;
    case KEY_J: return Qt::Key_J;
    case KEY_K: return Qt::Key_K;
    case KEY_L: return Qt::Key_L;
    case KEY_M: return Qt::Key_M;
    case KEY_N: return Qt::Key_N;
    case KEY_O: return Qt::Key_O;
    case KEY_P: return Qt::Key_P;
    case KEY_Q: return Qt::Key_Q;
    case KEY_R: return Qt::Key_R;
    case KEY_S: return Qt::Key_S;
    case KEY_T: return Qt::Key_T;
    case KEY_U: return Qt::Key_U;
    case KEY_V: return Qt::Key_V;
    case KEY_W: return Qt::Key_W;
    case KEY_X: return Qt::Key_X;
    case KEY_Y: return Qt::Key_Y;
    case KEY_Z: return Qt::Key_Z;
    case KEY_COMMA: return Qt::Key_Comma;
    case KEY_PERIOD: return Qt::Key_Period;
    case KEY_ALT_LEFT:
    case KEY_ALT_RIGHT: return Qt::Key_Alt;
    case KEY_SHIFT_LEFT:
    case KEY_SHIFT_RIGHT: return Qt::Key_Shift;
    case KEY_TAB: return Qt::Key_Tab;
    case KEY_SPACE: return Qt::Key_Space;
    case KEY_SYM: return Qt::Key_Meta;
    case KEY_ENTER: return Qt::Key_Return;
    case KEY_DEL: return Qt::Key_Delete;
    case KEY_GRAVE: return Qt::Key_QuoteLeft;
    case KEY_MINUS: return Qt::Key_Minus;
    case KEY_EQUALS: return Qt::Key_Equal;
    case KEY_LEFT_BRACKET: return Qt::Key_BracketLeft;
    case KEY_RIGHT_BRACKET: return Qt::Key_BracketRight;
    case KEY_BACKSLASH: return Qt::Key_Backslash;
    case KEY_SEMICOLON: return Qt::Key_Semicolon;
    case KEY_APOSTROPHE: return Qt::Key_Apostrophe;
    case KEY_SLASH: return Qt::Key_Slash;
    case KEY_AT: return Qt::Key_At;
    case KEY_PLUS: return Qt::Key_Plus;
    case KEY_MENU: return Qt::Key_Menu;
    case KEY_PAGE_UP: return Qt::Key_PageUp;
    case KEY_PAGE_DOWN: return Qt::Key_PageDown;
    case KEY_ESCAPE: return Qt::Key_Escape;
    case KEY_FORWARD_DEL: return Qt::Key_Delete;
    case KEY_CTRL_LEFT:
    case KEY_CTRL_RIGHT: return Qt::Key_Control;
    case KEY_CAPS_LOCK: return Qt::Key_CapsLock;
    case KEY_SCROLL_LOCK: return Qt::Key_ScrollLock;
    case KEY_META_LEFT:
    case KEY_META_RIGHT: return Qt::Key_Meta;
    case KEY_SYSRQ: return Qt::Key_SysReq;
    case KEY_MOVE_HOME: return Qt::Key_Home;
    case KEY_MOVE_END: return Qt::Key_End;
    case KEY_INSERT: return Qt::Key_Insert;
    case KEY_F1: return Qt::Key_F1;
    case KEY_F2: return Qt::Key_F2;
    case KEY_F3: return Qt::Key_F3;
    case KEY_F4: return Qt::Key_F4;
    case KEY_F5: return Qt::Key_F5;
    case KEY_F6: return Qt::Key_F6;
    case KEY_F7: return Qt::Key_F7;
    case KEY_F8: return Qt::Key_F8;
    case KEY_F9: return Qt::Key_F9;
    case KEY_F10: return Qt::Key_F10;
    case KEY_F11: return Qt::Key_F11;
    case KEY_F12: return Qt::Key_F12;
    case KEY_NUM_LOCK: return Qt::Key_NumLock;
    case KEY_NUMPAD_0: return Qt::Key_0;
    case KEY_NUMPAD_1: return Qt::Key_1;
    case KEY_NUMPAD_2: return Qt::Key_2;
    case KEY_NUMPAD_3: return Qt::Key_3;
    case KEY_NUMPAD_4: return Qt::Key_4;
    case KEY_NUMPAD_5: return Qt::Key_5;
    case KEY_NUMPAD_6: return Qt::Key_6;
    case KEY_NUMPAD_7: return Qt::Key_7;
    case KEY_NUMPAD_8: return Qt::Key_8;
    case KEY_NUMPAD_9: return Qt::Key_9;
    case KEY_NUMPAD_DIVIDE: return Qt::Key_Slash;
    case KEY_NUMPAD_MULTIPLY: return Qt::Key_Asterisk;
    case KEY_NUMPAD_SUBTRACT: return Qt::Key_Minus;
    case KEY_NUMPAD_ADD: return Qt::Key_Plus;
    case KEY_NUMPAD_DOT: return Qt::Key_Period;
    case KEY_NUMPAD_ENTER: return Qt::Key_Enter;
    case KEY_BACK: return Qt::Key_Back;
    case KEY_HOME: return Qt::Key_Home;
    case KEY_VOLUME_UP: return Qt::Key_VolumeUp;
    case KEY_VOLUME_DOWN: return Qt::Key_VolumeDown;
    case KEY_VOLUME_MUTE: return Qt::Key_VolumeMute;
    case KEY_POWER: return Qt::Key_PowerOff;
    case KEY_CAMERA: return Qt::Key_Camera;
    case KEY_MEDIA_PLAY_PAUSE: return Qt::Key_MediaTogglePlayPause;
    case KEY_MEDIA_STOP: return Qt::Key_MediaStop;
    case KEY_MEDIA_NEXT: return Qt::Key_MediaNext;
    case KEY_MEDIA_PREVIOUS: return Qt::Key_MediaPrevious;
    case KEY_F13: return Qt::Key_F13;
    case KEY_F14: return Qt::Key_F14;
    case KEY_F15: return Qt::Key_F15;
    case KEY_F16: return Qt::Key_F16;
    case KEY_F17: return Qt::Key_F17;
    case KEY_F18: return Qt::Key_F18;
    case KEY_F19: return Qt::Key_F19;
    case KEY_F20: return Qt::Key_F20;
    case KEY_F21: return Qt::Key_F21;
    case KEY_F22: return Qt::Key_F22;
    case KEY_F23: return Qt::Key_F23;
    case KEY_F24: return Qt::Key_F24;
    default: return Qt::Key_unknown;
    }
}

QString toQtText(int ohosKey, Qt::KeyboardModifiers modifiers)
{
    // Only printable keys produce text; control keys and modifiers yield an empty string.
    if (ohosKey >= KEY_A && ohosKey <= KEY_Z) {
        const bool shift = modifiers.testFlag(Qt::ShiftModifier);
        return QString(QChar((shift ? 'A' : 'a') + (ohosKey - KEY_A)));
    }
    if (ohosKey >= KEY_0 && ohosKey <= KEY_9) {
        static const char shifted[] = ")!@#$%^&*(";
        const int index = ohosKey - KEY_0;
        const bool shift = modifiers.testFlag(Qt::ShiftModifier);
        return QString(QChar(shift ? shifted[index] : ('0' + index)));
    }
    if (ohosKey >= KEY_NUMPAD_0 && ohosKey <= KEY_NUMPAD_9)
        return QString(QChar('0' + (ohosKey - KEY_NUMPAD_0)));
    const bool shift = modifiers.testFlag(Qt::ShiftModifier);
    switch (ohosKey) {
    case KEY_SPACE: return QStringLiteral(" ");
    case KEY_COMMA: return shift ? QStringLiteral("<") : QStringLiteral(",");
    case KEY_PERIOD: return shift ? QStringLiteral(">") : QStringLiteral(".");
    case KEY_MINUS: return shift ? QStringLiteral("_") : QStringLiteral("-");
    case KEY_EQUALS: return shift ? QStringLiteral("+") : QStringLiteral("=");
    case KEY_LEFT_BRACKET: return shift ? QStringLiteral("{") : QStringLiteral("[");
    case KEY_RIGHT_BRACKET: return shift ? QStringLiteral("}") : QStringLiteral("]");
    case KEY_BACKSLASH: return shift ? QStringLiteral("|") : QStringLiteral("\\");
    case KEY_SEMICOLON: return shift ? QStringLiteral(":") : QStringLiteral(";");
    case KEY_APOSTROPHE: return shift ? QStringLiteral("\"") : QStringLiteral("'");
    case KEY_GRAVE: return shift ? QStringLiteral("~") : QStringLiteral("`");
    case KEY_SLASH: return shift ? QStringLiteral("?") : QStringLiteral("/");
    case KEY_AT: return QStringLiteral("@");
    case KEY_PLUS: return QStringLiteral("+");
    case KEY_STAR: return QStringLiteral("*");
    case KEY_POUND: return QStringLiteral("#");
    case KEY_NUMPAD_DIVIDE: return QStringLiteral("/");
    case KEY_NUMPAD_MULTIPLY: return QStringLiteral("*");
    case KEY_NUMPAD_SUBTRACT: return QStringLiteral("-");
    case KEY_NUMPAD_ADD: return QStringLiteral("+");
    case KEY_NUMPAD_DOT: return QStringLiteral(".");
    case KEY_NUMPAD_COMMA: return QStringLiteral(",");
    case KEY_NUMPAD_EQUALS: return QStringLiteral("=");
    default: return QString();
    }
}

} // namespace QOhosKeyConverter

QT_END_NAMESPACE
