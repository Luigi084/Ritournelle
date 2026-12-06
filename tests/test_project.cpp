// SPDX-License-Identifier: GPL-3.0-or-later
// Projects with the whole engine (needs miniaudio's silent "null" output: RITOURNELLE_DUMMY_AUDIO, and the two
// sound banks): an 80s sound, levels, sound controls, a loop with blocks and a recording, written as JSON,
// read back by another engine (as after a restart) and found identical.
#include <QCoreApplication>
#include <QDir>
#include <QElapsedTimer>
#include <QFile>
#include <QJsonArray>
#include <QJsonDocument>
#include <QStandardPaths>
#include <QTemporaryDir>
#include <QThread>
#include <cstdio>

#include "audio/Engine.h"

using namespace rt::audio;

static int g_failures = 0;
static int g_checks = 0;
#define CHECK(cond)                                                                    \
    do {                                                                               \
        ++g_checks;                                                                    \
        if (!(cond)) {                                                                 \
            ++g_failures;                                                              \
            std::printf("FAIL %s:%d: %s\n", __FILE__, __LINE__, #cond);                \
        }                                                                              \
    } while (0)

static void wait(int ms) {
    QElapsedTimer t;
    t.start();
    while (t.elapsed() < ms) {
        QCoreApplication::processEvents(QEventLoop::AllEvents, 10);
        QThread::msleep(5);
    }
}

static bool ready(Engine& e) {
    QElapsedTimer t;
    t.start();
    while (e.state() != Engine::State::Ready && t.elapsed() < 10000) wait(20);
    return e.state() == Engine::State::Ready;
}

int main(int argc, char** argv) {
    QCoreApplication app(argc, argv);
    QStandardPaths::setTestModeEnabled(true);   // settings of the test, not the user's
    if (argc < 3 || !QFile::exists(QString::fromLocal8Bit(argv[1])) || !QFile::exists(QString::fromLocal8Bit(argv[2]))) {
        std::printf("SKIP: the two sound banks are needed\n");
        return 0;
    }
    QTemporaryDir dir;
    QFile::copy(QString::fromLocal8Bit(argv[1]), dir.filePath(QStringLiteral("GeneralUser-GS.sf2")));
    QFile::copy(QString::fromLocal8Bit(argv[2]), dir.filePath(QStringLiteral("Ritournelle-80s.sf2")));
    qputenv("RITOURNELLE_SOUNDS", QFile::encodeName(dir.path()));

    QJsonObject saved;
    {
        Engine e;
        e.start();
        if (!ready(e)) {
            std::printf("SKIP: no sound output (build with RITOURNELLE_DUMMY_AUDIO)\n");
            return 0;
        }
        CHECK(e.bankPaths().size() == 2);
        int s80 = -1;
        for (int i = 0; i < static_cast<int>(e.sounds().size()); ++i)
            if (e.sounds()[i].name == "Juno Pad") s80 = i;
        CHECK(s80 >= 0);
        e.selectSound(s80);
        e.setLevel(Engine::KeysVolume, 70);
        e.setLevel(Engine::KeysPan, 40);
        e.setSoundControl(Synth::Brightness, 30);
        e.setSoundControl(Synth::WahDepth, 50);
        e.startTake();
        // A free loop of about 0.5 s, then two more blocks of it.
        e.loopRecord();
        e.keyNote(60, 100);
        wait(200);
        e.keyNote(60, 0);
        wait(300);
        e.loopRecord();
        wait(100);
        CHECK(e.looper().state() == Looper::State::Playing);
        CHECK(e.looper().layers().size() == 1);
        CHECK(e.loopDuplicate(0, 0, 2) == 2);
        CHECK(e.loopMoveClip(0, 2, 4) == 2);
        e.loopSetMix(0, 90, 20);
        wait(300);
        e.stopTake();
        CHECK(!e.lastTake().empty());
        saved = e.projectData();
        CHECK(e.looper().layers()[0].volume == 90);
        CHECK(e.looper().layers()[0].sound.sfont == Sound::kSynth80Bank);
    }
    // Through text, as in the file.
    const QByteArray text = QJsonDocument(saved).toJson(QJsonDocument::Compact);
    std::printf("project: %lld bytes\n", static_cast<long long>(text.size()));
    const QJsonObject read = QJsonDocument::fromJson(text).object();
    {
        Engine e;
        QString error;
        CHECK(e.loadProject(read, error));          // before the sounds: waits for them
        CHECK(e.projectPending());
        e.start();
        CHECK(ready(e));
        CHECK(!e.projectPending());
        CHECK(e.currentSound() >= 0 && e.sounds()[e.currentSound()].name == "Juno Pad");
        CHECK(e.level(Engine::KeysVolume) == 70 && e.level(Engine::KeysPan) == 40);
        CHECK(e.soundControl(Synth::Brightness) == 30 && e.soundControl(Synth::WahDepth) == 50);
        CHECK(e.looper().state() == Looper::State::Stopped);
        CHECK(e.looper().layers().size() == 1);
        if (!e.looper().layers().empty()) {
            const LoopLayer& l = e.looper().layers()[0];
            CHECK(l.clips == std::vector<int>({0, 1, 4}));
            CHECK(l.volume == 90 && l.pan == 20);
            CHECK(l.sound.name == "Juno Pad");
        }
        CHECK(!e.lastTake().empty());
        // Saved again: the same project.
        QJsonObject again = e.projectData();
        CHECK(again == saved);
        if (again != saved) std::printf("%s\n---\n%s\n", text.constData(), QJsonDocument(again).toJson(QJsonDocument::Compact).constData());
        // Not a project.
        QJsonObject other;
        other.insert(QStringLiteral("app"), QStringLiteral("Something"));
        CHECK(!e.loadProject(other, error));
        // A new project: loop and recording gone, controls back.
        e.newProject();
        CHECK(e.looper().layers().empty() && e.lastTake().empty());
        CHECK(e.soundControl(Synth::Brightness) == 64);
    }
    std::printf("%d checks, %d failures\n", g_checks, g_failures);
    return g_failures == 0 ? 0 : 1;
}
