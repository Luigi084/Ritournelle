// SPDX-License-Identifier: GPL-3.0-or-later
#include "SurfaceView.h"

#include <QEvent>
#include <QFontDatabase>
#include <QList>
#include <QPair>
#include <QPainter>
#include <algorithm>
#include <QPainterPath>
#include <QTimer>
#include <QtMath>

#include "labsupport.h"

namespace {

// The device keeps its own colours whatever the theme of the desktop (it is a picture of the device).
const QColor kBody(0x23, 0x2a, 0x35);
const QColor kEdge(0x3a, 0x43, 0x52);
const QColor kText(0xd9, 0xde, 0xe6);
const QColor kDim(0x8a, 0x94, 0xa3);
const QColor kAccent(0xff, 0x8a, 0x1f);
const QColor kScreen(0x05, 0x08, 0x0d);
const QColor kScreenText(0x9f, 0xe8, 0xff);

constexpr qreal kW = 1000;
constexpr qreal kH = 470;

bool isBlack(int note) {
    const int n = note % 12;
    return n == 1 || n == 3 || n == 6 || n == 8 || n == 10;
}

QString noteName(int n) {
    static const char* names[12] = {"C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B"};
    return QStringLiteral("%1%2").arg(QLatin1String(names[((n % 12) + 12) % 12])).arg(n / 12 - 1);
}

} // namespace

SurfaceView::SurfaceView(QWidget* parent) : QWidget(parent) {
    setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Expanding);
    setFocusPolicy(Qt::StrongFocus);   // reachable with the keyboard, for screen readers
    m_padColor.fill(QColor());
    updateDescription();
}

void SurfaceView::changeEvent(QEvent* e) {
    if (e->type() == QEvent::LanguageChange) updateDescription();
    QWidget::changeEvent(e);
}

void SurfaceView::updateDescription() {
    setAccessibleName(tr("%1 view").arg(m_name));
    setAccessibleDescription(tr("Shows the knobs, faders, pads and keys of the %1 as you play them.").arg(m_name));
}

void SurfaceView::setKeyboard(int family, int keys, int pads) {
    const bool keyLab = family == CS_FAMILY_KEYLAB_ESSENTIAL_MK3 || family == CS_FAMILY_KEYLAB_MK3;
    const bool minilab37 = family == CS_FAMILY_MINILAB37;
    if (minilab37) keys = 37;
    else if (!keyLab) keys = 25;
    else if (keys != 49 && keys != 61 && keys != 88) keys = 49;
    const int shown = keyLab && pads == 12 ? 12 : 8;
    if (keyLab == m_keyLab && keys == m_keys && shown == m_padsShown && minilab37 == m_padGrid) return;
    m_keyLab = keyLab;
    m_keys = keys;
    m_padsShown = shown;
    m_padGrid = minilab37;
    m_name = minilab37 ? QStringLiteral("MiniLab 37")
             : !keyLab ? QStringLiteral("MiniLab 3")
             : family == CS_FAMILY_KEYLAB_MK3 ? QStringLiteral("KeyLab %1 mk3").arg(keys)
                                               : QStringLiteral("KeyLab Essential %1 mk3").arg(keys);
    // The keys drawn at first: C3 to C5 (25), C3 to C6 (37), C2 up (49, 61), A0 to C8 (88)
    m_keyboardBase = keys == 25 || keys == 37 ? 48 : keys == 88 ? 21 : 36;
    m_knob.fill(0);
    m_fader.fill(0);
    updateDescription();
    update();
}

void SurfaceView::followNote(int note) {
    // The keys drawn move by octaves until the note is in sight.
    const int span = keyCount() - 1;
    while (note < m_keyboardBase) m_keyboardBase -= 12;
    while (note > m_keyboardBase + span) m_keyboardBase += 12;
}

void SurfaceView::setConnected(bool on) {
    m_connected = on;
    if (!on) clearPlaying();
    update();
}

void SurfaceView::clearPlaying() {
    m_padVelocity.fill(0);
    m_notes.clear();
    m_pitch = 0;
    m_sustain = false;
    m_encoderDown = false;
    update();
}

void SurfaceView::setPad(int pad, int velocity) {
    if (pad < 0 || pad >= 16) return;
    m_padVelocity[pad] = velocity;
    if (velocity > 0) m_bank = pad / 8;
    update();
}

