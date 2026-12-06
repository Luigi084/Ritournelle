// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include <QByteArray>
#include <QDialog>
#include <functional>

class QLabel;
class QPlainTextEdit;
class QPushButton;
class QCheckBox;

namespace rt::device { class MiniLabDevice; }

// MIDI diagnostic: every message to and from the device, with what it means, to be saved in a text
// file and attached to a bug report (it replaces captures made with other tools).
class DiagnosticDialog : public QDialog {
    Q_OBJECT
public:
    explicit DiagnosticDialog(rt::device::MiniLabDevice* device, QWidget* parent = nullptr);

    void log(bool incoming, const QByteArray& bytes, const QString& meaning);
    void note(const QString& text);   // a line of its own (connection, problem...)
    // A line about the sound output, asked again every second and shown in the header.
    void setAudioInfo(std::function<QString()> info);

protected:
    void changeEvent(QEvent* e) override;
    void hideEvent(QHideEvent* e) override;   // the other ports no longer listened to

private:
    void retranslate();
    void refreshHeader();
    void save();
    QString header() const;

    rt::device::MiniLabDevice* m_device;
    std::function<QString()> m_audioInfo;
    QString m_audioLine;
    QLabel* m_info = nullptr;
    QPlainTextEdit* m_text = nullptr;
    QPushButton* m_pause = nullptr;
    QCheckBox* m_listenAll = nullptr;
    QPushButton* m_mark = nullptr;   // a numbered line in the list, between the steps of a test
    int m_marks = 0;
    QPushButton* m_clear = nullptr;
    QPushButton* m_copy = nullptr;
    QPushButton* m_save = nullptr;
    QPushButton* m_identity = nullptr;
    QPushButton* m_close = nullptr;
};
