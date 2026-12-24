// Qt 6.8.3 OpenHarmony demo scene: all UI is drawn with QPainter (vector paths, gradients,
// antialiased text, real Qt font rendering) into either a QWidget or a QWindow+QBackingStore.
#pragma once

#include <QtCore/QElapsedTimer>
#include <QtCore/QPointF>
#include <QtCore/QRectF>
#include <QtCore/QSizeF>
#include <QtCore/QString>
#include <QtCore/QVector>
#include <QtGui/QColor>
#include <QtGui/QFont>
#include <QtGui/QFontDatabase>
#include <QtGui/QLinearGradient>
#include <QtGui/QPainter>
#include <QtGui/QPainterPath>
#include <QtGui/QPen>
#include <QtGui/QRadialGradient>
#include <QtGui/QConicalGradient>

#include <cmath>
#include <random>

class DemoScene
{
public:
    DemoScene()
    {
        m_rng.seed(0xC0FFEEu);
    }

    QString backendName;
    QString fontFamily;

    bool paused() const { return m_paused; }
    void togglePause() { m_paused = !m_paused; }
    void setPaused(bool p) { m_paused = p; }
    void addBall() { spawnRandomBall(); }
    void setHue(qreal h) { m_hue = qBound(0.0, h, 1.0); }
    void setSpeed(qreal s) { m_speed = qBound(0.25, s, 2.0); }

    void tick(qreal dt)
    {
        if (dt <= 0.0)
            return;
        if (dt > 0.05)
            dt = 0.05;
        if (dt > 0.002)
            m_fps = m_fps * 0.86 + (1.0 / dt) * 0.14;
        dt *= m_speed;

        if (!m_layoutValid)
            return;

        const QRectF f = m_field;
        if (f.height() <= 4.0)
            return;

        if (m_paused)
            return;

        m_time += dt;
        const qreal gravity = f.height() * 1.35;
        for (Ball &b : m_balls) {
            b.vy += gravity * dt;
            b.x += b.vx * dt;
            b.y += b.vy * dt;
            if (b.x - b.r < f.left()) { b.x = f.left() + b.r; b.vx = -b.vx * 0.86; }
            if (b.x + b.r > f.right()) { b.x = f.right() - b.r; b.vx = -b.vx * 0.86; }
            if (b.y - b.r < f.top()) { b.y = f.top() + b.r; b.vy = -b.vy * 0.80; }
            if (b.y + b.r > f.bottom()) {
                b.y = f.bottom() - b.r;
                b.vy = -b.vy * 0.78;
                b.vx *= 0.985;
                if (std::fabs(b.vy) < f.height() * 0.02)
                    b.vy = 0.0;
            }
        }
    }

    void reportPaint()
    {
        ++m_frames;
    }

    void reset()
    {
        m_balls.clear();
        m_needSeed = true;
    }

    void pointerPress(const QPointF &pos)
    {
        if (!m_layoutValid)
            return;
        const Layout L = m_layout;
        m_pressedControl = 0;
        if (L.btnPause.contains(pos)) {
            m_pressedControl = 1;
            m_paused = !m_paused;
            return;
        }
        if (L.btnAdd.contains(pos)) {
            m_pressedControl = 2;
            spawnRandomBall();
            return;
        }
        if (L.btnReset.contains(pos)) {
            m_pressedControl = 3;
            reset();
            return;
        }
        if (L.sliderTrack.adjusted(-L.u * 4.0, -L.u * 4.0, L.u * 4.0, L.u * 4.0).contains(pos)) {
            m_dragSlider = true;
            setHueFromX(pos.x());
            return;
        }
        if (L.field.contains(pos))
            spawnBallAt(pos);
    }

    void pointerMove(const QPointF &pos)
    {
        if (m_dragSlider)
            setHueFromX(pos.x());
    }

    void pointerRelease(const QPointF &)
    {
        m_pressedControl = 0;
        m_dragSlider = false;
    }

