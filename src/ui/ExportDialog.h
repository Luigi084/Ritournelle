// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include <QDialog>

#include "audio/Engine.h"
#include "audio/Exporter.h"

class QComboBox;
class QLabel;
class QLineEdit;
class QPushButton;
class QSpinBox;

// Writing the last recording, or the loop, as a file: FLAC (16 or 24 bits, 44.1 to 192 kHz; 24 bits / 48 kHz
// by default), Ogg Opus or MP3, where the person chooses. The choices are kept for the next time.
class ExportDialog : public QDialog {
    Q_OBJECT
public:
    enum Source { Recording, Loop };
    // Asks, writes (with a progress window that can cancel), then offers to show the file. Does nothing when
    // there is nothing to write.
    static void run(QWidget* parent, rt::audio::Engine* engine, Source source);

private:
    ExportDialog(QWidget* parent, Source source);
    rt::audio::ExportOptions options() const;
    int turns() const;
    void formatChanged();
    void browse();
    void save();
    QString defaultName() const;

    Source m_source;
    QComboBox* m_format = nullptr;
    QComboBox* m_bits = nullptr;
    QComboBox* m_rate = nullptr;
    QLabel* m_bitsLabel = nullptr;
    QLabel* m_about = nullptr;
    QSpinBox* m_turns = nullptr;
    QLineEdit* m_path = nullptr;
    QPushButton* m_ok = nullptr;
};
