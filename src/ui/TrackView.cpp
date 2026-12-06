// SPDX-License-Identifier: GPL-3.0-or-later
#include "TrackView.h"

#include <QHelpEvent>
#include <QMenu>
#include <QMouseEvent>
#include <QPainter>
#include <QPainterPath>
#include <QToolTip>
#include <algorithm>
#include <cmath>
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

bool TrackView::selection(int& layer, int& clip) const {
    const auto& layers = m_looper.layers();
    for (int i = 0; i < static_cast<int>(layers.size()); ++i) {
        if (layers[i].channel != m_selChannel) continue;
        const auto& c = layers[i].clips;
        const auto it = std::find(c.begin(), c.end(), m_selUnit);
        if (it == c.end()) return false;
        layer = i;
        clip = static_cast<int>(it - c.begin());
        return true;
    }
    return false;
}

void TrackView::select(int layer, int clip) {
    const auto& layers = m_looper.layers();
    if (layer < 0 || layer >= static_cast<int>(layers.size()) || clip < 0 || clip >= static_cast<int>(layers[layer].clips.size())) {
        m_selChannel = m_selUnit = -1;
    } else {
        m_selChannel = layers[layer].channel;
        m_selUnit = layers[layer].clips[clip];
    }
    update();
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

double TrackView::frames() const {
    // The loop, or what was recorded so far for a free loop being recorded.
    if (m_looper.state() == Looper::State::RecordingFirst) return std::max(1.0, m_looper.recordedSeconds() * m_looper.sampleRate());
    return static_cast<double>(m_looper.length());
}

QRectF TrackView::clipRect(int layer, int unit) const {
    const QRect r = rowRect(layer);
    const double total = frames();
    const double unitF = m_looper.unitFrames();
    if (unitF <= 0 || total <= 0) return QRectF(r);   // the length is not known yet: the whole lane
    const LoopLayer& l = m_looper.layers()[layer];
    const double x0 = r.left() + m_looper.unitFrame(unit) / total * r.width();
    const double x1 = r.left() + m_looper.unitFrame(unit + l.units) / total * r.width();
    return QRectF(x0, r.top(), std::max(3.0, x1 - x0), r.height());
}

bool TrackView::clipAt(const QPoint& p, int& layer, int& clip) const {
    const int row = rowAt(p);
    if (row < 0) return false;
    const auto& c = m_looper.layers()[row].clips;
    for (int k = 0; k < static_cast<int>(c.size()); ++k)
        if (clipRect(row, c[k]).contains(QPointF(p))) {
            layer = row;
            clip = k;
            return true;
        }
    return false;
}

void TrackView::paintEvent(QPaintEvent*) {
    QPainter p(this);
    p.setRenderHint(QPainter::Antialiasing, true);
    p.fillRect(rect(), QColor(30, 31, 36));

    const auto& layers = m_looper.layers();
    const int n = static_cast<int>(layers.size());
    const int w = width() - 2 * kMargin;
    const double total = frames();

    if (n == 0) {
        p.setPen(QColor(150, 150, 160));
        p.drawText(rect(), Qt::AlignCenter, tr("The layers of the loop will appear here, one colour each."));
        return;
    }

    // The lanes.
    for (int i = 0; i < n; ++i) {
        QPainterPath lane;
        lane.addRoundedRect(QRectF(rowRect(i)), 6, 6);
        p.fillPath(lane, QColor(44, 45, 52));
    }

    // Beats and bars of a loop in bars; units of a free loop made of several.
    const int bottom = rowRect(n - 1).bottom();
    const int units = m_looper.unitCount();
    if (total > 0 && units > 0) {
        if (m_looper.hasGrid()) {
            const int bpb = m_looper.loopGrid().beatsPerBar;
            const int beats = bpb * units;
            const double beatPx = static_cast<double>(w) / beats;
            for (int b = 1; b < beats; ++b) {
                if (b % bpb != 0 && beatPx < 6) continue;   // too dense: bars only
                const double x = kMargin + static_cast<double>(b) / beats * w;
                p.setPen(b % bpb == 0 ? QColor(120, 120, 135) : QColor(60, 60, 70));
                p.drawLine(QPointF(x, kMargin), QPointF(x, bottom));
            }
        } else {
            p.setPen(QColor(90, 90, 105));
            for (int u = 1; u < units; ++u) {
                const double x = kMargin + m_looper.unitFrame(u) / total * w;
                p.drawLine(QPointF(x, kMargin), QPointF(x, bottom));
            }
        }
    }

    int selLayer = -1, selClip = -1;
    selection(selLayer, selClip);
    const double unitF = m_looper.unitFrames();
    QFont nameFont = font();
    nameFont.setBold(true);
    for (int i = 0; i < n; ++i) {
        const LoopLayer& l = layers[i];
        const QRect r = rowRect(i);
        const bool recording = i == m_looper.recordingLayer();
        QColor c = layerColor(l.channel);
        if (l.muted) c = QColor(85, 85, 92);
        const QColor noteColor = l.muted ? QColor(160, 160, 165) : c.lighter(165);

        // Notes of one block: keys by pitch, pads as short marks at the bottom.
        int lo = 127, hi = 0;
        for (const auto& e : l.events)
            if ((e.status & 0xF0) == 0x90 && (e.status & 0x0F) != Looper::kDrumChannel && e.d2 > 0) {
                lo = std::min<int>(lo, e.d1);
                hi = std::max<int>(hi, e.d1);
            }
        if (lo > hi) lo = hi = 60;
        const double blockFrames = unitF > 0 ? static_cast<double>(m_looper.unitFrame(l.units)) : total;
        const auto drawBlock = [&](const QRectF& b, bool ghost) {
            QPainterPath band;
            band.addRoundedRect(b, 6, 6);
            QColor fill = c;
            fill.setAlpha(ghost ? 70 : (l.muted ? 120 : 150));
            p.fillPath(band, fill);
            if (blockFrames <= 0) return band;
            const double inner = b.height() - 8;
            const auto xOf = [&](double f) { return b.left() + f / blockFrames * b.width(); };
            const auto yOf = [&](int note) {
                const double t = hi > lo ? static_cast<double>(note - lo) / (hi - lo) : 0.5;
                return b.bottom() - 4 - t * (inner - 3);
            };
            const auto drawNote = [&](int note, double a, double e) {
                p.fillRect(QRectF(xOf(a), yOf(note) - 2, std::max(2.0, xOf(e) - xOf(a)), 3), noteColor);
            };
            std::map<int, uint32_t> on;   // (channel << 8 | note) -> start
            for (const auto& e : l.events) {
                const int type = e.status & 0xF0, ch = e.status & 0x0F;
                if (ch == Looper::kDrumChannel) {
                    if (type == 0x90 && e.d2 > 0) p.fillRect(QRectF(xOf(e.frame), b.bottom() - 9, 2, 6), noteColor);
                    continue;
                }
                const int key = ch << 8 | e.d1;
                if (type == 0x90 && e.d2 > 0) {
                    on[key] = e.frame;
                } else if (type == 0x80 || type == 0x90) {
                    auto it = on.find(key);
                    if (it == on.end()) {
                        drawNote(e.d1, 0, e.frame);   // started at the end of the block before
                        continue;
                    }
                    drawNote(e.d1, it->second, e.frame);
                    on.erase(it);
                }
            }
            for (const auto& [key, start] : on) drawNote(key & 0xFF, start, blockFrames);   // still held
            return band;
        };
        for (int k = 0; k < static_cast<int>(l.clips.size()); ++k) {
            const QRectF b = clipRect(i, l.clips[k]);
            const QPainterPath band = drawBlock(b, false);
            if (i == selLayer && k == selClip) {
                p.setPen(QPen(Qt::white, 2));
                p.drawPath(band);
                if (m_dragging && m_dragTo >= 0 && m_dragTo != l.clips[k]) {
                    const QRectF g = clipRect(i, m_dragTo);
                    drawBlock(g, true);
                    p.setPen(QPen(Qt::white, 1.5, Qt::DashLine));
                    p.drawRoundedRect(g, 6, 6);
                }
            }
            if (recording) {
                p.setPen(QPen(QColor(230, 40, 40), 2));
                p.drawPath(band);
            }
        }

        // The name, then REC or muted, at the left of the lane.
        p.setFont(nameFont);
        QString label = QStringLiteral("%1  %2").arg(i + 1).arg(layerName(i));
        if (l.muted) label += QStringLiteral("  ") + tr("(muted)");
        if (l.clips.size() > 1) label += QStringLiteral("  ×%1").arg(l.clips.size());
        const QRect textRect = r.adjusted(10, 0, recording ? -60 : -8, 0);
        const QString shown = p.fontMetrics().elidedText(label, Qt::ElideRight, textRect.width());
        p.setPen(QColor(0, 0, 0, 160));
        p.drawText(textRect.translated(1, 1), Qt::AlignLeft | Qt::AlignVCenter, shown);
        p.setPen(Qt::white);
        p.drawText(textRect, Qt::AlignLeft | Qt::AlignVCenter, shown);
        if (recording) {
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
    } else if (m_looper.state() == Looper::State::Playing && total > 0) {
        const double x = kMargin + m_looper.position() * w;
        p.setPen(QPen(QColor(255, 255, 255, 230), 2));
        p.drawLine(QPointF(x, kMargin - 2), QPointF(x, bottom + 2));
    }
}

void TrackView::mousePressEvent(QMouseEvent* e) {
    const QPoint pos = e->position().toPoint();
    int layer = -1, clip = -1;
    const bool onClip = clipAt(pos, layer, clip);
    if (e->button() == Qt::LeftButton) {
        if (onClip) select(layer, clip);
        else select(-1, -1);
        m_pressed = onClip;
        m_dragging = false;
        m_dragTo = -1;
        m_pressPos = pos;
        return;
    }
    if (e->button() != Qt::RightButton) return;
    const int row = rowAt(pos);
    if (row < 0) return;
    if (onClip) select(layer, clip);
    contextMenu(e->globalPosition().toPoint(), row, onClip ? clip : -1);
}

void TrackView::mouseMoveEvent(QMouseEvent* e) {
    if (!m_pressed || !m_looper.canArrange()) return;
    int layer = -1, clip = -1;
    if (!selection(layer, clip)) return;
    const QPoint pos = e->position().toPoint();
    if (!m_dragging && (pos - m_pressPos).manhattanLength() < 5) return;
    m_dragging = true;
    const double total = frames();
    const int w = width() - 2 * kMargin;
    if (total <= 0 || w <= 0 || m_looper.unitFrames() <= 0) return;
    // Magnetic: on a whole unit (a bar, or the first loop's length).
    const double unitPx = m_looper.unitFrames() / total * w;
    const int start = m_looper.layers()[layer].clips[clip];
    const int to = std::max(0, start + static_cast<int>(std::lround((pos.x() - m_pressPos.x()) / unitPx)));
    if (to != m_dragTo) {
        m_dragTo = to;
        update();
    }
}

void TrackView::mouseReleaseEvent(QMouseEvent* e) {
    if (e->button() != Qt::LeftButton) return;
    const bool moved = m_dragging && m_dragTo >= 0;
    const int to = m_dragTo;
    m_pressed = m_dragging = false;
    m_dragTo = -1;
    int layer = -1, clip = -1;
    if (moved && selection(layer, clip) && to != m_looper.layers()[layer].clips[clip]) {
        m_selUnit = to;   // the selection follows the block (if the place is taken, it stays where it was)
        emit clipMoved(layer, clip, to);
        int l2 = -1, c2 = -1;
        if (!selection(l2, c2)) select(layer, std::min<int>(clip, static_cast<int>(m_looper.layers()[layer].clips.size()) - 1));
    }
    update();
}

void TrackView::mouseDoubleClickEvent(QMouseEvent* e) {
    const int row = rowAt(e->position().toPoint());
    if (row >= 0 && row != m_looper.recordingLayer() && e->button() == Qt::LeftButton) emit muteToggled(row);
}

void TrackView::contextMenu(const QPoint& global, int row, int clip) {
    QMenu menu(this);
    const bool arrange = m_looper.canArrange();
    QAction* duplicate = nullptr;
    QAction* copy = nullptr;
    QAction* removeClip = nullptr;
    if (clip >= 0) {
        duplicate = menu.addAction(tr("Duplicate this block..."));
        duplicate->setEnabled(arrange);
        copy = menu.addAction(tr("Copy this block") + QStringLiteral("\t") + QKeySequence(QKeySequence::Copy).toString(QKeySequence::NativeText));
        copy->setEnabled(arrange);
    }
    QAction* paste = menu.addAction(tr("Paste after the copied block") + QStringLiteral("\t") +
                                    QKeySequence(QKeySequence::Paste).toString(QKeySequence::NativeText));
    paste->setEnabled(arrange && m_canPaste);
    menu.addSeparator();
    QAction* mix = menu.addAction(tr("Volume and pan..."));
    const bool muted = m_looper.layers()[row].muted;
    QAction* mute = menu.addAction(muted ? tr("Hear this layer") : tr("Mute this layer"));
    mute->setEnabled(row != m_looper.recordingLayer());
    menu.addSeparator();
    if (clip >= 0 && m_looper.layers()[row].clips.size() > 1) {
        removeClip = menu.addAction(tr("Remove this block"));
        removeClip->setEnabled(arrange);
    }
    QAction* remove = menu.addAction(tr("Remove this layer"));
    QAction* chosen = menu.exec(global);
    if (!chosen) return;
    if (chosen == mute) emit muteToggled(row);
    else if (chosen == remove) emit removeRequested(row);
    else if (chosen == mix) emit mixRequested(row);
    else if (chosen == paste) emit pasteRequested();
    else if (chosen == duplicate) emit duplicateRequested(row, clip);
    else if (chosen == copy) emit copyRequested(row, clip);
    else if (chosen == removeClip) emit removeClipRequested(row, clip);
}

bool TrackView::event(QEvent* e) {
    if (e->type() == QEvent::ToolTip) {
        auto* he = static_cast<QHelpEvent*>(e);
        const int row = rowAt(he->pos());
        if (row >= 0)
            QToolTip::showText(he->globalPos(),
                               tr("%1. Drag a block to move it along the loop; double click: mute or hear the layer; "
                                  "right click: duplicate, copy, volume...")
                                   .arg(layerName(row)),
                               this);
        else
            QToolTip::hideText();
        return true;
    }
    return QWidget::event(e);
}
