// SPDX-License-Identifier: GPL-3.0-or-later
#include "TrackView.h"

#include <QHelpEvent>
#include <QMenu>
#include <QMouseEvent>
#include <QPainter>
#include <QPainterPath>
#include <QToolTip>
#include <algorithm>
#include <map>

using rt::audio::LoopLayer;
using rt::audio::Looper;

namespace {
constexpr int kRowH = 30;
constexpr int kGap = 4;
constexpr int kMargin = 4;
} // namespace

TrackView::TrackView(const Looper& looper, QWidget* parent) : QWidget(parent), m_looper(looper) {
    setAccessibleName(tr("Loop layers"));
    setMouseTracking(false);
    setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Expanding);
}

QSize TrackView::sizeHint() const { return {600, kMargin * 2 + 4 * (kRowH + kGap)}; }
QSize TrackView::minimumSizeHint() const { return {240, kMargin * 2 + 2 * (kRowH + kGap)}; }

QColor TrackView::layerColor(int channel) {
    static const QColor colors[] = {QColor(0xE8, 0x74, 0x3B), QColor(0x4F, 0xA3, 0xE0), QColor(0x6C, 0xC2, 0x4A),
                                    QColor(0xC8, 0x61, 0xD9), QColor(0xF2, 0xC2, 0x30), QColor(0xE0, 0x5A, 0x73),
                                    QColor(0x3F, 0xC1, 0xB0), QColor(0x9C, 0x8C, 0xFF)};
    return colors[((channel - 1) % 8 + 8) % 8];
}

QString TrackView::layerName(int index) const {
    const auto& layers = m_looper.layers();
    if (index < 0 || index >= static_cast<int>(layers.size())) return QString();
    const LoopLayer& l = layers[index];
    QString name;
    if (l.hasKeys) name = QString::fromStdString(l.sound.name).trimmed();
    if (l.hasDrums) name = name.isEmpty() ? tr("Drums") : tr("%1 + drums").arg(name);
    if (name.isEmpty()) name = index == m_looper.recordingLayer() ? QString::fromStdString(l.sound.name).trimmed() : tr("(empty)");
    return name;
}

QRect TrackView::rowRect(int index) const {
    return QRect(kMargin, kMargin + index * (kRowH + kGap), width() - 2 * kMargin, kRowH);
}

int TrackView::rowAt(const QPoint& p) const {
    const int n = static_cast<int>(m_looper.layers().size());
    for (int i = 0; i < n; ++i)
        if (rowRect(i).contains(p)) return i;
    return -1;
}