void SurfaceView::setBank(int bank) {
    if (bank != 0 && bank != 1) return;
    m_bank = bank;
    update();
}

void SurfaceView::setPadColor(int pad, const QColor& color) {
    if (pad < 0 || pad >= 16) return;
    m_padColor[pad] = color;
    update();
}

void SurfaceView::setKnob(int knob, int value) {
    if (knob < 0 || knob >= (m_keyLab ? 9 : 8)) return;
    m_knob[knob] = qBound(0, value, 127);
    update();
}

void SurfaceView::setFader(int fader, int value) {
    if (fader < 0 || fader >= (m_keyLab ? 9 : 4)) return;
    m_fader[fader] = qBound(0, value, 127);
    update();
}

void SurfaceView::encoderTurned(int steps) {
    m_encoderAngle = (m_encoderAngle + steps * 15) % 360;
    update();
}

void SurfaceView::setEncoderPressed(bool down) {
    m_encoderDown = down;
    update();
}

QString SurfaceView::noteLabel(int note, bool octave) {
    static const char* names[12] = {QT_TR_NOOP("C"),  QT_TR_NOOP("C#"), QT_TR_NOOP("D"),  QT_TR_NOOP("D#"),
                                    QT_TR_NOOP("E"),  QT_TR_NOOP("F"),  QT_TR_NOOP("F#"), QT_TR_NOOP("G"),
                                    QT_TR_NOOP("G#"), QT_TR_NOOP("A"),  QT_TR_NOOP("A#"), QT_TR_NOOP("B")};
    const QString n = tr(names[((note % 12) + 12) % 12]);
    return octave ? n + QString::number(note / 12 - 1) : n;
}

void SurfaceView::setShowNoteNames(bool on) {
    m_showNames = on;
    update();
}

void SurfaceView::setKeyLabels(const QHash<int, QString>& labels) {
    m_labels = labels;
    update();
}

void SurfaceView::setGuideNotes(const QSet<int>& notes) {
    m_guide = notes;
    // The keys drawn follow the notes to play when they are out of sight.
    for (int note : notes) followNote(note);
    update();
}

void SurfaceView::setNote(int note, int velocity) {
    if (velocity > 0) {
        m_notes.insert(note);
        // The keys drawn follow the octave played (octave buttons, transpose).
        followNote(note);
    } else {
        m_notes.remove(note);
    }
    update();
}

void SurfaceView::setPitchBend(int value) {
    m_pitch = qBound(-8192, value, 8191);
    update();
}

void SurfaceView::setModulation(int value) {
    m_mod = qBound(0, value, 127);
    update();
}

void SurfaceView::setSustain(bool down) {
    m_sustain = down;
    update();
}

void SurfaceView::setDisplayText(const QString& line1, const QString& line2) {
    m_line1 = line1;
    m_line2 = line2;
    update();
}

void SurfaceView::setTransport(const QString& name) {
    m_transport = name;
    m_transportShown.start();
    update();
    QTimer::singleShot(2100, this, [this] { update(); });
}

