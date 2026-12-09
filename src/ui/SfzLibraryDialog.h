// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include <QDialog>
#include <QList>
#include <QStringList>
#include <QTimer>
#include <atomic>

#include "audio/SfzCatalog.h"

namespace rt::audio {
class Engine;
}
class QLabel;
class QNetworkAccessManager;
class QNetworkReply;
class QFile;
class QProgressBar;
class QPushButton;
class QThread;
class QTreeWidget;
class QTreeWidgetItem;

// The library of free SFZ instruments (the catalogue, data/sfz-catalog.json): sorted by family, each with its
// installed size, licence and credit; checked one by one, or the light selection, or everything. Installing
// downloads each instrument from its authors' repository, unpacks it in pieces into the library folder, checks
// it against the catalogue (an instrument whose content differs is not installed) and adds its programs to the
// list of sounds, in their family. Removing takes them out of the list and deletes their folder.
// The window can be closed while it works: the work goes on, and opening it again shows where it is.
class SfzLibraryDialog : public QDialog {
    Q_OBJECT
public:
    explicit SfzLibraryDialog(rt::audio::Engine* engine, QWidget* parent = nullptr);
    ~SfzLibraryDialog() override;
    bool busy() const { return m_active; }

protected:
    void reject() override;   // closing while it works only hides the window

private:
    void fill();
    void refreshStates();
    void updateSummary();
    void checkWhere(bool (*which)(const rt::audio::SfzCatalogEntry&));
    QList<int> checked() const;
    void chooseFolder();
    void install();
    void remove();
    void next();
    void downloaded();
    void unpacked(bool ok, const QString& error);
    void finish(const QString& message);
    void cancel();
    void setActive(bool active);
    void showDetails();
    QString folderOf(int index) const;
    void addToSounds(int index);

    rt::audio::Engine* m_engine;
    QList<rt::audio::SfzCatalogEntry> m_catalogue;
    QString m_catalogueError;
    QList<QTreeWidgetItem*> m_items;   // one per catalogue entry
    QTreeWidget* m_tree = nullptr;
    QLabel* m_folder = nullptr;
    QLabel* m_details = nullptr;
    QLabel* m_summary = nullptr;
    QLabel* m_state = nullptr;
    QProgressBar* m_bar = nullptr;
    QPushButton* m_change = nullptr;
    QPushButton* m_light = nullptr;
    QPushButton* m_all = nullptr;
    QPushButton* m_none = nullptr;
    QPushButton* m_install = nullptr;
    QPushButton* m_remove = nullptr;
    QPushButton* m_cancel = nullptr;
    bool m_filling = false;

    // The work: the instruments to install, one at a time (downloaded, then unpacked in a thread).
    QNetworkAccessManager* m_net = nullptr;
    QNetworkReply* m_reply = nullptr;
    QFile* m_zip = nullptr;
    QThread* m_unpacker = nullptr;
    std::atomic<bool> m_stop{false};
    std::atomic<qint64> m_unpackedBytes{0};
    QTimer m_poll;
    QList<int> m_todo;
    int m_current = -1;
    QString m_library;
    bool m_active = false;
    bool m_writeFailed = false;
    qint64 m_received = 0;
    qint64 m_doneBytes = 0, m_totalBytes = 0;   // installed sizes: of those done, of all to do
    int m_installed = 0;
    QStringList m_errors;
};