    void paint(QPainter &p, const QSizeF &size)
    {
        if (size.width() < 8.0 || size.height() < 8.0)
            return;

        Layout L = computeLayout(size);
        if (m_layoutValid && m_field.size() != L.field.size() && !m_field.isEmpty()) {
            const qreal sx = L.field.width() / m_field.width();
            const qreal sy = L.field.height() / m_field.height();
            const qreal sr = qMin(sx, sy);
            for (Ball &b : m_balls) {
                b.x = L.field.left() + (b.x - m_field.left()) * sx;
                b.y = L.field.top() + (b.y - m_field.top()) * sy;
                b.vx *= sx;
                b.vy *= sy;
                b.r *= sr;
            }
        }
        m_layout = L;
        m_field = L.field;
        m_layoutValid = true;
        if (m_needSeed) {
            seedBalls();
            m_needSeed = false;
        }

        p.save();
        p.setRenderHint(QPainter::Antialiasing, true);
        p.setRenderHint(QPainter::TextAntialiasing, true);

        // Background
        QLinearGradient bg(0.0, 0.0, L.w, L.h);
        bg.setColorAt(0.0, QColor(9, 14, 30));
        bg.setColorAt(0.45, QColor(17, 24, 52));
        bg.setColorAt(1.0, QColor(8, 12, 26));
        p.fillRect(QRectF(0.0, 0.0, L.w, L.h), bg);

        {
            QRadialGradient glow(QPointF(L.w * 0.82, L.h * 0.09), L.w * 0.80);
            QColor c = hueColor(0.55, 0.78, 1.0);
            c.setAlpha(42);
            glow.setColorAt(0.0, c);
            c.setAlpha(0);
            glow.setColorAt(1.0, c);
            p.fillRect(QRectF(0.0, 0.0, L.w, L.h), glow);
        }

        drawHeader(p, L);
        drawSparkline(p, L);
        drawField(p, L);
        drawControls(p, L);
        p.restore();
    }

private:
    struct Ball {
        qreal x = 0.0;
        qreal y = 0.0;
        qreal vx = 0.0;
        qreal vy = 0.0;
        qreal r = 10.0;
        qreal hue = 0.5;
    };

    struct Layout {
        qreal w = 0.0;
        qreal h = 0.0;
        qreal u = 1.0;
        QRectF title;
        QRectF subtitle;
        QRectF status;
        QRectF spark;
        QRectF field;
        QRectF panel;
        QRectF btnPause;
        QRectF btnAdd;
        QRectF btnReset;
        QRectF sliderLabel;
        QRectF sliderTrack;
        qreal knobR = 1.0;
        QPointF orbCenter;
        qreal orbR = 1.0;
    };

    QColor hueColor(qreal offset, qreal s, qreal v) const
    {
        qreal h = std::fmod(m_hue + offset, 1.0);
        if (h < 0.0)
            h += 1.0;
        return QColor::fromHsvF(h, s, v);
    }

    qreal rand01()
    {
        return std::uniform_real_distribution<qreal>(0.0, 1.0)(m_rng);
    }

    Layout computeLayout(const QSizeF &size) const
    {
        Layout L;
        L.w = size.width();
        L.h = size.height();
        L.u = qMin(L.w, L.h * 0.56) / 100.0;
        const qreal m = L.w * 0.05;
        const qreal orbSpace = L.u * 20.0;

        // Top headroom keeps the Qt-drawn header clear of the ArkUI overlay control bar.
        const qreal overlayReserve = L.u * 27.0;
        L.title = QRectF(m, L.h * 0.030 + overlayReserve, L.w - 2.0 * m - orbSpace, L.u * 8.2);
        L.subtitle = QRectF(m, L.title.bottom() + L.u * 0.2, L.w - 2.0 * m - orbSpace, L.u * 4.8);
        L.status = QRectF(m, L.subtitle.bottom() + L.u * 0.2, L.w - 2.0 * m, L.u * 4.4);
        L.spark = QRectF(m, L.status.bottom() + L.u * 2.0, L.w - 2.0 * m, L.u * 16.0);

        L.orbR = L.u * 8.2;
        L.orbCenter = QPointF(L.w - m - L.orbR, L.title.top() + L.u * 10.5);

        const qreal panelH = L.u * 34.0;
        L.panel = QRectF(m, L.h - m - panelH, L.w - 2.0 * m, panelH);
        const qreal fieldTop = L.spark.bottom() + L.u * 2.4;
        const qreal fieldBottom = L.panel.top() - L.u * 2.4;
        L.field = QRectF(m, fieldTop, L.w - 2.0 * m, qMax(L.u * 10.0, fieldBottom - fieldTop));

        const qreal bw = (L.panel.width() - 2.0 * L.u * 2.2) / 3.0;
        const qreal bh = L.u * 11.4;
        const qreal by = L.panel.top() + L.u * 2.2;
        L.btnPause = QRectF(L.panel.left() + L.u * 1.2, by, bw - L.u * 0.4, bh);
        L.btnAdd = QRectF(L.btnPause.right() + L.u * 2.4, by, bw - L.u * 0.4, bh);
        L.btnReset = QRectF(L.btnAdd.right() + L.u * 2.4, by, bw - L.u * 0.4, bh);

        L.sliderLabel = QRectF(L.panel.left() + L.u * 2.0, L.panel.top() + L.u * 14.8,
                               L.panel.width() - L.u * 4.0, L.u * 3.4);
        L.sliderTrack = QRectF(L.panel.left() + L.u * 2.0, L.panel.top() + L.u * 23.4,
                               L.panel.width() - L.u * 4.0, L.u * 2.1);
        L.knobR = L.u * 3.3;
        return L;
    }

