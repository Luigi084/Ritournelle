// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include <QHash>
#include <QString>
#include <QTranslator>

class QIODevice;

namespace rt::core {

// Translator that reads Qt Linguist .ts files directly (the files translators edit, in Weblate or in
// Qt Linguist), so that no compilation step (lrelease, .qm files) is needed on any platform.
// Finished translations only: "unfinished", "obsolete" and "vanished" ones are ignored and the English
// source text is shown instead.
class TsTranslator : public QTranslator {
public:
    bool loadTs(QIODevice* device, QString* error = nullptr);
    bool loadTs(const QString& fileName, QString* error = nullptr);

    QString translate(const char* context, const char* sourceText, const char* disambiguation = nullptr,
                      int n = -1) const override;
    bool isEmpty() const override { return m_map.isEmpty(); }
    // Language attribute of the .ts file (QTranslator::language() is not virtual: it only knows .qm files).
    QString tsLanguage() const { return m_language; }
    int count() const { return static_cast<int>(m_map.size()); }

    // The key of a message: context, source text and disambiguation (exposed for the tests).
    static QString key(const QString& context, const QString& source, const QString& disambiguation);

private:
    QHash<QString, QString> m_map;
    QString m_language;
};

} // namespace rt::core
