// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include <QColor>
#include <QElapsedTimer>
#include <QHash>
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
    void setBank(int bank);                          // the bank chosen on the MiniLab (Shift + Pad 2): 0 = A, 1 = B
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
    // The name of every key written on it (C D E... or Do Ré Mi..., as the language says), and labels that
    // replace them (the drum of each key when a drum kit is on the keys).
    void setShowNoteNames(bool on);
    void setKeyLabels(const QHash<int, QString>& labels);
    // Keys to play now (a score being played), lit in another colour.
    void setGuideNotes(const QSet<int>& notes);
    // "C4", "Do4"... in the language of the interface.
    static QString noteLabel(int note, bool octave = true);

    // Drawn to scale in whatever room it is given: small by default, the loop gets the room.
    QSize sizeHint() const override { return {520, 245}; }
    QSize minimumSizeHint() const override { return {300, 140}; }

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
    QSet<int> m_guide;
    bool m_showNames = false;
    QHash<int, QString> m_labels;
    int m_keyboardBase = 48;                         // lowest key drawn (C3)
    int m_pitch = 0;
    int m_mod = 0;
    bool m_sustain = false;
    QString m_line1, m_line2;
    QString m_transport;
    QElapsedTimer m_transportShown;
};
