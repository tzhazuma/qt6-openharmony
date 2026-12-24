// Copyright (C) 2026 tzhazuma
// SPDX-License-Identifier: LicenseRef-Qt-Commercial OR LGPL-3.0-only OR GPL-2.0-only OR GPL-3.0-only

#ifndef QOHOSCLIPBOARD_H
#define QOHOSCLIPBOARD_H

#include <qpa/qplatformclipboard.h>

QT_BEGIN_NAMESPACE

// In-process clipboard using Qt's generic QPlatformClipboard storage (q_clipboardData()).
// Cross-application clipboard sharing would require OpenHarmony's pasteboard NDK
// (libpasteboard.z.so), which is outside the public SDK sysroot used by this port;
// the class is structured so a pasteboard backend can be plugged in later.
class QOhosClipboard : public QPlatformClipboard
{
public:
    QOhosClipboard();
    ~QOhosClipboard() override;

    QMimeData *mimeData(QClipboard::Mode mode = QClipboard::Clipboard) override;
    void setMimeData(QMimeData *data, QClipboard::Mode mode = QClipboard::Clipboard) override;
    bool supportsMode(QClipboard::Mode mode) const override;
    bool ownsMode(QClipboard::Mode mode) const override;
};

QT_END_NAMESPACE

#endif // QOHOSCLIPBOARD_H
