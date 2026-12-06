// SPDX-License-Identifier: GPL-3.0-or-later
#include "VuMeter.h"

#include <QLinearGradient>
#include <QPainter>
#include <algorithm>
#include <cmath>

namespace {
constexpr double kFloor = -48.0;       // dB at the bottom
constexpr double kFallPerTick = 1.5;   // dB per update (about 40 dB/s at 25 updates/s)
constexpr int kHoldTicks = 38;         // about 1.5 s
} // namespace

VuMeter::VuMeter(QWidget* parent) : QWidget(parent) {
    setAccessibleName(tr("Output level"));
    setToolTip(tr("Output level, left and right (dB)"));
}

QSize VuMeter::sizeHint() const { return {46, 140}; }
QSize VuMeter::minimumSizeHint() const { return {40, 80}; }

double VuMeter::toDb(float v) { return v > 1e-6f ? 20.0 * std::log10(static_cast<double>(v)) : -120.0; }

void VuMeter::setPeaks(float left, float right) {
    const double db[2] = {toDb(left), toDb(right)};
    for (int i = 0; i < 2; ++i) {
        m_level[i] = std::max(db[i], m_level[i] - kFallPerTick);
        if (db[i] >= m_hold[i]) {
            m_hold[i] = db[i];
            m_holdTicks[i] = kHoldTicks;
        } else if (m_holdTicks[i] > 0) {
            --m_holdTicks[i];
        } else {
            m_hold[i] = std::max(kFloor - 1, m_hold[i] - kFallPerTick);
        }
    }
    update();
}

void VuMeter::paintEvent(QPaintEvent*) {
    QPainter p(this);
    p.setRenderHint(QPainter::Antialiasing, false);
    const QRect r = rect().adjusted(1, 1, -1, -1);
    p.fillRect(r, QColor(24, 24, 28));

    const int scaleW = 18;                     // dB marks on the left
    const int barW = std::max(6, (r.width() - scaleW - 6) / 2);
    const int top = r.top() + 6, bottom = r.bottom() - 14, h = bottom - top;   // L and R below
    const auto y = [&](double db) { return bottom - static_cast<int>(std::round((std::clamp(db, kFloor, 0.0) - kFloor) / -kFloor * h)); };

    // Scale
    QFont f = font();
    f.setPointSizeF(std::max(6.0, f.pointSizeF() * 0.7));
    p.setFont(f);
    p.setPen(QColor(150, 150, 160));
    for (int db : {0, -6, -12, -24, -48}) {
        const int yy = y(db);
        p.drawLine(r.left() + scaleW - 4, yy, r.left() + scaleW - 1, yy);
        p.drawText(QRect(r.left(), yy - 6, scaleW - 5, 12), Qt::AlignRight | Qt::AlignVCenter, QString::number(-db));
    }

    QLinearGradient g(0, bottom, 0, top);
    g.setColorAt(0.0, QColor(40, 190, 90));
    g.setColorAt((-12.0 - kFloor) / -kFloor, QColor(120, 210, 60));
    g.setColorAt((-6.0 - kFloor) / -kFloor, QColor(235, 200, 40));
    g.setColorAt((-3.0 - kFloor) / -kFloor, QColor(240, 130, 30));
    g.setColorAt(1.0, QColor(230, 40, 40));

    for (int i = 0; i < 2; ++i) {
        const int x = r.left() + scaleW + 2 + i * (barW + 2);
        p.fillRect(QRect(x, top, barW, h), QColor(45, 45, 52));
        const int yl = y(m_level[i]);
        if (m_level[i] > kFloor) p.fillRect(QRect(x, yl, barW, bottom - yl), g);
        if (m_hold[i] > kFloor) {
            p.setPen(m_hold[i] > -0.1 ? QColor(255, 60, 60) : QColor(230, 230, 230));
            const int yh = y(m_hold[i]);
            p.drawLine(x, yh, x + barW - 1, yh);
        }
        p.setPen(QColor(170, 170, 180));
        p.drawText(QRect(x, bottom + 1, barW, 12), Qt::AlignHCenter | Qt::AlignTop, i == 0 ? QStringLiteral("L") : QStringLiteral("R"));
    }
}
