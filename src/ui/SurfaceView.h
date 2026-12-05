// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include <QColor>
#include <QElapsedTimer>
#include <QSet>
#include <QString>
#include <QWidget>
#include <array>

// The MiniLab 3 drawn on screen, following the device live: knobs, faders, pads (with their lights),
// display, main encoder, touch strips, sustain pedal and keys. Display only for now (no mouse input).
class SurfaceView : public QWidget {
    Q_OBJECT
public:
    explicit SurfaceView(QWidget* parent = nullptr);

    void setConnected(bool on);
    void setPad(int pad, int velocity);              // 0 = released
    void setPadColor(int pad, const QColor& color);
    void setKnob(int knob, int value);
    void setFader(int fader, int value);
    void encoderTurned(int steps);
    void setEncoderPressed(bool down);
    void setNote(int note, int velocity);            // 0 = released
    void setPitchBend(int value);                    // -8192..8191
    void setModulation(int value);                   // 0..127
    void setSustain(bool down);
    void setDisplayText(const QString& line1, const QString& line2);
    void setTransport(const QString& name);          // last transport button pressed, shown a moment
    void clearPlaying();                             // all keys and pads released (device unplugged)

    QSize sizeHint() const override { return {1000, 470}; }
    QSize minimumSizeHint() const override { return {640, 300}; }

protected:
    void paintEvent(QPaintEvent*) override;
    void changeEvent(QEvent* e) override;

private:
    void updateDescription();

    bool m_connected = false;
    std::array<int, 16> m_padVelocity{};
    std::array<QColor, 16> m_padColor{};
    std::array<int, 8> m_knob{};
    std::array<int, 4> m_fader{};
    int m_bank = 0;                                  // 0: pads 1-8 shown, 1: pads 9-16
    int m_encoderAngle = 0;
    bool m_encoderDown = false;
    QSet<int> m_notes;
    int m_keyboardBase = 48;                         // lowest key drawn (C3)
    int m_pitch = 0;
    int m_mod = 0;
    bool m_sustain = false;
    QString m_line1, m_line2;
    QString m_transport;
    QElapsedTimer m_transportShown;
};
