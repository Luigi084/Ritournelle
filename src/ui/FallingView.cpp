// SPDX-License-Identifier: GPL-3.0-or-later
#include "FallingView.h"

#include <QPainter>
#include <QWheelEvent>
#include <algorithm>
#include <cmath>
#include <set>

#include "SurfaceView.h"

namespace {

bool isBlack(int key) {
    const int n = ((key % 12) + 12) % 12;
    return n == 1 || n == 3 || n == 6 || n == 8 || n == 10;
}

const QColor kHand[2] = {QColor(0x4f, 0xa3, 0xe0), QColor(0x6c, 0xc2, 0x4a)};

} // namespace

FallingView::FallingView(QWidget* parent) : QWidget(parent) {
    setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Expanding);
    setAccessibleName(tr("Falling notes"));
}

void FallingView::setScore(const rt::score::Score* score) {
    m_score = score;
    m_beat = 0;
    // Every note of the piece on the keyboard, at least two octaves and a half, from a C.
    int lo = 127, hi = 0;
    if (score)
        for (const auto& n : score->notes) lo = std::min(lo, n.key), hi = std::max(hi, n.key);
    if (lo > hi) lo = 48, hi = 84;
    lo = 12 * (lo / 12);
    hi = 12 * (hi / 12) + 11;
    while (hi - lo < 30) {
        if (lo >= 12) lo -= 12;
        if (hi - lo < 30 && hi <= 115) hi += 12;
        if (lo < 12 && hi > 115) break;
    }
    m_low = lo;
    m_high = hi;
    update();
}

void FallingView::setBeat(double beat) {
    m_beat = beat;
    update();
}

void FallingView::setShowNames(bool on) {
    m_showNames = on;
    update();
}

void FallingView::wheelEvent(QWheelEvent* e) {
    if (!m_score) return;
    const double step = e->angleDelta().y() > 0 ? 0.5 : -0.5;   // up: back in the piece
    emit seekRequested(std::clamp(m_beat - step * 2, 0.0, m_score->endBeat()));
}

void FallingView::paintEvent(QPaintEvent*) {
    QPainter p(this);
    p.setRenderHint(QPainter::Antialiasing, true);
    p.fillRect(rect(), QColor(24, 25, 30));
    const double kbH = std::clamp(height() * 0.24, 50.0, 110.0);
    const double kbTop = height() - kbH;

    // Key positions: white keys side by side, black keys between them.
    int whites = 0;
    for (int k = m_low; k <= m_high; ++k) whites += isBlack(k) ? 0 : 1;
    const double ww = width() / static_cast<double>(std::max(1, whites));
    std::vector<QRectF> keyRect(128);
    int w = 0;
    for (int k = m_low; k <= m_high; ++k) {
        if (isBlack(k)) keyRect[k] = QRectF(w * ww - ww * 0.3, kbTop, ww * 0.6, kbH * 0.62);
        else keyRect[k] = QRectF(w++ * ww, kbTop, ww, kbH);
    }

    std::set<int> lit[2];
    if (m_score) {
        const double visible = std::max(4.0, m_score->barBeats() * 2.0);   // two bars ahead (at least four beats)
        const double ppb = kbTop / visible;
        // Bar lines, faint.
        p.setPen(QColor(60, 62, 72));
        const double bar = m_score->barBeats();
        for (double b = std::floor(m_beat / bar) * bar; b < m_beat + visible; b += bar) {
            const double y = kbTop - (b - m_beat) * ppb;
            if (y >= 0 && y <= kbTop) p.drawLine(QPointF(0, y), QPointF(width(), y));
        }
        QFont small = font();
        small.setPixelSize(std::max(8, static_cast<int>(ww * 0.42)));
        p.setFont(small);
        for (const auto& n : m_score->notes) {
            if (n.key < m_low || n.key > m_high) continue;
            if (n.start + n.length < m_beat || n.start > m_beat + visible) continue;
            const double y1 = kbTop - (n.start - m_beat) * ppb;
            const double y0 = kbTop - (n.start + n.length - m_beat) * ppb;
            const QRectF k = keyRect[n.key];
            QRectF r(k.left() + 1.5, std::max(0.0, y0), k.width() - 3, std::min(kbTop, y1) - std::max(0.0, y0) - 1);
            if (r.height() <= 0) continue;
            const bool now = m_beat >= n.start && m_beat < n.start + n.length;
            if (now) lit[n.staff].insert(n.key);
            QColor c = kHand[n.staff == 1 ? 1 : 0];
            if (isBlack(n.key)) c = c.darker(130);
            p.setPen(Qt::NoPen);
            p.setBrush(now ? c.lighter(140) : c);
            p.drawRoundedRect(r, 4, 4);
            if (m_showNames && r.height() > small.pixelSize() + 4) {
                p.setPen(QColor(10, 10, 14));
                p.drawText(r.adjusted(0, 0, 0, -2), Qt::AlignHCenter | Qt::AlignBottom, SurfaceView::noteLabel(n.key, false));
            }
        }
    } else {
        p.setPen(QColor(150, 150, 160));
        p.drawText(QRectF(0, 0, width(), kbTop), Qt::AlignCenter, tr("Choose a piece in the list."));
    }

    // The keyboard, the keys to play now lit in the colour of their hand.
    const auto keyColour = [&](int k, const QColor& normal) {
        if (lit[0].count(k)) return kHand[0];
        if (lit[1].count(k)) return kHand[1];
        return normal;
    };
    QFont names = font();
    names.setPixelSize(std::max(7, static_cast<int>(ww * 0.38)));
    p.setFont(names);
    for (int k = m_low; k <= m_high; ++k) {
        if (isBlack(k)) continue;
        p.setPen(QPen(QColor(40, 40, 46), 1));
        p.setBrush(keyColour(k, QColor(0xf6, 0xf2, 0xea)));
        p.drawRoundedRect(keyRect[k].adjusted(0.5, 0, -0.5, 0), 3, 3);
        if (m_showNames || k % 12 == 0) {
            p.setPen(QColor(80, 84, 92));
            p.drawText(keyRect[k].adjusted(0, 0, 0, -3), Qt::AlignHCenter | Qt::AlignBottom, SurfaceView::noteLabel(k, k % 12 == 0));
        }
    }
    for (int k = m_low; k <= m_high; ++k) {
        if (!isBlack(k)) continue;
        p.setPen(QPen(QColor(10, 10, 12), 1));
        p.setBrush(keyColour(k, QColor(0x18, 0x1a, 0x20)));
        p.drawRoundedRect(keyRect[k], 2, 2);
    }
    // The line where the notes are played.
    p.setPen(QPen(QColor(220, 60, 60), 2));
    p.drawLine(QPointF(0, kbTop - 1), QPointF(width(), kbTop - 1));
}
