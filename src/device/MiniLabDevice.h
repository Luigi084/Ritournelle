// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include <QByteArray>
#include <QColor>
#include <QElapsedTimer>
#include <QObject>
#include <QString>
#include <QStringList>
#include <QTimer>
#include <memory>
#include <string>
#include <vector>

#include "device/DeviceState.h"
#include "device/Identity.h"
#include "device/MidiPorts.h"
#include "labsupport.h"

class RtMidiIn;
class RtMidiOut;

namespace rt::device {

// The MiniLab 3 (and, through labsupport, the other Arturia controllers with a display) seen by the
// application: finds it among the system's MIDI ports and follows it when it is plugged in or out,
// decodes its controls into signals, and drives its display and pad lights.
//
// The device must be in its DAW program: the MiniLab 3 by the user (Shift + Pad 3), the KeyLab Essential mk3
// by the computer (connect selects it). In another program its controls send other messages; wrongMode() then
// tells the application to ask the user.
//
// RtMidi delivers messages on its own thread; they are passed to this object's thread before anything
// else happens, so every signal is emitted on the thread that owns the object (the GUI thread).
class MiniLabDevice : public QObject {
    Q_OBJECT
public:
    enum Command { Metronome, Save, Quantize, Undo, Redo, Bank, Part };
    explicit MiniLabDevice(QObject* parent = nullptr);
    ~MiniLabDevice() override;   // gives the display back to the device

    void start();                 // first scan now, then every 1.5 s
    void rescan();                // closes and searches again

    bool isConnected() const { return m_in != nullptr; }
    bool canDisplay() const { return m_out != nullptr; }
    bool wrongMode() const { return m_wrongMode; }
    QString modelName() const;
    int family() const { return m_model ? static_cast<int>(m_model->family) : 0; }   // cs_family, 0 when none
    int keyCount() const;                                     // 25, 49, 61 or 88 (MiniLab 3: 25)
    // The family to take when several devices are plugged in (cs_family; 0: automatic, the MiniLab 3 first).
    // Changing it while another device is open opens the preferred one, if it is there.
    void setPreferredFamily(int family);
    int preferredFamily() const { return m_preferredFamily; }
    // The supported devices plugged in (model names), and every MIDI port of the system, as last scanned.
    QStringList devicesPresent() const { return m_present; }
    QStringList systemInputs() const { return m_systemIns; }
    QStringList systemOutputs() const { return m_systemOuts; }
    // For the diagnostic: the device's other input ports listened to as well (their messages only logged).
    void setListenAll(bool on);
    QString inputPortName() const { return QString::fromStdString(m_ports.inputName); }
    QString outputPortName() const { return QString::fromStdString(m_ports.outputName); }
    const DeviceIdentity& identity() const { return m_identity; }
    int padCount() const { return m_model ? m_model->pads : 16; }
    int padBank() const { return m_padBank; }    // 0 = A, 1 = B, -1 unknown (until the user changes it)
    // What the user must do on the device for it to be in the right program (English, from labsupport).
    QString modeHint() const;
    // MIDI backends compiled into the application (ALSA, CoreMIDI, Windows MM...), for the self-test.
    static QStringList compiledBackends();

