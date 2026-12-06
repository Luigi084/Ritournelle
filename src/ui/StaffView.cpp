// SPDX-License-Identifier: GPL-3.0-or-later
#include "StaffView.h"

#include <QFontDatabase>
#include <QFontMetrics>
#include <QMouseEvent>
#include <QPainter>
#include <QPainterPath>
#include <QWheelEvent>
#include <algorithm>
#include <cmath>
#include <map>

using rt::score::Glyph;
using rt::score::Score;

namespace {

const QColor kPaper(0xfb, 0xf8, 0xf1);
const QColor kInk(0x22, 0x22, 0x28);
const QColor kPlaying(0xe0, 0x6a, 0x20);

// The middle line of each staff (B4 and D3) and its bottom line (E4 and G2), as diatonic steps (C4 = 28).
constexpr int kMiddle[2] = {34, 22};
constexpr int kBottom[2] = {30, 18};

// A font that has the musical symbols (clefs), if the system has one.
QFont musicFont(double pixelSize, bool& found) {
    static int state = -1;   // -1: not looked yet, 0: none, 1: found
    static QString family;
    if (state < 0) {
        state = 0;
        const QStringList wanted = {QStringLiteral("Noto Music"), QStringLiteral("Bravura Text"), QStringLiteral("Segoe UI Symbol"),
                                    QStringLiteral("Apple Symbols"), QStringLiteral("FreeSerif"), QStringLiteral("Symbola"),
                                    QStringLiteral("DejaVu Sans")};
        const QStringList have = QFontDatabase::families();
        for (const QString& w : wanted) {
            if (!have.contains(w)) continue;
            QFont f(w);
            f.setPixelSize(40);
            if (QFontMetrics(f).inFontUcs4(0x1D11E) && QFontMetrics(f).inFontUcs4(0x1D122)) {
                family = w;
                state = 1;
                break;
            }
        }
    }
    QFont f(family.isEmpty() ? QStringLiteral("serif") : family);
    f.setPixelSize(std::max(4, static_cast<int>(pixelSize)));
    found = state == 1;
    return f;
}

// A musical symbol drawn to fill the height of a box (left-aligned), whatever the font's own metrics.
void drawSymbol(QPainter& p, char32_t code, const QRectF& box) {
    bool found = false;
    QFont f = musicFont(100, found);
    const QString text = QString::fromUcs4(&code, 1);
    const QRectF b = QFontMetricsF(f).tightBoundingRect(text);
    if (b.height() <= 0) return;
    const double scale = box.height() / b.height();
    f.setPixelSize(std::max(4, static_cast<int>(100 * scale)));
    const QRectF b2 = QFontMetricsF(f).tightBoundingRect(text);
    p.setFont(f);
    p.drawText(QPointF(box.left() - b2.left(), box.top() - b2.top()), text);
}

} // namespace

StaffView::StaffView(QWidget* parent) : QWidget(parent) {
    setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Expanding);
    setMouseTracking(false);
    setAccessibleName(tr("Score"));
}

void StaffView::setScore(const Score* score) {
    m_score = score;
    m_notation = score ? rt::score::layout(*score) : rt::score::Notation();
    // Room for the shortest notes written.
    double shortest = 1.0;
    for (int s = 0; s < 2; ++s)
        for (const Glyph& g : m_notation.staff[s]) shortest = std::min(shortest, g.length);
    m_pxPerBeat = std::clamp(30.0 / std::max(0.125, shortest), 64.0, 200.0);
    m_scroll = 0;
    m_beat = 0;
    layoutGeometry();
    update();
}

void StaffView::layoutGeometry() {
    // The two staves share the height, the lines never too far apart nor too close.
    m_space = std::clamp(height() / 24.0, 6.0, 12.0);
    m_trebleTop = std::max(m_space * 5, height() / 2.0 - m_space * 9.5);
    m_bassTop = m_trebleTop + m_space * 11;
    const int key = m_score ? std::abs(m_score->keyFifths) : 0;
    m_header = m_space * (5.5 + key * 1.05 + 3.0);
}

void StaffView::resizeEvent(QResizeEvent*) {
    layoutGeometry();
    clampScroll();
}