void SurfaceView::paintEvent(QPaintEvent*) {
    QPainter p(this);
    p.setRenderHint(QPainter::Antialiasing);
    const qreal scale = qMin(width() / kW, height() / kH);
    p.translate((width() - kW * scale) / 2, (height() - kH * scale) / 2);
    p.scale(scale, scale);
    if (!m_connected) p.setOpacity(0.45);

    QFont small = font();
    small.setPixelSize(13);
    QFont label = font();
    label.setPixelSize(15);
    label.setBold(true);

    // Body
    p.setPen(QPen(kEdge, 2));
    p.setBrush(kBody);
    p.drawRoundedRect(QRectF(10, 10, 980, 450), 22, 22);

    // Touch strips: pitch (from the centre) and modulation (from the bottom)
    const auto strip = [&](qreal x, const QString& name, qreal from, qreal to) {
        const QRectF r(x, 40, 34, 190);
        p.setPen(QPen(kEdge, 1.5));
        p.setBrush(kBody.darker(130));
        p.drawRoundedRect(r, 8, 8);
        const qreal y1 = r.bottom() - from * r.height(), y2 = r.bottom() - to * r.height();
        p.setPen(Qt::NoPen);
        p.setBrush(kAccent);
        p.drawRoundedRect(QRectF(r.left() + 5, qMin(y1, y2), r.width() - 10, qMax(2.0, qAbs(y2 - y1))), 4, 4);
        p.setPen(kDim);
        p.setFont(small);
        p.drawText(QRectF(x - 10, 236, 54, 18), Qt::AlignCenter, name);
    };
    strip(40, tr("Pitch"), 0.5, 0.5 + m_pitch / 16384.0);
    strip(90, tr("Mod"), 0.0, m_mod / 127.0);

    // Sustain pedal
    {
        const QRectF r(36, 262, 92, 22);
        p.setPen(QPen(m_sustain ? kAccent : kEdge, 1.5));
        p.setBrush(m_sustain ? kAccent.darker(160) : kBody);
        p.drawRoundedRect(r, 11, 11);
        p.setPen(m_sustain ? kText : kDim);
        p.setFont(small);
        p.drawText(r, Qt::AlignCenter, tr("Sustain"));
    }

    if (m_keyLab) drawKeyLabTop(p, small, label);
    else drawMiniLabTop(p, small, label);

    // Keys: 25, 49, 61 or 88, following the octave played
    {
        const QRectF area(40, 296, 920, 150);
        int whites = 0;
        for (int note = m_keyboardBase; note < m_keyboardBase + keyCount(); ++note) whites += isBlack(note) ? 0 : 1;
        const qreal ww = area.width() / whites;
        int w = 0;
        QList<QPair<QRectF, int>> blacks;
        for (int note = m_keyboardBase; note < m_keyboardBase + keyCount(); ++note) {
            if (isBlack(note)) {
                blacks.append({QRectF(area.left() + w * ww - ww * 0.32, area.top(), ww * 0.64, area.height() * 0.62), note});
                continue;
            }
            const QRectF r(area.left() + w * ww, area.top(), ww, area.height());
            p.setPen(QPen(kBody, 2));
            QColor key(0xf6, 0xf2, 0xea);
            if (m_guide.contains(note)) key = QColor(0x6c, 0xb4, 0xf0);
            if (m_notes.contains(note)) key = kAccent;
            p.setBrush(key);
            p.drawRoundedRect(r.adjusted(1, 0, -1, 0), 4, 4);
            // Narrow keys (88): the names of the Cs only.
            const QString label = m_labels.value(note, m_showNames && (ww > 22 || note % 12 == 0) ? noteLabel(note, note % 12 == 0) : QString());
            if (!label.isEmpty() || note % 12 == 0) {
                p.setPen(QColor(0x40, 0x46, 0x50));
                QFont f = small;
                if (!m_labels.isEmpty()) f.setPixelSize(std::max(8, f.pixelSize() - 3));
                p.setFont(f);
                const QString text = label.isEmpty() ? noteName(note) : label;
                p.drawText(r.adjusted(2, area.height() * 0.62, -2, -6), Qt::AlignHCenter | Qt::AlignBottom | Qt::TextWordWrap, text);
            }
            ++w;
        }
        for (const auto& b : blacks) {
            p.setPen(QPen(kBody, 1.5));
            QColor key(0x14, 0x18, 0x1f);
            if (m_guide.contains(b.second)) key = QColor(0x2f, 0x7f, 0xd0);
            if (m_notes.contains(b.second)) key = kAccent.darker(115);
            p.setBrush(key);
            p.drawRoundedRect(b.first, 3, 3);
            const QString label = m_labels.value(b.second, m_showNames && ww > 22 ? noteLabel(b.second, false) : QString());
            if (!label.isEmpty()) {
                QFont f = small;
                f.setPixelSize(std::max(7, f.pixelSize() - 4));
                p.setFont(f);
                p.setPen(QColor(0xe0, 0xe4, 0xea));
                p.drawText(b.first.adjusted(1, 4, -1, -4), Qt::AlignHCenter | Qt::AlignBottom | Qt::TextWordWrap, label);
            }
        }
    }

    if (!m_connected) {
        p.setOpacity(1.0);
        QFont big = font();
        big.setPixelSize(26);
        big.setBold(true);
        p.setFont(big);
        p.setPen(kText);
        QRectF band(10, 200, 980, 70);
        p.setPen(Qt::NoPen);
        p.setBrush(QColor(0, 0, 0, 150));
        p.drawRect(band);
        p.setPen(kText);
        p.drawText(band, Qt::AlignCenter, tr("Plug in your keyboard"));
    }
}

