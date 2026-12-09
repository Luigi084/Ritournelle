// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include <QDialog>

namespace rt::audio {
class Engine;
}
class QPushButton;
class QTableWidget;

// The user's SFZ instruments: added from files or a whole folder, each with its family (guessed from its name,
// changed here), removed. Every change applies at once (Engine::addSfz, setSfzFamily, removeSfz); the
// instruments then appear in the list of sounds, at the head of their family.
class SfzDialog : public QDialog {
    Q_OBJECT
public:
    explicit SfzDialog(rt::audio::Engine* engine, QWidget* parent = nullptr);
    // Closed to open the library of free instruments (SfzLibraryDialog).
    bool libraryWanted() const { return m_libraryWanted; }

private:
    void fill();
    void addFiles();
    void addFolder();
    void removeSelected();
    void added(int count, int offered);

    rt::audio::Engine* m_engine;
    QTableWidget* m_table = nullptr;
    QPushButton* m_remove = nullptr;
    bool m_filling = false;
    bool m_libraryWanted = false;
};