    void seedBalls()
    {
        const QRectF &f = m_field;
        if (f.width() <= 4.0 || f.height() <= 4.0)
            return;
        for (int i = 0; i < 7; ++i) {
            Ball b;
            b.r = m_layout.u * (2.3 + rand01() * 1.6);
            b.x = f.left() + b.r + rand01() * qMax(1.0, f.width() - 2.0 * b.r);
            b.y = f.top() + b.r + rand01() * qMax(1.0, f.height() * 0.55 - 2.0 * b.r);
            b.vx = (rand01() * 2.0 - 1.0) * f.width() * 0.55;
            b.vy = (rand01() * 2.0 - 1.0) * f.height() * 0.45;
            b.hue = std::fmod(m_hue + (rand01() - 0.5) * 0.5 + 1.0, 1.0);
            m_balls.append(b);
        }
    }

    void spawnRandomBall()
    {
        if (!m_layoutValid)
            return;
        const QRectF &f = m_field;
        QPointF pos(f.left() + f.width() * (0.2 + rand01() * 0.6),
                    f.top() + f.height() * (0.2 + rand01() * 0.5));
        spawnBallAt(pos);
    }

    void spawnBallAt(const QPointF &pos)
    {
        if (!m_layoutValid)
            return;
        const QRectF &f = m_field;
        Ball b;
        b.r = m_layout.u * (2.3 + rand01() * 1.6);
        b.x = qBound(f.left() + b.r, pos.x(), f.right() - b.r);
        b.y = qBound(f.top() + b.r, pos.y(), f.bottom() - b.r);
        const qreal ang = rand01() * 6.28318530718;
        const qreal sp = f.height() * (0.25 + rand01() * 0.55);
        b.vx = std::cos(ang) * sp * 0.9;
        b.vy = std::sin(ang) * sp * 0.55 - f.height() * 0.15;
        b.hue = std::fmod(m_hue + (rand01() - 0.5) * 0.5 + 1.0, 1.0);
        if (m_balls.size() >= 48)
            m_balls.removeFirst();
        m_balls.append(b);
    }

    void setHueFromX(qreal x)
    {
        const Layout &L = m_layout;
        const qreal t = (x - L.sliderTrack.left()) / qMax(1.0, L.sliderTrack.width());
        m_hue = qBound(0.0, t, 1.0);
    }

