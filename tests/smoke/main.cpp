// Copyright (C) 2026 tzhazuma
// SPDX-License-Identifier: LicenseRef-Qt-Commercial OR LGPL-3.0-only OR GPL-2.0-only OR GPL-3.0-only
//
// Compile/link smoke test for the cross-compiled Qt 6.8.3 OpenHarmony build.
// It exercises symbols from QtCore, QtGui and the QPA-facing private API without
// needing to run on a device.

#include <QGuiApplication>
#include <QImage>
#include <QPainter>
#include <QScreen>
#include <QWindow>
#include <QFontDatabase>
#include <QClipboard>
#include <QMimeData>
#include <QSurfaceFormat>

#include <cstdio>

static void paintSomething()
{
    QImage image(256, 256, QImage::Format_ARGB32_Premultiplied);
    image.fill(Qt::transparent);
    QPainter painter(&image);
    painter.setRenderHint(QPainter::Antialiasing);
    painter.fillRect(QRectF(16, 16, 224, 224), QColor(0x2b, 0x8a, 0x3e));
    painter.setPen(Qt::white);
    painter.drawText(QRectF(16, 16, 224, 224), Qt::AlignCenter,
                     QStringLiteral("OHOS / Qt 6.8.3"));
    painter.end();
}

int main(int argc, char **argv)
{
    QGuiApplication app(argc, argv);

    paintSomething();

    // Touch platform integration / screen / fonts / clipboard APIs.
    if (QScreen *screen = QGuiApplication::primaryScreen()) {
        std::printf("screen: %s %dx%d dpr=%.2f\n", qPrintable(screen->name()),
                    screen->geometry().width(), screen->geometry().height(),
                    screen->devicePixelRatio());
    }

    const QStringList families = QFontDatabase::families();
    std::printf("font families: %d\n", int(families.size()));

    auto *mime = new QMimeData;
    mime->setText(QStringLiteral("qt6-openharmony smoke test"));
    QGuiApplication::clipboard()->setMimeData(mime);

    QSurfaceFormat format;
    format.setRenderableType(QSurfaceFormat::OpenGLES);
    QWindow window;
    window.setSurfaceType(QWindow::OpenGLSurface);
    window.setFormat(format);
    window.resize(640, 480);
    window.setTitle(QStringLiteral("smoke"));
    window.show();

    std::printf("platform: %s\n", qPrintable(QGuiApplication::platformName()));
    return 0;
}
