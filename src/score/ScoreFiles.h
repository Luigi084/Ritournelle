// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include <QByteArray>
#include <QList>
#include <QString>
#include <QStringList>

#include "score/Score.h"

namespace rt::score {

// The pieces Ritournelle knows: those it ships (public domain, Qt resource :/scores) and those the user
// imported (copied into Ritournelle's own data folder, which updates leave alone). Files read: MIDI (.mid,
// .midi), MusicXML (.musicxml, .xml, and .mxl, its compressed form) and Ritournelle's text (.rsc).
class ScoreFiles {
public:
    struct Entry {
        QString path;          // ":/scores/..." or a file of userFolder()
        QString title;
        QString composer;
        int level = 0;
        bool builtIn = false;
    };

    static QStringList extensions();                  // "mid", "midi", "musicxml", "xml", "mxl", "rsc"
    static QString fileFilter();                      // "*.mid *.midi ..."
    static QString userFolder();
    static QList<Entry> library();                    // the shipped pieces, then the user's, by title

    static bool load(const QString& path, Score& out, QString& error);
    // Copies a file into the user's folder after checking it can be read. storedPath: the copy.
    static bool import(const QString& source, QString& storedPath, QString& error);
    static bool remove(const QString& path);          // only the user's

    // MusicXML (score-partwise), and the .mxl zip around it.
    static bool parseMusicXml(const QByteArray& xml, Score& out, QString& error);
    static bool unzipMusicXml(const QByteArray& zip, QByteArray& xml, QString& error);
};

} // namespace rt::score