    void drawHeader(QPainter &p, const Layout &L)
    {
        {
            QFont f(fontFamily.isEmpty() ? QStringLiteral("Sans Serif") : fontFamily);
            f.setPixelSize(qRound(L.u * 6.2));
            f.setWeight(QFont::Bold);
            p.setFont(f);
            p.setPen(QColor(244, 248, 255));
            p.drawText(L.title, Qt::AlignLeft | Qt::AlignVCenter, QStringLiteral("Qt 6.8.3 on OpenHarmony"));
        }
        {
            QFont f(fontFamily.isEmpty() ? QStringLiteral("Sans Serif") : fontFamily);
            f.setPixelSize(qRound(L.u * 3.5));
            p.setFont(f);
            p.setPen(QColor(158, 180, 222));
            const QString sub = QStringLiteral("QPA \"ohos\" · QPainter → XComponent · %1").arg(backendName);
            p.drawText(L.subtitle, Qt::AlignLeft | Qt::AlignVCenter, sub);
        }
        {
            QFont f(fontFamily.isEmpty() ? QStringLiteral("Sans Serif") : fontFamily);
            f.setPixelSize(qRound(L.u * 3.0));
            p.setFont(f);
            p.setPen(QColor(118, 144, 190));
            const QString fam = fontFamily.isEmpty() ? QStringLiteral("default") : fontFamily;
            const QString st = QStringLiteral("FPS %1 · frames %2 · font %3")
                                   .arg(m_fps, 0, 'f', 1)
                                   .arg(m_frames)
                                   .arg(fam);
            p.drawText(L.status, Qt::AlignLeft | Qt::AlignVCenter, st);
        }

        // Animated orb
        const QPointF c = L.orbCenter;
        const qreal r = L.orbR;
        {
            QRadialGradient gl(c, r * 1.9);
            QColor gc = hueColor(0.55, 0.85, 1.0);
            gc.setAlpha(88);
            gl.setColorAt(0.0, gc);
            gc.setAlpha(0);
            gl.setColorAt(1.0, gc);
            p.setPen(Qt::NoPen);
            p.setBrush(gl);
            p.drawEllipse(c, r * 1.9, r * 1.9);
        }
        {
            QConicalGradient cg(c, m_time * 36.0);
            cg.setColorAt(0.00, hueColor(0.00, 0.72, 1.00));
            cg.setColorAt(0.33, hueColor(0.10, 0.74, 0.98));
            cg.setColorAt(0.66, hueColor(0.22, 0.80, 0.92));
            cg.setColorAt(1.00, hueColor(0.00, 0.72, 1.00));
            p.setPen(Qt::NoPen);
            p.setBrush(cg);
            p.drawEllipse(c, r, r);

            QRadialGradient hl(QPointF(c.x() - r * 0.35, c.y() - r * 0.42), r * 1.4);
            hl.setColorAt(0.0, QColor(255, 255, 255, 170));
            hl.setColorAt(0.45, QColor(255, 255, 255, 32));
            hl.setColorAt(1.0, QColor(255, 255, 255, 0));
            p.setBrush(hl);
            p.drawEllipse(c, r, r);
        }
        {
            const QRectF ring(c.x() - r * 1.24, c.y() - r * 1.24, r * 2.48, r * 2.48);
            p.setBrush(Qt::NoBrush);
            p.setPen(QPen(QColor(255, 255, 255, 56), qMax(1.0, r * 0.045)));
            p.drawEllipse(ring);
            p.setPen(QPen(QColor(255, 255, 255, 235), qMax(1.0, r * 0.075), Qt::SolidLine, Qt::RoundCap));
            const int start = int(std::fmod(m_time * 96.0, 360.0) * 16.0);
            p.drawArc(ring, start, 72 * 16);
            p.drawArc(ring, start + 180 * 16, 38 * 16);
        }
        {
            QFont f(fontFamily.isEmpty() ? QStringLiteral("Sans Serif") : fontFamily);
            f.setPixelSize(qRound(r * 0.80));
            f.setWeight(QFont::Bold);
            p.setFont(f);
            p.setPen(QColor(255, 255, 255, 240));
            p.drawText(QRectF(c.x() - r, c.y() - r, r * 2.0, r * 2.0), Qt::AlignCenter, QStringLiteral("Qt"));
        }
    }