    // Two lines on the display (transliterated to ASCII, see OledText.h); kept and sent again when the
    // device comes back or returns to the DAW program.
    void showText(const QString& line1, const QString& line2);
    // A value bar (knob or fader) with two lines; to be sent right after the control event it reflects.
    void showValue(bool fader, int value, const QString& line1, const QString& line2);
    // Pad light (0..15); kept and sent again like the text.
    void setPadColor(int pad, const QColor& color);
    // Lamp of Shift + Pads 4-8 (cs_button CS_BTN_LOOP...); kept and sent again like the pads.
    void setButtonLight(int csButton, const QColor& color);
    // The buttons under the display that show a label (4 on a KeyLab Essential mk3, 8 on a KeyLab mk3, else 0),
    // and their labels (transliterated to ASCII; bit i of ACTIVE shows button i as on); kept and sent again
    // like the text, and after it (a new screen may have hidden them).
    int softButtonCount() const;
    void setSoftLabels(const QStringList& labels, unsigned active);
    // Sends the identity request again (the answer arrives as identityReceived()).
    void requestIdentity();

signals:
    void connectedChanged(bool connected);
    void identityReceived();
    void wrongModeChanged(bool wrongMode);
    void padChanged(int pad, int velocity);          // velocity 0: released
    void padPressure(int pad, int value);            // polyphonic aftertouch of a held pad
    void padBankChanged(int bank);                   // 0 = A, 1 = B (Shift + Pad 2 on the device)
    void knobChanged(int knob, int value, int delta);
    void faderChanged(int fader, int value);
    void encoderTurned(int steps);
    void encoderClicked(bool down);
    void buttonChanged(int csButton, bool down);     // cs_button (CS_BTN_PLAY...)
    void noteChanged(int note, int velocity, int channel);   // velocity 0: note off; channel 1..16
    void pitchBendChanged(int value);                // -8192..8191
    void controlChanged(int channel, int controller, int value);   // musical CC: modulation, sustain...
    void pressureChanged(int value);                 // channel pressure (aftertouch)
    // Every message in and out, with a short description, for the MIDI diagnostic window.
    void midiLogged(bool incoming, const QByteArray& bytes, const QString& meaning);
    // Buttons of the KeyLab Essential mk3 that labsupport leaves out (Command).
    void commandButton(int command, bool down);
    void problem(const QString& message);            // MIDI system error (English, technical)

private:
    void scan();
    void open(const DevicePorts& ports);
    void close(bool notify);
    void takeDisplay();           // connect + text + pad lights
    void handle(const QByteArray& msg);
    void handleChannel(const QByteArray& msg);
    void send(const uint8_t* data, size_t len, const QString& meaning);
    void setWrongMode(bool on);
    static void onMidi(double stamp, std::vector<unsigned char>* message, void* user);
    static void onKeysMidi(double stamp, std::vector<unsigned char>* message, void* user);
    void handleKeys(const QByteArray& msg);
    bool keyLabCommand(int status, int d1, int d2, const QByteArray& msg);   // a KeyLab button labsupport leaves out
    void relightPads();                                                      // every pad light sent again
    void openExtraPorts();
    void closeExtraPorts();
    struct ExtraPort {
        MiniLabDevice* self = nullptr;
        QString name;
        std::unique_ptr<RtMidiIn> in;
    };
    static void onExtraMidi(double stamp, std::vector<unsigned char>* message, void* user);

    std::unique_ptr<RtMidiIn> m_probeIn;
    std::unique_ptr<RtMidiOut> m_probeOut;
    std::unique_ptr<RtMidiIn> m_in;
    std::unique_ptr<RtMidiIn> m_keysIn;   // the keys' own port, when the device has one
    std::unique_ptr<RtMidiOut> m_out;
    DevicePorts m_ports;
    const cs_model* m_model = nullptr;
    cs_decoder m_decoder{};
    DeviceIdentity m_identity;
    QTimer m_scanTimer;
    QTimer m_refresh;              // display sent again after a pause (the firmware may redraw its own)
    QElapsedTimer m_clock;
    QElapsedTimer m_lastActivity;
    bool m_wrongMode = false;
    QString m_line1, m_line2;
    std::vector<QColor> m_pads;
    QColor m_buttonLights[64];   // by cs_button
    QStringList m_softLabels;
    unsigned m_softActive = 0;
    void sendSoftLabels();
    int m_padBank = -1;
    int m_preferredFamily = 0;
    QStringList m_present, m_systemIns, m_systemOuts;
    bool m_listenAll = false;
    std::vector<std::unique_ptr<ExtraPort>> m_extra;
    QString m_lastProblem;
};

} // namespace rt::device
