// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include <QDialog>
#include <QList>
#include <QUrl>

class QLabel;
class QNetworkAccessManager;
class QNetworkReply;
class QProgressBar;
class QPushButton;

// Free libraries of pieces, received whole into the user's pieces: for now the Mutopia Project (public domain
// and Creative Commons, mostly classical keyboard music), sorted by genre and guessed level. Only what is
// not there yet is received, so it can be run again for the new pieces; it can be stopped at any time.
class FreeLibraryDialog : public QDialog {
    Q_OBJECT
public:
    explicit FreeLibraryDialog(QWidget* parent = nullptr);
    int received() const { return m_received; }

private:
    void start();
    void stop(const QString& message);
    void listNext();
    void fetchNext();
    void pieceDone();
    QNetworkReply* get(const QUrl& url);

    QNetworkAccessManager* m_net = nullptr;
    QLabel* m_text = nullptr;
    QLabel* m_state = nullptr;
    QProgressBar* m_bar = nullptr;
    QPushButton* m_go = nullptr;
    QPushButton* m_close = nullptr;
    QList<QUrl> m_pages;
    QList<QUrl> m_todo;
    int m_total = 0, m_done = 0, m_received = 0, m_failed = 0, m_running = 0;
    bool m_active = false;
};
