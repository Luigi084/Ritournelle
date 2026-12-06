// SPDX-License-Identifier: GPL-3.0-or-later
#include "Mutopia.h"

#include <QRegularExpression>
#include <QSet>
#include <QXmlStreamReader>

namespace rt::score::mutopia {

QList<QUrl> listPages() {
    return {QUrl(QStringLiteral("https://www.mutopiaproject.org/cgibin/make-table.cgi?Instrument=Piano")),
            QUrl(QStringLiteral("https://www.mutopiaproject.org/cgibin/make-table.cgi?Instrument=Harpsichord"))};
}

QList<QUrl> midiLinks(const QByteArray& html, const QUrl& page) {
    QList<QUrl> out;
    QSet<QString> seen;
    // href="..." or href='...' ending in .mid, wherever it is in the page.
    static const QRegularExpression re(QStringLiteral(R"(href\s*=\s*["']([^"']+?\.mid)["'])"), QRegularExpression::CaseInsensitiveOption);
    auto it = re.globalMatch(QString::fromUtf8(html));
    while (it.hasNext()) {
        const QUrl u = page.resolved(QUrl(it.next().captured(1).trimmed()));
        if (!u.isValid() || !u.path().contains(QLatin1String("/ftp/"))) continue;
        if (u.scheme() != QLatin1String("https") && u.scheme() != QLatin1String("http")) continue;
        const QString key = u.toString();
        if (seen.contains(key)) continue;
        seen.insert(key);
        out.push_back(u);
    }
    return out;
}

QUrl rdfFor(const QUrl& midi) {
    QString s = midi.toString();
    s.chop(4);   // ".mid"
    return QUrl(s + QStringLiteral(".rdf"));
}

bool parseRdf(const QByteArray& rdf, Piece& out) {
    out = Piece();
    QXmlStreamReader x(rdf);
    while (!x.atEnd()) {
        x.readNext();
        if (!x.isStartElement()) continue;
        const QString name = x.name().toString();
        if (name == QLatin1String("title")) out.title = x.readElementText().simplified();
        else if (name == QLatin1String("composer")) out.composer = x.readElementText().simplified();
        else if (name == QLatin1String("style")) out.style = x.readElementText().simplified();
        else if (name == QLatin1String("licence") || name == QLatin1String("license")) out.licence = x.readElementText().simplified();
        else if (name == QLatin1String("for")) out.instrument = x.readElementText().simplified();
        else if (name == QLatin1String("id")) out.id = x.readElementText().simplified();
    }
    return !x.hasError() && !out.title.isEmpty();
}

QString composerName(const QString& code) {
    // A name, then the initials in capitals (and lower-case particles such as "v" for "van").
    static const QRegularExpression re(QStringLiteral(R"(^([A-Z][a-z'\-]+(?:[A-Z][a-z'\-]+)*?)([A-Z][a-zA-Z]{0,3})$)"));
    const auto m = re.match(code);
    if (!m.hasMatch() || code == QLatin1String("Traditional") || code == QLatin1String("Anonymous")) return code;
    const QString last = m.captured(1);
    QStringList initials;
    for (const QChar c : m.captured(2)) initials << QString(c) + QLatin1Char('.');
    return initials.join(QLatin1Char(' ')) + QLatin1Char(' ') + last;
}

QString genreFor(const QString& style) {
    const QString s = style.toLower();
    if (s.contains(QLatin1String("baroque"))) return QStringLiteral("Baroque");
    if (s.contains(QLatin1String("romantic"))) return QStringLiteral("Romantic");
    if (s.contains(QLatin1String("classical")) || s.contains(QLatin1String("renaissance")) || s.contains(QLatin1String("modern")) ||
        s.contains(QLatin1String("medieval")) || s.contains(QLatin1String("technique")))
        return QStringLiteral("Classical");
    if (s.contains(QLatin1String("jazz")) || s.contains(QLatin1String("rag"))) return QStringLiteral("Jazz");
    if (s.contains(QLatin1String("hymn")) || s.contains(QLatin1String("gospel")) || s.contains(QLatin1String("sacred"))) return QStringLiteral("Hymn");
    if (s.contains(QLatin1String("folk")) || s.contains(QLatin1String("song"))) return QStringLiteral("Folk");
    if (s.contains(QLatin1String("christmas")) || s.contains(QLatin1String("carol"))) return QStringLiteral("Christmas");
    if (s.contains(QLatin1String("popular")) || s.contains(QLatin1String("dance")) || s.contains(QLatin1String("march")))
        return QStringLiteral("Pop");
    return QStringLiteral("Classical");
}

} // namespace rt::score::mutopia
