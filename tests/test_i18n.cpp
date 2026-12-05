// SPDX-License-Identifier: GPL-3.0-or-later
// Languages and translations: the system's language is found, every embedded .ts file is read, and a
// translation installed in the application really changes tr().
#include <QBuffer>
#include <QCoreApplication>
#include <QtTest>

#include "core/Languages.h"
#include "core/TsTranslator.h"

using namespace rt::core;

class TestI18n : public QObject {
    Q_OBJECT
private slots:
    void bestLanguageOfTheSystem();
    void everyLanguageLoads();
    void translatorReadsTs();
    void installedTranslatorIsUsed();
};

void TestI18n::bestLanguageOfTheSystem() {
    QCOMPARE(bestLanguage({QStringLiteral("fr-FR")}), QStringLiteral("fr"));
    QCOMPARE(bestLanguage({QStringLiteral("fr_CA"), QStringLiteral("en-US")}), QStringLiteral("fr"));
    QCOMPARE(bestLanguage({QStringLiteral("pt-PT")}), QStringLiteral("pt_BR"));
    QCOMPARE(bestLanguage({QStringLiteral("pt-BR")}), QStringLiteral("pt_BR"));
    QCOMPARE(bestLanguage({QStringLiteral("zh-Hans-CN")}), QStringLiteral("zh_CN"));
    QCOMPARE(bestLanguage({QStringLiteral("zh-CN")}), QStringLiteral("zh_CN"));
    // Traditional Chinese is not translated yet: next preference, else English.
    QCOMPARE(bestLanguage({QStringLiteral("zh-Hant-TW"), QStringLiteral("ja-JP")}), QStringLiteral("ja"));
    QCOMPARE(bestLanguage({QStringLiteral("zh-TW")}), QStringLiteral("en"));
    QCOMPARE(bestLanguage({QStringLiteral("nl-NL"), QStringLiteral("de-DE")}), QStringLiteral("de"));
    QCOMPARE(bestLanguage({QStringLiteral("ru")}), QStringLiteral("ru"));
    QCOMPARE(bestLanguage({}), QStringLiteral("en"));
    QCOMPARE(resolveLanguage(QStringLiteral("it")), QStringLiteral("it"));
    QVERIFY(!resolveLanguage(QStringLiteral("xx")).isEmpty());
    QVERIFY(translationResource(QStringLiteral("en")).isEmpty());
}

void TestI18n::everyLanguageLoads() {
    int count = -1;
    for (const Language& l : languages()) {
        const QString res = translationResource(l.code);
        if (res.isEmpty()) continue;
        TsTranslator t;
        QString err;
        QVERIFY2(t.loadTs(res, &err), qPrintable(l.code + QStringLiteral(": ") + err));
        QVERIFY2(!t.isEmpty(), qPrintable(l.code));
        QCOMPARE(t.tsLanguage(), l.code);
        // Same number of finished messages in every language shipped (all complete for now).
        if (count < 0) count = t.count();
        QVERIFY2(t.count() == count, qPrintable(QStringLiteral("%1: %2 messages, %3 expected").arg(l.code).arg(t.count()).arg(count)));
    }
    QVERIFY(count > 50);
}

void TestI18n::translatorReadsTs() {
    const QByteArray ts = R"(<?xml version="1.0" encoding="utf-8"?>
<!DOCTYPE TS>
<TS version="2.1" language="fr" sourcelanguage="en">
<context>
    <name>Ctx</name>
    <message>
        <location filename="x.cpp" line="1"/>
        <source>Hello &amp; welcome</source>
        <translation>Bonjour &amp; bienvenue</translation>
    </message>
    <message>
        <source>Two
lines</source>
        <translation>Deux
lignes</translation>
    </message>
    <message>
        <source>Not yet</source>
        <translation type="unfinished">Pas encore</translation>
    </message>
    <message>
        <source>Gone</source>
        <translation type="vanished">Parti</translation>
    </message>
    <message>
        <source>Open</source>
        <comment>menu</comment>
        <translation>Ouvrir</translation>
    </message>
    <message numerus="yes">
        <source>%n file(s)</source>
        <translation><numerusform>%n fichier</numerusform><numerusform>%n fichiers</numerusform></translation>
    </message>
</context>
</TS>
)";
    QBuffer buf;
    buf.setData(ts);
    QVERIFY(buf.open(QIODevice::ReadOnly));
    TsTranslator t;
    QVERIFY(t.loadTs(&buf));
    QCOMPARE(t.tsLanguage(), QStringLiteral("fr"));
    QCOMPARE(t.translate("Ctx", "Hello & welcome"), QStringLiteral("Bonjour & bienvenue"));
    QCOMPARE(t.translate("Ctx", "Two\nlines"), QStringLiteral("Deux\nlignes"));
    QVERIFY(t.translate("Ctx", "Not yet").isEmpty());
    QVERIFY(t.translate("Ctx", "Gone").isEmpty());
    QCOMPARE(t.translate("Ctx", "Open", "menu"), QStringLiteral("Ouvrir"));
    QVERIFY(t.translate("Ctx", "Open").isEmpty());
    QCOMPARE(t.translate("Ctx", "%n file(s)"), QStringLiteral("%n fichier"));
    QVERIFY(t.translate("Other", "Hello & welcome").isEmpty());
    QCOMPARE(t.count(), 4);

    QBuffer bad;
    bad.setData("<TS><context><name>x</name><message>");
    QVERIFY(bad.open(QIODevice::ReadOnly));
    TsTranslator t2;
    QString err;
    QVERIFY(!t2.loadTs(&bad, &err));
    QVERIFY(!err.isEmpty());
}

void TestI18n::installedTranslatorIsUsed() {
    TsTranslator t;
    QVERIFY(t.loadTs(translationResource(QStringLiteral("fr"))));
    QVERIFY(QCoreApplication::installTranslator(&t));
    QCOMPARE(QCoreApplication::translate("MainWindow", "Reconnect"), QStringLiteral("Reconnecter"));
    QCOMPARE(QCoreApplication::translate("Updater", "Could not write %1: %2").arg(QStringLiteral("a"), QStringLiteral("b")),
             QStringLiteral("Impossible d'écrire a : b"));
    QVERIFY(QCoreApplication::removeTranslator(&t));
    QCOMPARE(QCoreApplication::translate("MainWindow", "Reconnect"), QStringLiteral("Reconnect"));
}

QTEST_GUILESS_MAIN(TestI18n)
#include "test_i18n.moc"