void SurfaceView::drawDisplay(QPainter& p, const QRectF& r) {
    p.setPen(QPen(kEdge, 2));
    p.setBrush(kScreen);
    p.drawRoundedRect(r, 8, 8);
    QFont mono = QFontDatabase::systemFont(QFontDatabase::FixedFont);
    mono.setPixelSize(17);
    p.setFont(mono);
    p.setPen(kScreenText);
    const QFontMetricsF fm(mono);
    const auto line = [&](const QString& s, qreal y) { p.drawText(QPointF(r.left() + 12, y), fm.elidedText(s, Qt::ElideRight, r.width() - 24)); };
    line(m_connected ? m_line1 : QStringLiteral("--"), r.top() + r.height() * 0.40);
    line(m_connected ? m_line2 : QString(), r.top() + r.height() * 0.76);
}

void SurfaceView::drawEncoder(QPainter& p, const QPointF& c, qreal radius) {
    p.setPen(QPen(m_encoderDown ? kAccent : kEdge, m_encoderDown ? 4 : 2));
    p.setBrush(kBody.lighter(125));
    p.drawEllipse(c, radius, radius);
    const qreal a = qDegreesToRadians(static_cast<qreal>(m_encoderAngle) - 90);
    p.setPen(QPen(kText, 4, Qt::SolidLine, Qt::RoundCap));
    p.drawLine(c + QPointF(qCos(a) * radius / 3, qSin(a) * radius / 3), c + QPointF(qCos(a) * radius * 0.78, qSin(a) * radius * 0.78));
}

void SurfaceView::drawKnob(QPainter& p, const QPointF& c, qreal r, int value, int number, const QFont& small) {
    const qreal ring = r * 0.23;
    p.setPen(QPen(kEdge, r * 0.19, Qt::SolidLine, Qt::RoundCap));
    p.setBrush(Qt::NoBrush);
    const QRectF arc(c.x() - r - ring, c.y() - r - ring, 2 * (r + ring), 2 * (r + ring));
    p.drawArc(arc, 225 * 16, -270 * 16);
    p.setPen(QPen(kAccent, r * 0.19, Qt::SolidLine, Qt::RoundCap));
    const int span = static_cast<int>(-270.0 * value / 127.0 * 16);
    if (span) p.drawArc(arc, 225 * 16, span);
    p.setPen(QPen(kEdge, 1.5));
    p.setBrush(kBody.lighter(135));
    p.drawEllipse(c, r - r * 0.15, r - r * 0.15);
    const qreal a = qDegreesToRadians(225.0 - 270.0 * value / 127.0);
    p.setPen(QPen(kText, qMax(2.0, r * 0.12), Qt::SolidLine, Qt::RoundCap));
    p.drawLine(c + QPointF(qCos(a) * r * 0.23, -qSin(a) * r * 0.23), c + QPointF(qCos(a) * r * 0.69, -qSin(a) * r * 0.69));
    if (number > 0) {
        p.setPen(kDim);
        p.setFont(small);
        p.drawText(QRectF(c.x() + r + 2, c.y() + r - 10, 20, 16), Qt::AlignLeft | Qt::AlignVCenter, QString::number(number));
    }
}

void SurfaceView::drawFader(QPainter& p, qreal x, qreal top, qreal height, int value, int number, const QFont& small) {
    const QRectF track(x - 4, top, 8, height);
    p.setPen(Qt::NoPen);
    p.setBrush(kBody.darker(140));
    p.drawRoundedRect(track, 4, 4);
    const qreal y = track.bottom() - track.height() * value / 127.0;
    p.setBrush(kAccent.darker(130));
    p.drawRoundedRect(QRectF(x - 2, y, 4, track.bottom() - y), 2, 2);
    p.setPen(QPen(kEdge, 1.5));
    p.setBrush(kText);
    p.drawRoundedRect(QRectF(x - 12, y - 7, 24, 14), 3, 3);
    p.setPen(kDim);
    p.setFont(small);
    p.drawText(QRectF(x - 12, track.bottom() + 5, 24, 16), Qt::AlignCenter, QString::number(number));
}