void TrackView::paintEvent(QPaintEvent*) {
    QPainter p(this);
    p.setRenderHint(QPainter::Antialiasing, true);
    p.fillRect(rect(), QColor(30, 31, 36));

    const auto& layers = m_looper.layers();
    const int n = static_cast<int>(layers.size());
    const int w = width() - 2 * kMargin;

    // How long the drawing is: the loop, or what was recorded so far for a free loop being recorded.
    double frames = m_looper.lengthSeconds() * m_looper.sampleRate();
    if (m_looper.state() == Looper::State::RecordingFirst)
        frames = std::max(1.0, m_looper.recordedSeconds() * m_looper.sampleRate());
    const auto xOf = [&](double frame) { return frames > 0 ? kMargin + frame / frames * w : static_cast<double>(kMargin); };

    if (n == 0) {
        p.setPen(QColor(150, 150, 160));
        p.drawText(rect(), Qt::AlignCenter, tr("The layers of the loop will appear here, one colour each."));
        return;
    }

    // Beats and bars of a loop in bars.
    if (m_looper.hasGrid() && frames > 0) {
        const auto& g = m_looper.loopGrid();
        const int beats = g.beatsPerBar * g.barCount;
        const int bottom = rowRect(n - 1).bottom();
        for (int b = 1; b < beats; ++b) {
            const double x = kMargin + static_cast<double>(b) / beats * w;
            p.setPen(b % g.beatsPerBar == 0 ? QColor(120, 120, 135) : QColor(60, 60, 70));
            p.drawLine(QPointF(x, kMargin), QPointF(x, bottom));
        }
    }

    QFont nameFont = font();
    nameFont.setBold(true);
    for (int i = 0; i < n; ++i) {
        const LoopLayer& l = layers[i];
        const QRect r = rowRect(i);
        const bool recording = i == m_looper.recordingLayer();
        QColor c = layerColor(l.channel);
        if (l.muted) c = QColor(85, 85, 92);
        QPainterPath band;
        band.addRoundedRect(QRectF(r), 6, 6);
        QColor fill = c;
        fill.setAlpha(l.muted ? 120 : 150);
        p.fillPath(band, fill);

        // The notes: keys by pitch within the band, pads as short marks at the bottom.
        if (frames > 0) {
            int lo = 127, hi = 0;
            for (const auto& e : l.events)
                if ((e.status & 0xF0) == 0x90 && (e.status & 0x0F) != Looper::kDrumChannel && e.d2 > 0) {
                    lo = std::min<int>(lo, e.d1);
                    hi = std::max<int>(hi, e.d1);
                }
            if (lo > hi) lo = hi = 60;
            const double inner = r.height() - 8;
            const auto yOf = [&](int note) {
                const double t = hi > lo ? static_cast<double>(note - lo) / (hi - lo) : 0.5;
                return r.bottom() - 4 - t * (inner - 3);
            };
            QColor noteColor = l.muted ? QColor(160, 160, 165) : c.lighter(165);
            std::map<int, uint32_t> on;   // (channel << 8 | note) -> start
            const auto drawNote = [&](int note, double a, double b) {
                p.fillRect(QRectF(xOf(a), yOf(note) - 2, std::max(2.0, xOf(b) - xOf(a)), 3), noteColor);
            };
            for (const auto& e : l.events) {
                const int type = e.status & 0xF0, ch = e.status & 0x0F;
                if (ch == Looper::kDrumChannel) {
                    if (type == 0x90 && e.d2 > 0) {
                        const double x = xOf(e.frame);
                        p.fillRect(QRectF(x, r.bottom() - 9, 2, 6), noteColor);
                    }
                    continue;
                }
                const int key = ch << 8 | e.d1;
                if (type == 0x90 && e.d2 > 0) {
                    on[key] = e.frame;
                } else if (type == 0x80 || type == 0x90) {
                    auto it = on.find(key);
                    if (it == on.end()) continue;
                    if (e.frame >= it->second) {
                        drawNote(e.d1, it->second, e.frame);
                    } else {                      // held over the end of the loop: two pieces
                        drawNote(e.d1, it->second, frames);
                        drawNote(e.d1, 0, e.frame);
                    }
                    on.erase(it);
                }
            }
            for (const auto& [key, start] : on) drawNote(key & 0xFF, start, frames);   // still held
        }

        // The name, then REC or muted.
        p.setFont(nameFont);
        QString label = QStringLiteral("%1  %2").arg(i + 1).arg(layerName(i));
        if (l.muted) label += QStringLiteral("  ") + tr("(muted)");
        const QRect textRect = r.adjusted(10, 0, recording ? -60 : -8, 0);
        const QString shown = p.fontMetrics().elidedText(label, Qt::ElideRight, textRect.width());
        p.setPen(QColor(0, 0, 0, 140));
        p.drawText(textRect.translated(1, 1), Qt::AlignLeft | Qt::AlignVCenter, shown);
        p.setPen(Qt::white);
        p.drawText(textRect, Qt::AlignLeft | Qt::AlignVCenter, shown);
        if (recording) {
            p.setPen(QPen(QColor(230, 40, 40), 2));
            p.drawPath(band);
            p.setBrush(QColor(230, 40, 40));
            p.setPen(Qt::NoPen);
            p.drawEllipse(QPointF(r.right() - 48, r.center().y() + 0.5), 4.5, 4.5);
            p.setPen(Qt::white);
            p.drawText(QRect(r.right() - 42, r.top(), 40, r.height()), Qt::AlignLeft | Qt::AlignVCenter, tr("REC"));
            p.setBrush(Qt::NoBrush);
        }
    }

    // Count-in, or the play head.
    if (m_looper.countingIn()) {
        QFont big = font();
        big.setBold(true);
        big.setPointSizeF(big.pointSizeF() * 1.4);
        p.setFont(big);
        p.setPen(QColor(255, 255, 255, 220));
        p.drawText(rect(), Qt::AlignCenter, tr("Count-in..."));
    } else if (m_looper.state() == Looper::State::Playing && frames > 0) {
        const double x = kMargin + m_looper.position() * w;
        p.setPen(QPen(QColor(255, 255, 255, 230), 2));
        p.drawLine(QPointF(x, kMargin - 2), QPointF(x, rowRect(n - 1).bottom() + 2));
    }
}

void TrackView::mousePressEvent(QMouseEvent* e) {
    const int row = rowAt(e->position().toPoint());
    if (row < 0) return;
    if (e->button() == Qt::LeftButton) {
        if (row != m_looper.recordingLayer()) emit muteToggled(row);
        return;
    }
    if (e->button() != Qt::RightButton) return;
    QMenu menu(this);
    const bool muted = m_looper.layers()[row].muted;
    QAction* mute = menu.addAction(muted ? tr("Hear this layer") : tr("Mute this layer"));
    mute->setEnabled(row != m_looper.recordingLayer());
    QAction* remove = menu.addAction(tr("Remove this layer"));
    QAction* chosen = menu.exec(e->globalPosition().toPoint());
    if (chosen == mute) emit muteToggled(row);
    else if (chosen == remove) emit removeRequested(row);
}

bool TrackView::event(QEvent* e) {
    if (e->type() == QEvent::ToolTip) {
        auto* he = static_cast<QHelpEvent*>(e);
        const int row = rowAt(he->pos());
        if (row >= 0)
            QToolTip::showText(he->globalPos(), tr("%1. Click: mute or hear it. Right click: more.").arg(layerName(row)), this);
        else
            QToolTip::hideText();
        return true;
    }
    return QWidget::event(e);
}
