// Copyright (C) 2026 tzhazuma
// SPDX-License-Identifier: LicenseRef-Qt-Commercial OR LGPL-3.0-only OR GPL-2.0-only OR GPL-3.0-only

#ifndef QOHOSEGLCONTEXT_H
#define QOHOSEGLCONTEXT_H

#include <qpa/qplatformopenglcontext.h>
#include <QtGui/private/qeglplatformcontext_p.h>

#include <EGL/egl.h>

QT_BEGIN_NAMESPACE

// OpenGL ES context based on Qt's QEGLPlatformContext helper. The EGL implementation is
// the OpenHarmony system EGL (libEGL.so, libGLESv2.so / libGLESv3.so in the OHOS sysroot).
class QOhosEGLContext : public QEGLPlatformContext
{
public:
    QOhosEGLContext(const QSurfaceFormat &format, QPlatformOpenGLContext *share,
                    EGLDisplay display);

    EGLSurface eglSurfaceForPlatformSurface(QPlatformSurface *surface) override;
};

QT_END_NAMESPACE

#endif // QOHOSEGLCONTEXT_H
