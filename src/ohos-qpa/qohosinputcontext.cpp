// Copyright (C) 2026 tzhazuma
// SPDX-License-Identifier: LicenseRef-Qt-Commercial OR LGPL-3.0-only OR GPL-2.0-only OR GPL-3.0-only

#include "qohosinputcontext.h"

#include <QtGui/QInputMethod>

QT_BEGIN_NAMESPACE

QOhosInputContext::QOhosInputContext() = default;

QOhosInputContext::~QOhosInputContext() = default;

void QOhosInputContext::reset()
{
}

void QOhosInputContext::update(Qt::InputMethodQueries queries)
{
    Q_UNUSED(queries);
    // Nothing to forward yet: the soft keyboard bridge is not implemented in this port.
}

void QOhosInputContext::showInputPanel()
{
    // The OpenHarmony soft keyboard is controlled by the ArkUI text/IME subsystem; the
    // public NDK subset used here does not expose an IME controller. Track visibility for
    // QInputMethod::isVisible() callers.
    m_visible = true;
}

void QOhosInputContext::hideInputPanel()
{
    m_visible = false;
}

void QOhosInputContext::setFocusObject(QObject *object)
{
    m_focusObject = object;
}

QT_END_NAMESPACE