void SurfaceView::drawPad(QPainter& p, const QRectF& r, int pad) {
    const QColor light = m_padColor[pad].isValid() ? m_padColor[pad] : kBody.lighter(140);
    const int v = m_padVelocity[pad];
    p.setPen(QPen(v ? QColor(Qt::white) : kEdge, v ? 3 : 1.5));
    p.setBrush(v ? light.lighter(100 + v) : light.darker(170));
    p.drawRoundedRect(r, 7, 7);
    p.setPen(v ? QColor(Qt::black) : kText);
    p.drawText(r, Qt::AlignCenter, QString::number(pad + 1));
}

void SurfaceView::drawMiniLabTop(QPainter& p, const QFont& small, const QFont& label) {
    drawDisplay(p, QRectF(150, 45, 236, 82));
    drawEncoder(p, QPointF(268, 185), 36);
    // Last transport button (Shift + pads 4-8), shown two seconds
    if (!m_transport.isEmpty() && m_transportShown.isValid() && m_transportShown.elapsed() < 2000) {
        p.setPen(kAccent);
        p.setFont(label);
        p.drawText(QRectF(150, 232, 236, 22), Qt::AlignCenter, m_transport);
    }
    // Knobs: two rows of four
    for (int i = 0; i < 8; ++i) drawKnob(p, QPointF(450 + (i % 4) * 100, 62 + (i / 4) * 78), 26, m_knob[i], i + 1, small);
    // Pads: the bank played last (A: 1-8, B: 9-16), in a row
    p.setFont(small);
    p.setPen(kDim);
    if (m_padGrid) {   // MiniLab 37: two rows of four, beside the bank's name
        p.drawText(QRectF(405, 192, 140, 36), Qt::AlignLeft | Qt::AlignTop | Qt::TextWordWrap,
                   m_bank == 0 ? tr("Pads - bank A (1-8)") : tr("Pads - bank B (9-16)"));
        for (int k = 0; k < 8; ++k) drawPad(p, QRectF(560 + (k % 4) * 52, 190 + (k / 4) * 48, 44, 42), m_bank * 8 + k);
    } else {
        p.drawText(QRectF(405, 192, 408, 16), Qt::AlignLeft | Qt::AlignVCenter, m_bank == 0 ? tr("Pads - bank A (1-8)") : tr("Pads - bank B (9-16)"));
        for (int k = 0; k < 8; ++k) drawPad(p, QRectF(405 + k * 52, 212, 44, 44), m_bank * 8 + k);
    }
    // Faders
    for (int i = 0; i < 4; ++i) drawFader(p, 852 + i * 34, 45, 190, m_fader[i], i + 1, small);
}

void SurfaceView::drawKeyLabTop(QPainter& p, const QFont& small, const QFont& label) {
    // Display, main encoder under it, the last button pressed beside the encoder
    drawDisplay(p, QRectF(150, 40, 230, 76));
    drawEncoder(p, QPointF(205, 178), 32);
    if (!m_transport.isEmpty() && m_transportShown.isValid() && m_transportShown.elapsed() < 2000) {
        p.setPen(kAccent);
        p.setFont(label);
        p.drawText(QRectF(245, 150, 150, 56), Qt::AlignCenter | Qt::TextWordWrap, m_transport);
    }
    // Pads: two rows of four, the bank played last (A: 1-8, B: 9-16); or the KeyLab mk3's twelve, three rows of four
    p.setFont(small);
    p.setPen(kDim);
    if (m_padsShown == 12) {
        p.drawText(QRectF(404, 38, 220, 16), Qt::AlignLeft | Qt::AlignVCenter, tr("Pads"));
        for (int k = 0; k < 12; ++k) drawPad(p, QRectF(404 + (k % 4) * 54, 58 + (k / 4) * 50, 46, 44), k);
    } else {
        p.drawText(QRectF(404, 38, 220, 16), Qt::AlignLeft | Qt::AlignVCenter, m_bank == 0 ? tr("Pads - bank A (1-8)") : tr("Pads - bank B (9-16)"));
        for (int k = 0; k < 8; ++k) drawPad(p, QRectF(404 + (k % 4) * 54, 60 + (k / 4) * 54, 46, 46), m_bank * 8 + k);
    }
    // Nine knobs in a row, nine faders under them
    for (int i = 0; i < 9; ++i) {
        const qreal x = 662 + i * 37;
        drawKnob(p, QPointF(x, 62), 13, m_knob[i], 0, small);
        drawFader(p, x, 96, 140, m_fader[i], i + 1, small);
    }
}
