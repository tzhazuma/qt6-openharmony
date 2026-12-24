// Copyright (C) 2026 tzhazuma
// SPDX-License-Identifier: LicenseRef-Qt-Commercial OR LGPL-3.0-only OR GPL-2.0-only OR GPL-3.0-only

#include "qohoseglcontext.h"
#include "qohoswindow.h"

#include <QtGui/QSurface>
#include <QtGui/private/qeglpbuffer_p.h>

QT_BEGIN_NAMESPACE

QOhosEGLContext::QOhosEGLContext(const QSurfaceFormat &format, QPlatformOpenGLContext *share,
                                 EGLDisplay display)
    : QEGLPlatformContext(format, share, display, nullptr)
{
}

EGLSurface QOhosEGLContext::eglSurfaceForPlatformSurface(QPlatformSurface *surface)
{
    if (surface->surface()->surfaceClass() == QSurface::Window) {
        auto *ohosWindow = static_cast<QOhosWindow *>(surface);
        return ohosWindow->eglSurface(eglDisplay(), eglConfig());
    }

    if (auto *pbuffer = dynamic_cast<QEGLPbuffer *>(surface))
        return pbuffer->pbuffer();

    return EGL_NO_SURFACE;
}

QT_END_NAMESPACE