double StaffView::xOf(double beat) const { return m_header + beat * m_pxPerBeat - m_scroll + m_space; }

double StaffView::beatAt(double x) const { return (x - m_header - m_space + m_scroll) / m_pxPerBeat; }

double StaffView::yOf(int staff, int step) const {
    const double bottom = (staff == 0 ? m_trebleTop : m_bassTop) + 4 * m_space;
    return bottom - (step - kBottom[staff]) * m_space / 2.0;
}

void StaffView::clampScroll() {
    if (!m_score) return;
    const double total = m_notation.bars * m_score->barBeats() * m_pxPerBeat + m_header + 4 * m_space;
    m_scroll = std::clamp(m_scroll, 0.0, std::max(0.0, total - width()));
}

void StaffView::setBeat(double beat, bool follow) {
    m_beat = beat;
    if (follow) {
        // The play head at a third of the width, the line moving under it.
        const double x = m_header + beat * m_pxPerBeat + m_space;
        const double want = x - (width() - m_header) / 3.0 - m_header;
        if (x - m_scroll > width() - m_space * 4 || x - m_scroll < m_header || std::fabs(want - m_scroll) > 1) m_scroll = std::max(0.0, want);
        clampScroll();
    }
    update();
}

void StaffView::mousePressEvent(QMouseEvent* e) {
    m_dragging = false;
    m_pressX = static_cast<int>(e->position().x());
    m_pressScroll = m_scroll;
}

void StaffView::mouseMoveEvent(QMouseEvent* e) {
    if (!(e->buttons() & Qt::LeftButton)) return;
    const int dx = static_cast<int>(e->position().x()) - m_pressX;
    if (!m_dragging && std::abs(dx) < 5) return;
    m_dragging = true;
    m_scroll = m_pressScroll - dx;
    clampScroll();
    update();
}

void StaffView::mouseReleaseEvent(QMouseEvent* e) {
    if (e->button() != Qt::LeftButton || m_dragging || !m_score) return;
    const double beat = std::clamp(beatAt(e->position().x()), 0.0, m_score->endBeat());
    emit seekRequested(std::floor(beat * 4) / 4);   // on a sixteenth
}

void StaffView::wheelEvent(QWheelEvent* e) {
    const QPoint d = e->angleDelta();
    m_scroll -= (d.x() != 0 ? d.x() : d.y()) * 0.8;
    clampScroll();
    update();
}

