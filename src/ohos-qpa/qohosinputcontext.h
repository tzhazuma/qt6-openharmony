// Copyright (C) 2026 tzhazuma
// SPDX-License-Identifier: LicenseRef-Qt-Commercial OR LGPL-3.0-only OR GPL-2.0-only OR GPL-3.0-only

#ifndef QOHOSINPUTCONTEXT_H
#define QOHOSINPUTCONTEXT_H

#include <qpa/qplatforminputcontext.h>

#include <QtCore/QRectF>

QT_BEGIN_NAMESPACE

// Input context stub for the OHOS QPA plugin. It notifies focus/state changes so that a
// future soft-keyboard bridge (OHOS input method framework via the ArkTS/IME extension,
// cf. OpenHarmony SIG Qt's inputmethod plugin and Qt 6.12's QOhosInputContext) can be
// attached without changing the QPA plugin structure.
class QOhosInputContext : public QPlatformInputContext
{
    Q_OBJECT

public:
    explicit QOhosInputContext();
    ~QOhosInputContext() override;

    bool isValid() const override { return true; }

    void reset() override;
    void update(Qt::InputMethodQueries queries) override;
    void showInputPanel() override;
    void hideInputPanel() override;
    bool isInputPanelVisible() const override { return false; }
    QRectF keyboardRect() const override { return QRectF(); }
    void setFocusObject(QObject *object) override;

private:
    QObject *m_focusObject = nullptr;
    bool m_visible = false;
};

QT_END_NAMESPACE

#endif // QOHOSINPUTCONTEXT_H