    void drawSparkline(QPainter &p, const Layout &L)
    {
        const QRectF r = L.spark;
        p.setPen(Qt::NoPen);
        p.setBrush(QColor(255, 255, 255, 10));
        p.drawRoundedRect(r, L.u * 2.4, L.u * 2.4);
        p.setBrush(Qt::NoBrush);
        p.setPen(QPen(QColor(255, 255, 255, 26), qMax(1.0, L.u * 0.20)));
        p.drawRoundedRect(r, L.u * 2.4, L.u * 2.4);

        const int n = 96;
        const qreal pad = L.u * 2.4;
        const qreal x0 = r.left() + pad;
        const qreal x1 = r.right() - pad;
        auto wave = [&](qreal freq, qreal phase, qreal amp, qreal base, QColor c0, QColor c1, qreal width) {
            QPainterPath path;
            const qreal cy = r.center().y() + r.height() * 0.06 + base;
            const qreal a = r.height() * amp;
            for (int i = 0; i <= n; ++i) {
                const qreal t = qreal(i) / qreal(n);
                const qreal x = x0 + (x1 - x0) * t;
                const qreal y = cy + std::sin(t * 6.28318530718 * freq + m_time * phase) * a
                                     * std::sin(t * 3.14159265359);
                if (i == 0)
                    path.moveTo(x, y);
                else
                    path.lineTo(x, y);
            }
            QLinearGradient pg(x0, 0.0, x1, 0.0);
            pg.setColorAt(0.0, c0);
            pg.setColorAt(1.0, c1);
            p.setBrush(Qt::NoBrush);
            p.setPen(QPen(QBrush(pg), width, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
            p.drawPath(path);
        };
        const QColor cA = hueColor(0.50, 0.86, 1.0);
        const QColor cB = hueColor(0.80, 0.86, 1.0);
        wave(1.6, 1.9, 0.30, 0.0, cA, cB, qMax(1.5, L.u * 0.80));
        QColor cA2 = cA;
        QColor cB2 = cB;
        cA2.setAlpha(110);
        cB2.setAlpha(110);
        wave(2.7, -2.4, 0.20, 0.0, cA2, cB2, qMax(1.0, L.u * 0.52));

        QFont f(fontFamily.isEmpty() ? QStringLiteral("Sans Serif") : fontFamily);
        f.setPixelSize(qRound(L.u * 2.7));
        p.setFont(f);
        p.setPen(QColor(190, 205, 235, 190));
        p.drawText(r.adjusted(L.u * 2.6, L.u * 1.0, -L.u * 2.6, 0.0), Qt::AlignLeft | Qt::AlignTop,
                   QStringLiteral("QPainterPath · animated sine synthesis"));
    }

    void drawField(QPainter &p, const Layout &L)
    {
        const QRectF r = L.field;
        if (r.height() <= 0.0)
            return;

        QPainterPath clip;
        clip.addRoundedRect(r, L.u * 3.0, L.u * 3.0);
        p.save();
        p.setClipPath(clip);

        QLinearGradient fg(r.topLeft(), r.bottomLeft());
        fg.setColorAt(0.0, QColor(255, 255, 255, 15));
        fg.setColorAt(1.0, QColor(255, 255, 255, 6));
        p.fillRect(r, fg);

        p.setPen(QPen(QColor(255, 255, 255, 14), qMax(1.0, L.u * 0.12)));
        const qreal step = L.u * 8.0;
        for (qreal x = r.left() + step; x < r.right(); x += step)
            p.drawLine(QPointF(x, r.top()), QPointF(x, r.bottom()));
        for (qreal y = r.top() + step; y < r.bottom(); y += step)
            p.drawLine(QPointF(r.left(), y), QPointF(r.right(), y));

        p.setPen(Qt::NoPen);
        for (const Ball &b : m_balls) {
            const qreal rad = b.r;
            if (rad <= 0.5)
                continue;
            const QColor hi = QColor::fromHsvF(b.hue, 0.36, 1.0);
            const QColor mid = QColor::fromHsvF(b.hue, 0.78, 0.96);
            const QColor lo = QColor::fromHsvF(b.hue, 0.90, 0.42);
            p.setBrush(QColor(0, 0, 0, 72));
            p.drawEllipse(QPointF(b.x + rad * 0.10, b.y + rad * 0.16), rad * 1.02, rad * 1.02);
            QRadialGradient g(QPointF(b.x - rad * 0.32, b.y - rad * 0.36), rad * 1.15);
            g.setColorAt(0.0, hi);
            g.setColorAt(0.45, mid);
            g.setColorAt(1.0, lo);
            p.setBrush(g);
            p.drawEllipse(QPointF(b.x, b.y), rad, rad);
            p.setBrush(Qt::NoBrush);
            p.setPen(QPen(QColor(255, 255, 255, 72), qMax(1.0, rad * 0.08)));
            p.drawArc(QRectF(b.x - rad * 0.82, b.y - rad * 0.82, rad * 1.64, rad * 1.64), 30 * 16, 110 * 16);
            p.setPen(Qt::NoPen);
        }
        p.restore();

        p.setBrush(Qt::NoBrush);
        p.setPen(QPen(QColor(255, 255, 255, 34), qMax(1.0, L.u * 0.22)));
        p.drawRoundedRect(r, L.u * 3.0, L.u * 3.0);

        QFont f(fontFamily.isEmpty() ? QStringLiteral("Sans Serif") : fontFamily);
        f.setPixelSize(qRound(L.u * 2.9));
        p.setFont(f);
        p.setPen(QColor(205, 218, 245, 175));
        p.drawText(r.adjusted(L.u * 3.0, L.u * 2.2, -L.u * 3.0, 0.0), Qt::AlignLeft | Qt::AlignTop,
                   QStringLiteral("%1 balls · tap inside to add, drag a ball to throw").arg(m_balls.size()));
    }

    void drawControls(QPainter &p, const Layout &L)
    {
        const QRectF r = L.panel;
        p.setPen(Qt::NoPen);
        p.setBrush(QColor(18, 25, 52, 228));
        p.drawRoundedRect(r, L.u * 3.2, L.u * 3.2);
        p.setBrush(Qt::NoBrush);
        p.setPen(QPen(QColor(255, 255, 255, 36), qMax(1.0, L.u * 0.22)));
        p.drawRoundedRect(r, L.u * 3.2, L.u * 3.2);

        auto drawButton = [&](const QRectF &br, const QString &label, bool active, bool pressed) {
            const QColor accent = hueColor(0.55, 0.70, 0.96);
            QLinearGradient g(br.topLeft(), br.bottomLeft());
            if (active) {
                g.setColorAt(0.0, accent.lighter(120));
                g.setColorAt(1.0, accent.darker(112));
            } else {
                g.setColorAt(0.0, QColor(255, 255, 255, pressed ? 54 : 30));
                g.setColorAt(1.0, QColor(255, 255, 255, pressed ? 34 : 14));
            }
            p.setPen(QPen(active ? accent.lighter(135) : QColor(255, 255, 255, 48), qMax(1.0, L.u * 0.22)));
            p.setBrush(g);
            p.drawRoundedRect(br, L.u * 2.2, L.u * 2.2);

            QFont f(fontFamily.isEmpty() ? QStringLiteral("Sans Serif") : fontFamily);
            f.setPixelSize(qRound(L.u * 3.7));
            f.setWeight(QFont::DemiBold);
            p.setFont(f);
            p.setPen(active ? QColor(10, 14, 26) : QColor(232, 238, 252));
            p.drawText(br, Qt::AlignCenter, label);
        };
        drawButton(L.btnPause, m_paused ? QStringLiteral("Resume") : QStringLiteral("Pause"), m_paused, m_pressedControl == 1);
        drawButton(L.btnAdd, QStringLiteral("Add Ball"), false, m_pressedControl == 2);
        drawButton(L.btnReset, QStringLiteral("Reset"), false, m_pressedControl == 3);

        {
            QFont f(fontFamily.isEmpty() ? QStringLiteral("Sans Serif") : fontFamily);
            f.setPixelSize(qRound(L.u * 2.8));
            p.setFont(f);
            p.setPen(QColor(172, 190, 222, 215));
            p.drawText(L.sliderLabel, Qt::AlignLeft | Qt::AlignVCenter,
                       QStringLiteral("HUE  %1°  — drag to recolour").arg(qRound(m_hue * 359.0)));
        }

        p.setPen(Qt::NoPen);
        p.setBrush(QColor(255, 255, 255, 24));
        p.drawRoundedRect(L.sliderTrack, L.sliderTrack.height() * 0.5, L.sliderTrack.height() * 0.5);

        const qreal kx = L.sliderTrack.left() + m_hue * L.sliderTrack.width();
        const qreal fw = qMax(L.sliderTrack.height(), kx - L.sliderTrack.left());
        const QRectF fillR(L.sliderTrack.left(), L.sliderTrack.top(), fw, L.sliderTrack.height());
        QLinearGradient sg(L.sliderTrack.left(), 0.0, L.sliderTrack.right(), 0.0);
        for (int i = 0; i <= 6; ++i)
            sg.setColorAt(i / 6.0, hueColor(i / 6.0, 0.72, 1.0));
        p.setBrush(sg);
        p.drawRoundedRect(fillR, L.sliderTrack.height() * 0.5, L.sliderTrack.height() * 0.5);

        const QPointF kc(kx, L.sliderTrack.center().y());
        p.setBrush(QColor(0, 0, 0, 80));
        p.drawEllipse(kc + QPointF(0.0, L.u * 0.38), L.knobR, L.knobR);
        p.setBrush(QColor(250, 252, 255));
        p.setPen(QPen(QColor(255, 255, 255, 210), qMax(1.0, L.u * 0.25)));
        p.drawEllipse(kc, L.knobR, L.knobR);
        p.setPen(Qt::NoPen);
        p.setBrush(QColor::fromHsvF(m_hue, 0.76, 1.0));
        p.drawEllipse(kc, L.knobR * 0.45, L.knobR * 0.45);
    }

    std::mt19937 m_rng;
    QVector<Ball> m_balls;
    QElapsedTimer m_clock;
    Layout m_layout;
    QRectF m_field;
    qreal m_time = 0.0;
    qreal m_hue = 0.56;
    qreal m_speed = 1.0;
    qreal m_fps = 60.0;
    quint64 m_frames = 0;
    bool m_paused = false;
    bool m_layoutValid = false;
    bool m_needSeed = true;
    bool m_dragSlider = false;
    int m_pressedControl = 0;
};