void StaffView::paintEvent(QPaintEvent*) {
    QPainter p(this);
    p.setRenderHint(QPainter::Antialiasing, true);
    p.fillRect(rect(), kPaper);
    const double s = m_space;
    if (!m_score) {
        p.setPen(QColor(120, 120, 130));
        p.drawText(rect(), Qt::AlignCenter, tr("Choose a piece in the list."));
        return;
    }
    const double left = s;
    const double right = width() - s;

    // Staff lines, and the line that joins the two staves.
    p.setPen(QPen(kInk, 1));
    for (int staff = 0; staff < 2; ++staff) {
        const double top = staff == 0 ? m_trebleTop : m_bassTop;
        for (int i = 0; i < 5; ++i) p.drawLine(QPointF(left, top + i * s), QPointF(right, top + i * s));
    }
    p.setPen(QPen(kInk, 2));
    p.drawLine(QPointF(left, m_trebleTop), QPointF(left, m_bassTop + 4 * s));

    // Bar lines and numbers.
    const double bar = m_score->barBeats();
    QFont small = font();
    small.setPixelSize(std::max(8, static_cast<int>(s * 1.1)));
    p.setFont(small);
    for (int b = 0; b <= m_notation.bars; ++b) {
        const double x = xOf(b * bar) - s * 0.6;
        if (x < m_header - s || x > right + s) continue;
        p.setPen(QPen(kInk, b == m_notation.bars ? 3 : 1));
        p.drawLine(QPointF(x, m_trebleTop), QPointF(x, m_bassTop + 4 * s));
        if (b < m_notation.bars) {
            p.setPen(QColor(120, 110, 100));
            p.drawText(QPointF(x + 2, m_trebleTop - s * 1.2), QString::number(b + 1));
        }
    }

    // The notes, clipped to the right of the header.
    p.save();
    p.setClipRect(QRectF(m_header, 0, width() - m_header, height()));
    QFont signs = font();
    signs.setPixelSize(static_cast<int>(s * 2.4));
    for (int staff = 0; staff < 2; ++staff) {
        const auto& glyphs = m_notation.staff[staff];
        std::map<int, int> alters;   // step -> sign in force in the bar
        int barOfAlters = -1;
        for (size_t gi = 0; gi < glyphs.size(); ++gi) {
            const Glyph& g = glyphs[gi];
            const double x = xOf(g.start);
            if (x > right + 4 * s) break;
            if (g.bar != barOfAlters) {
                alters.clear();
                barOfAlters = g.bar;
            }
            const bool visible = x > m_header - 6 * s;
            const bool playing = m_beat >= g.start - 1e-6 && m_beat < g.start + g.length - 1e-6;
            p.setPen(QPen(playing ? kPlaying : kInk, 1.4));
            p.setBrush(playing ? kPlaying : kInk);
            if (g.rest) {
                if (!visible) continue;
                const double mid = (staff == 0 ? m_trebleTop : m_bassTop) + 2 * s;
                bool symbols = false;
                musicFont(s, symbols);
                if (symbols && g.value >= 4) {
                    // Quarter, eighth, sixteenth, thirty-second rests from the music font.
                    const char32_t code = g.value == 4 ? 0x1D13D : g.value == 8 ? 0x1D13E : g.value == 16 ? 0x1D13F : 0x1D140;
                    const double h = g.value == 4 ? s * 3 : g.value == 8 ? s * 2 : g.value == 16 ? s * 3 : s * 4;
                    const double top = g.value == 4 ? mid - s * 1.5 : g.value == 8 ? mid - s * 1.0 : mid - s * 1.0;
                    p.setPen(playing ? kPlaying : kInk);
                    drawSymbol(p, code, QRectF(x, top, s * 2, h));
                } else if (g.value == 1) {
                    p.drawRect(QRectF(x, mid - s, s * 1.2, s * 0.5));
                } else if (g.value == 2) {
                    p.drawRect(QRectF(x, mid - s * 0.5, s * 1.2, s * 0.5));
                } else if (g.value == 4) {
                    QPainterPath z;
                    z.moveTo(x + s * 0.2, mid - s * 1.5);
                    z.lineTo(x + s * 0.9, mid - s * 0.6);
                    z.lineTo(x + s * 0.3, mid + s * 0.1);
                    z.lineTo(x + s * 0.9, mid + s * 0.9);
                    z.quadTo(x - s * 0.1, mid + s * 0.6, x + s * 0.5, mid + s * 1.5);
                    p.setBrush(Qt::NoBrush);
                    p.setPen(QPen(playing ? kPlaying : kInk, s * 0.28));
                    p.drawPath(z);
                } else {
                    const int flags = g.value == 8 ? 1 : g.value == 16 ? 2 : 3;
                    p.setPen(QPen(playing ? kPlaying : kInk, s * 0.16));
                    p.drawLine(QPointF(x + s * 1.0, mid - s * 0.8), QPointF(x + s * 0.4, mid + s * 1.2));
                    for (int f = 0; f < flags; ++f) p.drawEllipse(QPointF(x + s * 0.35, mid - s * 0.6 + f * s * 0.7), s * 0.25, s * 0.25);
                }
                for (int d = 0; d < g.dots; ++d) p.drawEllipse(QPointF(x + s * (1.7 + d * 0.5), (staff == 0 ? m_trebleTop : m_bassTop) + 1.5 * s), s * 0.15, s * 0.15);
                continue;
            }
            // The notes of the chord: spelled, from low to high.
            std::vector<rt::score::Spelling> sp;
            for (int key : g.keys) sp.push_back(rt::score::spell(key, m_score->keyFifths));
            std::sort(sp.begin(), sp.end(), [](const auto& a, const auto& b) { return a.step < b.step; });
            double avg = 0;
            for (const auto& n : sp) avg += n.step;
            avg /= static_cast<double>(sp.size());
            const bool up = avg < kMiddle[staff];
            const double headW = s * 1.3, headH = s * 0.95;
            int prevStep = -100;
            bool prevShifted = false;
            double lowY = 0, highY = 0;
            for (size_t i = 0; i < sp.size(); ++i) {
                const int step = sp[i].step;
                const double y = yOf(staff, step);
                if (i == 0) lowY = y;
                highY = y;
                // A second: the upper note on the other side of the stem.
                const bool shifted = step - prevStep == 1 && !prevShifted;
                prevShifted = shifted;
                prevStep = step;
                const double hx = x + (shifted ? (up ? headW : -headW) : 0);
                // Sign: the key's, or the one already written in the bar.
                const int inForce = alters.count(step) ? alters[step] : rt::score::keyAlter(step, m_score->keyFifths);
                if (sp[i].alter != inForce) {
                    alters[step] = sp[i].alter;
                    if (visible) {
                        p.setFont(signs);
                        const QString sign = sp[i].alter > 0 ? QStringLiteral("♯") : sp[i].alter < 0 ? QStringLiteral("♭") : QStringLiteral("♮");
                        p.drawText(QRectF(x - s * 2.2, y - s * 2, s * 1.8, s * 3.2), Qt::AlignCenter, sign);
                    }
                }
                if (!visible) continue;
                // Ledger lines.
                p.setPen(QPen(kInk, 1));
                const int bottomLine = kBottom[staff], topLine = kBottom[staff] + 8;
                for (int l = bottomLine - 2; l >= step; l -= 2) p.drawLine(QPointF(hx - s * 0.4, yOf(staff, l)), QPointF(hx + headW + s * 0.4, yOf(staff, l)));
                for (int l = topLine + 2; l <= step; l += 2) p.drawLine(QPointF(hx - s * 0.4, yOf(staff, l)), QPointF(hx + headW + s * 0.4, yOf(staff, l)));
                // The head: hollow for whole and half notes.
                p.setPen(QPen(playing ? kPlaying : kInk, 1.4));
                p.setBrush(g.value <= 2 ? Qt::NoBrush : QBrush(playing ? kPlaying : kInk));
                p.save();
                p.translate(hx + headW / 2, y);
                p.rotate(-20);
                p.drawEllipse(QPointF(0, 0), headW / 2, headH / 2);
                p.restore();
                for (int d = 0; d < g.dots; ++d) {
                    const double dy = (step % 2 == 0) ? -s * 0.5 : 0;   // on a line: the dot in the space above
                    p.setBrush(playing ? kPlaying : kInk);
                    p.drawEllipse(QPointF(x + headW + s * (0.5 + d * 0.5), y + dy), s * 0.16, s * 0.16);
                }
            }
            if (!visible) continue;
            // Stem and flags.
            if (g.value >= 2) {
                p.setPen(QPen(playing ? kPlaying : kInk, 1.4));
                const double sx = up ? x + headW - 0.6 : x + 0.6;
                const double from = up ? lowY : highY;
                const double to = up ? highY - s * 3.5 : lowY + s * 3.5;
                p.drawLine(QPointF(sx, from), QPointF(sx, to));
                const int flags = g.value == 8 ? 1 : g.value == 16 ? 2 : g.value == 32 ? 3 : 0;
                for (int f = 0; f < flags; ++f) {
                    const double fy = to + (up ? f * s * 0.8 : -f * s * 0.8);
                    QPainterPath fl;
                    fl.moveTo(sx, fy);
                    fl.cubicTo(sx + s * 0.2, fy + (up ? s * 1.0 : -s * 1.0), sx + s * 1.2, fy + (up ? s * 1.2 : -s * 1.2), sx + s * 0.9, fy + (up ? s * 2.4 : -s * 2.4));
                    p.setBrush(Qt::NoBrush);
                    p.setPen(QPen(playing ? kPlaying : kInk, s * 0.22));
                    p.drawPath(fl);
                }
            }
            // Ties to the next glyph.
            if (g.tied && gi + 1 < glyphs.size()) {
                const double nx = xOf(glyphs[gi + 1].start);
                p.setBrush(Qt::NoBrush);
                p.setPen(QPen(kInk, 1.2));
                for (const auto& n : sp) {
                    const double y = yOf(staff, n.step) + (up ? s * 0.8 : -s * 0.8);
                    QPainterPath t;
                    t.moveTo(x + headW, y);
                    t.quadTo((x + headW + nx) / 2, y + (up ? s * 0.9 : -s * 0.9), nx, y);
                    p.drawPath(t);
                }
            }
        }
    }
    p.restore();

    // Header: clefs, key, time (over the notes going by).
    p.fillRect(QRectF(0, 0, m_header, height()), kPaper);
    p.setPen(QPen(kInk, 1));
    for (int staff = 0; staff < 2; ++staff) {
        const double top = staff == 0 ? m_trebleTop : m_bassTop;
        for (int i = 0; i < 5; ++i) p.drawLine(QPointF(left, top + i * s), QPointF(m_header, top + i * s));
    }
    p.setPen(QPen(kInk, 2));
    p.drawLine(QPointF(left, m_trebleTop), QPointF(left, m_bassTop + 4 * s));
    bool found = false;
    musicFont(s, found);
    p.setPen(kInk);
    if (found) {
        // Each clef fitted into its place by its drawn outline (fonts place these symbols differently):
        // the G clef from 1.5 spaces above the staff to 1.5 below, the F clef over the 3 top spaces.
        drawSymbol(p, 0x1D11E, QRectF(left + s * 0.4, m_trebleTop - s * 1.6, s * 4, s * 7.4));
        drawSymbol(p, 0x1D122, QRectF(left + s * 0.5, m_bassTop - s * 0.05, s * 4, s * 3.3));
    } else {
        QFont letter = font();
        letter.setPixelSize(static_cast<int>(s * 3.4));
        letter.setBold(true);
        letter.setItalic(true);
        p.setFont(letter);
        p.drawText(QRectF(left, m_trebleTop, s * 3.5, 4 * s), Qt::AlignCenter, QStringLiteral("G"));
        p.drawText(QRectF(left, m_bassTop, s * 3.5, 4 * s), Qt::AlignCenter, QStringLiteral("F"));
    }
    // Key signature.
    static const int sharpSteps[7] = {38, 35, 39, 36, 33, 37, 34};   // F5 C5 G5 D5 A4 E5 B4 on the treble staff
    static const int flatSteps[7] = {34, 37, 33, 36, 32, 35, 31};    // B4 E5 A4 D5 G4 C5 F4
    QFont signs2 = font();
    signs2.setPixelSize(static_cast<int>(s * 2.4));
    p.setFont(signs2);
    const int fifths = m_score->keyFifths;
    for (int i = 0; i < std::abs(fifths) && i < 7; ++i) {
        const int step = fifths > 0 ? sharpSteps[i] : flatSteps[i];
        const double kx = left + s * (4.6 + i * 1.05);
        for (int staff = 0; staff < 2; ++staff) {
            const double y = yOf(staff, staff == 0 ? step : step - 14);
            p.drawText(QRectF(kx - s * 0.6, y - s * 1.7, s * 1.6, s * 3.0), Qt::AlignCenter, fifths > 0 ? QStringLiteral("♯") : QStringLiteral("♭"));
        }
    }
    // Time signature.
    QFont digits = font();
    digits.setPixelSize(static_cast<int>(s * 2.2));
    digits.setBold(true);
    p.setFont(digits);
    const double tx = left + s * (4.8 + std::abs(fifths) * 1.05);
    for (int staff = 0; staff < 2; ++staff) {
        const double top = staff == 0 ? m_trebleTop : m_bassTop;
        p.drawText(QRectF(tx, top - s * 0.1, s * 2.4, 2 * s), Qt::AlignCenter, QString::number(m_score->beatsPerBar));
        p.drawText(QRectF(tx, top + 2 * s - s * 0.1, s * 2.4, 2 * s), Qt::AlignCenter, QString::number(m_score->beatUnit));
    }

    // The play head.
    const double hx = xOf(m_beat) - s * 0.3;
    if (hx >= m_header && hx <= width()) {
        p.setPen(QPen(QColor(220, 40, 40, 200), 2));
        p.drawLine(QPointF(hx, m_trebleTop - s * 2.5), QPointF(hx, m_bassTop + 6 * s));
    }
}
