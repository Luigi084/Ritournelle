// SPDX-License-Identifier: GPL-3.0-or-later
#include "ScoreFiles.h"

#include <QCryptographicHash>
#include <QDir>
#include <QDirIterator>
#include <QFile>
#include <QFileInfo>
#include <QJsonDocument>
#include <QJsonObject>
#include <QSaveFile>
#include <QStandardPaths>
#include <QXmlStreamReader>
#include <algorithm>
#include <cmath>
#include <map>

#include <zlib.h>

namespace rt::score {
namespace {

QString readAll(const QString& path, QByteArray& data) {
    QFile f(path);
    if (!f.open(QIODevice::ReadOnly)) return f.errorString();
    data = f.readAll();
    return QString();
}

uint32_t le(const QByteArray& b, qsizetype at, int n) {
    uint32_t v = 0;
    for (int i = n - 1; i >= 0; --i) v = v << 8 | static_cast<uint8_t>(b[at + i]);
    return v;
}

// One file of a zip: stored or deflated.
bool unzipEntry(const QByteArray& zip, uint32_t localOffset, uint32_t method, uint32_t compressed, uint32_t size, QByteArray& out) {
    if (localOffset + 30 > static_cast<uint64_t>(zip.size()) || le(zip, localOffset, 4) != 0x04034b50) return false;
    const uint64_t data = localOffset + 30 + le(zip, localOffset + 26, 2) + le(zip, localOffset + 28, 2);
    if (data + compressed > static_cast<uint64_t>(zip.size())) return false;
    if (method == 0) {
        out = zip.mid(static_cast<qsizetype>(data), static_cast<qsizetype>(compressed));
        return true;
    }
    if (method != 8 || size > 64u * 1024 * 1024) return false;
    out.resize(static_cast<qsizetype>(size));
    z_stream zs{};
    if (inflateInit2(&zs, -MAX_WBITS) != Z_OK) return false;
    zs.next_in = reinterpret_cast<Bytef*>(const_cast<char*>(zip.constData() + data));
    zs.avail_in = compressed;
    zs.next_out = reinterpret_cast<Bytef*>(out.data());
    zs.avail_out = size;
    const int r = inflate(&zs, Z_FINISH);
    inflateEnd(&zs);
    return r == Z_STREAM_END && zs.total_out == size;
}

double numberIn(QXmlStreamReader& x) { return x.readElementText().trimmed().toDouble(); }

// library.json: what is known of each user's piece, by its path inside the user's folder.
QString indexFile() { return QDir(ScoreFiles::userFolder()).filePath(QStringLiteral("library.json")); }

QJsonObject readIndex() {
    QFile f(indexFile());
    if (!f.open(QIODevice::ReadOnly)) return {};
    return QJsonDocument::fromJson(f.readAll()).object();
}

bool writeIndex(const QJsonObject& o) {
    QDir().mkpath(ScoreFiles::userFolder());
    QSaveFile f(indexFile());
    if (!f.open(QIODevice::WriteOnly)) return false;
    f.write(QJsonDocument(o).toJson(QJsonDocument::Compact));   // compact: thousands of pieces
    return f.commit();
}

QString sha1Of(const QByteArray& data) { return QString::fromLatin1(QCryptographicHash::hash(data, QCryptographicHash::Sha1).toHex()); }

// Lower case, without accents, every other sign a space, single spaces, a space at both ends: " hard rock ".
QString plainWords(const QString& name) {
    const QString d = name.normalized(QString::NormalizationForm_D);
    QString out = QStringLiteral(" ");
    for (const QChar c : d) {
        if (c.category() == QChar::Mark_NonSpacing) continue;
        if (c.isLetterOrNumber()) out += c.toLower();
        else if (!out.endsWith(QLatin1Char(' '))) out += QLatin1Char(' ');
    }
    if (!out.endsWith(QLatin1Char(' '))) out += QLatin1Char(' ');
    return out;
}

QString relative(const QString& path) { return QDir(ScoreFiles::userFolder()).relativeFilePath(QFileInfo(path).absoluteFilePath()); }

QJsonObject entryJson(const ScoreFiles::Entry& e) {
    QJsonObject j;
    j.insert(QStringLiteral("title"), e.title);
    if (!e.composer.isEmpty()) j.insert(QStringLiteral("composer"), e.composer);
    if (!e.genre.isEmpty()) j.insert(QStringLiteral("genre"), e.genre);
    if (!e.source.isEmpty()) j.insert(QStringLiteral("source"), e.source);
    if (!e.licence.isEmpty()) j.insert(QStringLiteral("licence"), e.licence);
    if (!e.url.isEmpty()) j.insert(QStringLiteral("url"), e.url);
    if (e.level) j.insert(QStringLiteral("level"), e.level);
    if (!e.sha1.isEmpty()) j.insert(QStringLiteral("sha1"), e.sha1);
    return j;
}

ScoreFiles::Entry entryFrom(const QJsonObject& j, const QString& path) {
    ScoreFiles::Entry e;
    e.path = path;
    e.title = j.value(QStringLiteral("title")).toString();
    e.composer = j.value(QStringLiteral("composer")).toString();
    e.genre = j.value(QStringLiteral("genre")).toString();
    e.source = j.value(QStringLiteral("source")).toString();
    e.licence = j.value(QStringLiteral("licence")).toString();
    e.url = j.value(QStringLiteral("url")).toString();
    e.level = j.value(QStringLiteral("level")).toInt();
    e.sha1 = j.value(QStringLiteral("sha1")).toString();
    return e;
}

} // namespace

QStringList ScoreFiles::genreKeys() {
    return {QStringLiteral("Pop"),       QStringLiteral("Rock"),     QStringLiteral("Electro"),  QStringLiteral("Hip-hop"),
            QStringLiteral("Jazz"),      QStringLiteral("Blues"),    QStringLiteral("Soul"),     QStringLiteral("Film"),
            QStringLiteral("Video games"), QStringLiteral("Classical"), QStringLiteral("Baroque"), QStringLiteral("Romantic"),
            QStringLiteral("Folk"),      QStringLiteral("Christmas"), QStringLiteral("Hymn"),    QStringLiteral("Other")};
}

ScoreFiles::Entry ScoreFiles::info(const QString& path) {
    const QJsonObject idx = readIndex();
    return entryFrom(idx.value(relative(path)).toObject(), path);
}

bool ScoreFiles::setInfo(const QString& path, const Entry& e) {
    QJsonObject idx = readIndex();
    idx.insert(relative(path), entryJson(e));
    return writeIndex(idx);
}

bool ScoreFiles::hasSource(const QString& url) {
    const QJsonObject idx = readIndex();
    for (auto it = idx.begin(); it != idx.end(); ++it)
        if (it.value().toObject().value(QStringLiteral("url")).toString() == url && QFileInfo::exists(QDir(userFolder()).filePath(it.key())))
            return true;
    return false;
}

bool ScoreFiles::store(const QByteArray& data, const QString& sub, const QString& name, const Entry& info, QString& storedPath,
                       QString& error) {
    const QString folder = QDir(userFolder()).filePath(sub);
    if (!QDir().mkpath(folder)) {
        error = QStringLiteral("cannot create %1").arg(QDir::toNativeSeparators(folder));
        return false;
    }
    // Letters, digits, spaces, - and _ only in the name.
    QString clean;
    for (const QChar c : name) clean += (c.isLetterOrNumber() || c == QLatin1Char('-') || c == QLatin1Char('_') || c == QLatin1Char('.') || c == QLatin1Char(' ')) ? c : QLatin1Char('_');
    const QString target = QDir(folder).filePath(clean);
    QSaveFile f(target);
    if (!f.open(QIODevice::WriteOnly)) {
        error = f.errorString();
        return false;
    }
    f.write(data);
    if (!f.commit()) {
        error = f.errorString();
        return false;
    }
    storedPath = target;
    Entry e = info;
    e.path = target;
    e.sha1 = sha1Of(data);
    return setInfo(target, e);
}

QStringList ScoreFiles::extensions() {
    return {QStringLiteral("mid"), QStringLiteral("midi"), QStringLiteral("kar"), QStringLiteral("musicxml"), QStringLiteral("xml"), QStringLiteral("mxl"),
            QStringLiteral("rsc")};
}

QString ScoreFiles::fileFilter() {
    QStringList p;
    for (const QString& e : extensions()) p << QStringLiteral("*.") + e;
    return p.join(QLatin1Char(' '));
}

QString ScoreFiles::userFolder() {
    const QString base = QStandardPaths::writableLocation(QStandardPaths::AppDataLocation);
    return QDir(base).filePath(QStringLiteral("scores"));
}

QList<ScoreFiles::Entry> ScoreFiles::library() {
    QList<Entry> shipped, mine;
    const auto add = [](QList<Entry>& list, const QString& path, bool builtIn) {
        Score s;
        QString error;
        if (!load(path, s, error)) return;
        Entry e;
        e.path = path;
        e.title = QString::fromStdString(s.title);
        e.composer = QString::fromStdString(s.composer);
        e.level = s.level ? s.level : estimateLevel(s);
        e.genre = QString::fromStdString(s.genre);
        e.builtIn = builtIn;
        list.push_back(e);
    };
    QDirIterator it(QStringLiteral(":/scores"), {QStringLiteral("*.rsc")}, QDir::Files);
    while (it.hasNext()) add(shipped, it.next(), true);
    // The user's pieces: what library.json knows, without reading the files again; the others read once and
    // added to it.
    QStringList patterns;
    for (const QString& e : extensions()) patterns << QStringLiteral("*.") + e;
    QJsonObject idx = readIndex();
    bool changed = false;
    QDirIterator files(userFolder(), patterns, QDir::Files, QDirIterator::Subdirectories);
    while (files.hasNext()) {
        const QString path = files.next();
        const QString key = relative(path);
        if (idx.contains(key)) {
            Entry e = entryFrom(idx.value(key).toObject(), path);
            if (!e.title.isEmpty()) {
                mine.push_back(e);
                continue;
            }
        }
        const qsizetype before = mine.size();
        add(mine, path, false);
        if (mine.size() > before) {
            idx.insert(key, entryJson(mine.back()));
            changed = true;
        }
    }
    if (changed) writeIndex(idx);
    const auto byTitle = [](const Entry& a, const Entry& b) {
        if (a.level != b.level) return a.level < b.level;
        return QString::localeAwareCompare(a.title, b.title) < 0;
    };
    std::sort(shipped.begin(), shipped.end(), byTitle);
    std::sort(mine.begin(), mine.end(), [](const Entry& a, const Entry& b) { return QString::localeAwareCompare(a.title, b.title) < 0; });
    return shipped + mine;
}

bool ScoreFiles::load(const QString& path, Score& out, QString& error) {
    QByteArray data;
    error = readAll(path, data);
    if (!error.isEmpty()) return false;
    const QString ext = QFileInfo(path).suffix().toLower();
    const QString base = QFileInfo(path).completeBaseName();
    if (ext == QLatin1String("rsc")) {
        std::string e;
        if (!parseText(data.toStdString(), out, e)) {
            error = QString::fromStdString(e);
            return false;
        }
    } else if (ext == QLatin1String("mid") || ext == QLatin1String("midi") || ext == QLatin1String("kar")) {   // .kar: karaoke MIDI
        audio::MidiFileData midi;
        std::string e;
        if (!audio::MidiFile::parse(std::vector<uint8_t>(data.begin(), data.end()), midi, e)) {
            error = QString::fromStdString(e);
            return false;
        }
        out = fromMidi(midi, base.toStdString());
        // A track named in the file may give a better title than the file's name: kept as it is.
    } else if (ext == QLatin1String("mxl")) {
        QByteArray xml;
        if (!unzipMusicXml(data, xml, error) || !parseMusicXml(xml, out, error)) return false;
    } else if (ext == QLatin1String("musicxml") || ext == QLatin1String("xml")) {
        if (!parseMusicXml(data, out, error)) return false;
    } else {
        error = QStringLiteral("unknown kind of file");
        return false;
    }
    if (out.notes.empty()) {
        error = QStringLiteral("no note to play");
        return false;
    }
    if (out.title.empty()) out.title = base.toStdString();
    return true;
}

bool ScoreFiles::import(const QString& source, QString& storedPath, QString& error, const QString& genre) {
    Score s;
    if (!load(source, s, error)) return false;
    const QString folder = userFolder();
    if (!QDir().mkpath(folder)) {
        error = QStringLiteral("cannot create %1").arg(QDir::toNativeSeparators(folder));
        return false;
    }
    const QFileInfo fi(source);
    QString target = QDir(folder).filePath(fi.fileName());
    for (int n = 2; QFileInfo::exists(target); ++n)
        target = QDir(folder).filePath(QStringLiteral("%1 (%2).%3").arg(fi.completeBaseName()).arg(n).arg(fi.suffix()));
    if (!QFile::copy(source, target)) {
        error = QStringLiteral("cannot copy the file into %1").arg(QDir::toNativeSeparators(folder));
        return false;
    }
    QFile::setPermissions(target, QFile::ReadOwner | QFile::WriteOwner | QFile::ReadUser | QFile::WriteUser);
    storedPath = target;
    Entry e;
    e.path = target;
    e.title = QString::fromStdString(s.title);
    e.composer = QString::fromStdString(s.composer);
    e.genre = genre;
    e.level = s.level ? s.level : estimateLevel(s);
    QByteArray data;
    if (readAll(target, data).isEmpty()) e.sha1 = sha1Of(data);
    setInfo(target, e);
    return true;
}

QString ScoreFiles::genreFromFolder(const QString& name) {
    // The most particular first: "christmas rock" is Christmas, "rock n roll classics" Rock. Whole words or
    // phrases, separated by commas, after plainWords() (lower case, no accents).
    static const struct {
        const char* key;
        const char* phrases;
    } table[] = {
        {"Christmas", "christmas,xmas,noel,navidad,natale,weihnachten"},
        {"Hymn", "hymn,hymns,hymne,hymnes,cantique,cantiques,gospel,sacred,religious,church"},
        {"Video games", "video game,video games,videogame,videogames,vgm,jeux video,jeu video,game,games,nintendo,sega"},
        {"Film", "film,films,movie,movies,soundtrack,soundtracks,ost,cinema,tv,bande originale,musique de film,anime,disney"},
        {"Hip-hop", "rap,hip hop,hiphop"},
        {"Electro", "electro,electronic,electronica,techno,house,trance,dance,disco,edm,eurodance,dubstep,synthpop"},
        {"Jazz", "jazz,swing,bossa,ragtime"},
        {"Blues", "blues"},
        {"Soul", "soul,funk,motown,r b,rnb"},
        {"Rock", "rock,metal,punk,grunge,alternative,indie"},
        {"Pop", "pop,variete,varietes,chanson,chansons,top 40,hits"},
        {"Baroque", "baroque,barock,barocco"},
        {"Romantic", "romantic,romantique,romantik"},
        {"Classical", "classical,classic,classics,classique,klassik,classica,clasica,opera"},
        {"Folk", "folk,traditional,traditionnel,trad,country,celtic,comptine,comptines,nursery"},
    };
    const QString words = plainWords(name);
    for (const auto& t : table)
        for (const QString& p : QString::fromLatin1(t.phrases).split(QLatin1Char(',')))
            if (words.contains(QLatin1Char(' ') + p + QLatin1Char(' '))) return QString::fromLatin1(t.key);
    return QString();
}

bool ScoreFiles::looksLikeArtist(const QString& name) {
    const QString words = plainWords(name).trimmed();
    if (words.size() < 2 || !genreFromFolder(name).isEmpty()) return false;
    bool letters = false;
    for (const QChar c : words) letters = letters || c.isLetter();
    if (!letters) return false;
    static const char* generic[] = {"midi", "midis", "mid", "kar", "karaoke", "files", "fichiers", "songs", "music", "musique",
                                    "misc", "various", "divers", "other", "others", "autres", "unsorted", "new", "nouveau",
                                    "downloads", "telechargements", "collection", "archive", "piano", "partitions", "scores"};
    for (const char* g : generic)
        if ((QLatin1Char(' ') + words + QLatin1Char(' ')).contains(QLatin1Char(' ') + QLatin1String(g) + QLatin1Char(' '))) return false;
    return true;
}

ScoreFiles::FolderImport::FolderImport(const QString& root)
    : m_root(QFileInfo(root).absoluteFilePath()), m_index(new QJsonObject(readIndex())) {
    QString name = QFileInfo(m_root).fileName();
    if (name.isEmpty()) name = QStringLiteral("imported");
    QString clean;
    for (const QChar c : name) clean += (c.isLetterOrNumber() || c == QLatin1Char('-') || c == QLatin1Char('_') || c == QLatin1Char(' ')) ? c : QLatin1Char('_');
    m_target = QDir(userFolder()).filePath(clean);
    for (auto it = m_index->begin(); it != m_index->end(); ++it) {
        const QString h = it.value().toObject().value(QStringLiteral("sha1")).toString();
        if (!h.isEmpty() && QFileInfo::exists(QDir(userFolder()).filePath(it.key()))) m_known.insert(h);
    }
    m_sinceWritten.start();
}

ScoreFiles::FolderImport::~FolderImport() {
    finish();
    delete m_index;
}

QStringList ScoreFiles::FolderImport::files() const {
    QStringList patterns, out;
    for (const QString& e : extensions()) patterns << QStringLiteral("*.") + e;
    // The user's own folder is never imported into itself.
    const QString mine = QDir(userFolder()).absolutePath();
    if (m_root == mine || m_root.startsWith(mine + QLatin1Char('/')) || mine.startsWith(m_root + QLatin1Char('/'))) return out;
    QDirIterator it(m_root, patterns, QDir::Files, QDirIterator::Subdirectories);
    while (it.hasNext()) out << it.next();
    std::sort(out.begin(), out.end());
    return out;
}

ScoreFiles::FolderImport::Result ScoreFiles::FolderImport::add(const QString& file, QString& error) {
    QByteArray data;
    error = readAll(file, data);
    if (!error.isEmpty()) return Unreadable;
    const QString hash = sha1Of(data);
    if (m_known.contains(hash)) return AlreadyThere;
    Score s;
    if (!load(file, s, error)) return Unreadable;
    // Genre: the nearest folder named like one; artist: the folder holding the file.
    const QString rel = QDir(m_root).relativeFilePath(QFileInfo(file).absoluteFilePath());
    QStringList folders = rel.split(QLatin1Char('/'));
    folders.removeLast();
    QString genre, artist;
    for (qsizetype i = folders.size() - 1; i >= 0 && genre.isEmpty(); --i) genre = genreFromFolder(folders[i]);
    if (genre.isEmpty()) genre = genreFromFolder(QFileInfo(m_root).fileName());
    if (!folders.isEmpty() && looksLikeArtist(folders.last())) artist = folders.last();
    // Into the user's folder, the tree kept, never over another file.
    const QFileInfo target(QDir(m_target).filePath(rel));
    if (!QDir().mkpath(target.absolutePath())) {
        error = QStringLiteral("cannot create %1").arg(QDir::toNativeSeparators(target.absolutePath()));
        return Unreadable;
    }
    QString path = target.absoluteFilePath();
    for (int n = 2; QFileInfo::exists(path); ++n)
        path = QDir(target.absolutePath()).filePath(QStringLiteral("%1 (%2).%3").arg(target.completeBaseName()).arg(n).arg(target.suffix()));
    QSaveFile f(path);
    if (!f.open(QIODevice::WriteOnly)) {
        error = f.errorString();
        return Unreadable;
    }
    f.write(data);
    if (!f.commit()) {
        error = f.errorString();
        return Unreadable;
    }
    Entry e;
    e.path = path;
    e.title = QString::fromStdString(s.title);
    e.composer = s.composer.empty() ? artist : QString::fromStdString(s.composer);
    e.genre = !s.genre.empty() ? QString::fromStdString(s.genre) : genre;
    e.level = s.level ? s.level : estimateLevel(s);
    e.sha1 = hash;
    m_index->insert(relative(path), entryJson(e));
    m_known.insert(hash);
    // Written every 10 s: a crash loses at most that much, and a big index is not written again and again.
    ++m_unwritten;
    if (m_sinceWritten.elapsed() >= 10000) finish();
    return Imported;
}

void ScoreFiles::FolderImport::finish() {
    if (m_unwritten == 0) return;
    writeIndex(*m_index);
    m_unwritten = 0;
    m_sinceWritten.restart();
}

bool ScoreFiles::remove(const QString& path) {
    if (!QFileInfo(path).absoluteFilePath().startsWith(QDir(userFolder()).absolutePath())) return false;
    QJsonObject idx = readIndex();
    if (idx.contains(relative(path))) {
        idx.remove(relative(path));
        writeIndex(idx);
    }
    return QFile::remove(path);
}

bool ScoreFiles::unzipMusicXml(const QByteArray& zip, QByteArray& xml, QString& error) {
    // The end of the central directory: the last 0x06054b50.
    qsizetype eocd = -1;
    for (qsizetype i = zip.size() - 22; i >= 0 && i >= zip.size() - 22 - 65535; --i)
        if (le(zip, i, 4) == 0x06054b50) {
            eocd = i;
            break;
        }
    if (eocd < 0) {
        error = QStringLiteral("not a compressed MusicXML file (.mxl)");
        return false;
    }
    const uint32_t count = le(zip, eocd + 10, 2);
    uint32_t at = le(zip, eocd + 16, 4);
    struct Item {
        QString name;
        uint32_t method, compressed, size, offset;
    };
    QList<Item> items;
    for (uint32_t i = 0; i < count && at + 46 <= static_cast<uint64_t>(zip.size()) && le(zip, at, 4) == 0x02014b50; ++i) {
        Item it;
        it.method = le(zip, at + 10, 2);
        it.compressed = le(zip, at + 20, 4);
        it.size = le(zip, at + 24, 4);
        const uint32_t nameLen = le(zip, at + 28, 2), extra = le(zip, at + 30, 2), comment = le(zip, at + 32, 2);
        it.offset = le(zip, at + 42, 4);
        it.name = QString::fromUtf8(zip.mid(at + 46, nameLen));
        items.push_back(it);
        at += 46 + nameLen + extra + comment;
    }
    // The score: the one META-INF/container.xml names, else the first .xml / .musicxml outside META-INF.
    QString wanted;
    for (const Item& it : items) {
        if (it.name != QLatin1String("META-INF/container.xml")) continue;
        QByteArray c;
        if (unzipEntry(zip, it.offset, it.method, it.compressed, it.size, c)) {
            QXmlStreamReader x(c);
            while (!x.atEnd()) {
                x.readNext();
                if (x.isStartElement() && x.name() == QLatin1String("rootfile")) {
                    wanted = x.attributes().value(QLatin1String("full-path")).toString();
                    break;
                }
            }
        }
    }
    for (const Item& it : items) {
        const bool match = wanted.isEmpty() ? (!it.name.startsWith(QLatin1String("META-INF/")) &&
                                               (it.name.endsWith(QLatin1String(".xml")) || it.name.endsWith(QLatin1String(".musicxml"))))
                                            : it.name == wanted;
        if (match && unzipEntry(zip, it.offset, it.method, it.compressed, it.size, xml)) return true;
    }
    error = QStringLiteral("no score in the compressed MusicXML file");
    return false;
}

bool ScoreFiles::parseMusicXml(const QByteArray& data, Score& out, QString& error) {
    out = Score();
    QXmlStreamReader x(data);
    if (!x.readNextStartElement()) {
        error = QStringLiteral("not a MusicXML file");
        return false;
    }
    if (x.name() == QLatin1String("score-timewise")) {
        error = QStringLiteral("MusicXML \"timewise\" files are not read (save as \"partwise\")");
        return false;
    }
    if (x.name() != QLatin1String("score-partwise")) {
        error = QStringLiteral("not a MusicXML file");
        return false;
    }
    bool tempoSeen = false, timeSeen = false, keySeen = false;
    int partIndex = -1;
    int partCount = 0;
    struct PartNotes {
        std::vector<Note> notes;
        bool staffTagged = false;
    };
    std::vector<PartNotes> parts;
    QString movement;
    while (x.readNextStartElement()) {
        const auto name = x.name();
        if (name == QLatin1String("work")) {
            while (x.readNextStartElement()) {
                if (x.name() == QLatin1String("work-title")) out.title = x.readElementText().trimmed().toStdString();
                else x.skipCurrentElement();
            }
        } else if (name == QLatin1String("movement-title")) {
            movement = x.readElementText().trimmed();
        } else if (name == QLatin1String("identification")) {
            while (x.readNextStartElement()) {
                if (x.name() == QLatin1String("creator") && x.attributes().value(QLatin1String("type")) == QLatin1String("composer"))
                    out.composer = x.readElementText().trimmed().toStdString();
                else x.skipCurrentElement();
            }
        } else if (name == QLatin1String("part-list")) {
            while (x.readNextStartElement()) {
                if (x.name() == QLatin1String("score-part")) ++partCount;
                x.skipCurrentElement();
            }
        } else if (name == QLatin1String("part")) {
            ++partIndex;
            parts.emplace_back();
            PartNotes& pn = parts.back();
            double divisions = 1;
            double pos = 0;          // in divisions
            double lastStart = 0;
            std::map<int, size_t> tieOpen;   // key -> note index, waiting for its continuation
            while (x.readNextStartElement()) {
                if (x.name() != QLatin1String("measure")) {
                    x.skipCurrentElement();
                    continue;
                }
                while (x.readNextStartElement()) {
                    const auto el = x.name();
                    if (el == QLatin1String("attributes")) {
                        while (x.readNextStartElement()) {
                            const auto a = x.name();
                            if (a == QLatin1String("divisions")) {
                                divisions = std::max(1.0, numberIn(x));
                            } else if (a == QLatin1String("key")) {
                                while (x.readNextStartElement()) {
                                    if (x.name() == QLatin1String("fifths") && !keySeen) {
                                        out.keyFifths = std::clamp(static_cast<int>(numberIn(x)), -7, 7);
                                        keySeen = true;
                                    } else x.skipCurrentElement();
                                }
                            } else if (a == QLatin1String("time")) {
                                int beats = 0, unit = 0;
                                while (x.readNextStartElement()) {
                                    if (x.name() == QLatin1String("beats")) beats = static_cast<int>(numberIn(x));
                                    else if (x.name() == QLatin1String("beat-type")) unit = static_cast<int>(numberIn(x));
                                    else x.skipCurrentElement();
                                }
                                if (!timeSeen && beats > 0) {
                                    out.beatsPerBar = std::clamp(beats, 1, 16);
                                    out.beatUnit = (unit == 2 || unit == 8) ? unit : 4;
                                    timeSeen = true;
                                }
                            } else {
                                x.skipCurrentElement();
                            }
                        }
                    } else if (el == QLatin1String("sound") || el == QLatin1String("direction")) {
                        // <sound tempo="..."> on its own or inside a direction.
                        const auto readSound = [&](QXmlStreamReader& r) {
                            const auto t = r.attributes().value(QLatin1String("tempo"));
                            if (!t.isEmpty() && !tempoSeen) {
                                out.bpm = std::clamp(t.toDouble(), 20.0, 300.0);
                                tempoSeen = true;
                            }
                        };
                        if (el == QLatin1String("sound")) {
                            readSound(x);
                            x.skipCurrentElement();
                        } else {
                            while (x.readNextStartElement()) {
                                if (x.name() == QLatin1String("sound")) readSound(x);
                                x.skipCurrentElement();
                            }
                        }
                    } else if (el == QLatin1String("backup") || el == QLatin1String("forward")) {
                        const bool back = el == QLatin1String("backup");
                        while (x.readNextStartElement()) {
                            if (x.name() == QLatin1String("duration")) pos += (back ? -1 : 1) * numberIn(x);
                            else x.skipCurrentElement();
                        }
                        pos = std::max(0.0, pos);
                    } else if (el == QLatin1String("note")) {
                        bool chord = false, rest = false, grace = false, tieStart = false, tieStop = false;
                        int step = -1, octave = 4, staff = -1;
                        double alter = 0, duration = 0;
                        while (x.readNextStartElement()) {
                            const auto n = x.name();
                            if (n == QLatin1String("chord")) chord = true, x.skipCurrentElement();
                            else if (n == QLatin1String("rest")) rest = true, x.skipCurrentElement();
                            else if (n == QLatin1String("grace") || n == QLatin1String("cue")) grace = true, x.skipCurrentElement();
                            else if (n == QLatin1String("duration")) duration = numberIn(x);
                            else if (n == QLatin1String("staff")) staff = static_cast<int>(numberIn(x)) - 1;
                            else if (n == QLatin1String("tie")) {
                                const auto t = x.attributes().value(QLatin1String("type"));
                                if (t == QLatin1String("start")) tieStart = true;
                                if (t == QLatin1String("stop")) tieStop = true;
                                x.skipCurrentElement();
                            } else if (n == QLatin1String("pitch")) {
                                while (x.readNextStartElement()) {
                                    if (x.name() == QLatin1String("step")) {
                                        const QString s = x.readElementText().trimmed();
                                        static const QString letters = QStringLiteral("CDEFGAB");
                                        step = s.isEmpty() ? -1 : static_cast<int>(letters.indexOf(s.at(0).toUpper()));
                                    } else if (x.name() == QLatin1String("alter")) alter = numberIn(x);
                                    else if (x.name() == QLatin1String("octave")) octave = static_cast<int>(numberIn(x));
                                    else x.skipCurrentElement();
                                }
                            } else {
                                x.skipCurrentElement();
                            }
                        }
                        if (grace) continue;   // ornaments without a length: left out
                        const double start = chord ? lastStart : pos;
                        if (!chord) {
                            lastStart = pos;
                            pos += duration;
                        }
                        if (rest || step < 0) continue;
                        static const int semis[7] = {0, 2, 4, 5, 7, 9, 11};
                        const int key = (octave + 1) * 12 + semis[step] + static_cast<int>(std::lround(alter));
                        if (key < 0 || key > 127) continue;
                        const double startBeat = start / divisions, lenBeat = duration / divisions;
                        if (tieStop) {
                            auto it = tieOpen.find(key);
                            if (it != tieOpen.end()) {
                                Note& prev = pn.notes[it->second];
                                if (std::fabs(prev.start + prev.length - startBeat) < 1e-3) {
                                    prev.length += lenBeat;
                                    if (!tieStart) tieOpen.erase(it);
                                    continue;
                                }
                            }
                        }
                        Note note;
                        note.start = startBeat;
                        note.length = std::max(0.0625, lenBeat);
                        note.key = key;
                        note.velocity = 80;
                        if (staff >= 0) {
                            note.staff = std::min(staff, 1);
                            pn.staffTagged = true;
                        } else {
                            note.staff = -1;   // decided below
                        }
                        pn.notes.push_back(note);
                        if (tieStart) tieOpen[key] = pn.notes.size() - 1;
                    } else {
                        x.skipCurrentElement();
                    }
                }
            }
        } else {
            x.skipCurrentElement();
        }
    }
    if (x.hasError()) {
        error = QStringLiteral("MusicXML not readable: %1").arg(x.errorString());
        return false;
    }
    // Staves: as the file says; else the second of two parts is the left hand; else by pitch.
    for (size_t p = 0; p < parts.size(); ++p) {
        for (Note n : parts[p].notes) {
            if (n.staff < 0) {
                if (parts.size() == 2) n.staff = static_cast<int>(p);
                else n.staff = n.key < 60 ? 1 : 0;
            }
            out.notes.push_back(n);
        }
    }
    if (out.title.empty()) out.title = movement.toStdString();
    out.sort();
    Q_UNUSED(partCount);
    return true;
}

} // namespace rt::score
