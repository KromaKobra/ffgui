#include "timeline.h"

#include <QSignalSpy>
#include <QtTest>

// Selection rules for the track list, without decoding any media.
class TimelineTest : public QObject
{
    Q_OBJECT

    static QVariantMap track(const QString &type, int input, int local, bool included = true)
    {
        return {{"type", type}, {"input", input}, {"local", local}, {"included", included},
                {"seconds", 1.0}, {"fileName", QString("clip%1").arg(input)}, {"codec", "auto"}};
    }

    // Two files, each with one picture and one audio stream: rows 0 and 2 are pictures.
    static QVariantList twoClips(bool firstPictureIncluded = true)
    {
        return {track("video", 0, 0, firstPictureIncluded), track("audio", 0, 1),
                track("video", 1, 0), track("audio", 1, 1)};
    }

    static void load(Timeline &line, const QVariantList &tracks)
    {
        line.importSources({Media::Source{}, Media::Source{}}, 0, tracks);
    }

private slots:
    void startsOnFirstPicture()
    {
        Timeline line;
        load(line, twoClips());
        QCOMPARE(line.visual(), 0);
        QCOMPARE(line.selected(), 0);
        QCOMPARE(line.selectedTrack().value("streamType").toString(), "video");
        QCOMPARE(line.selectedTrack().value("trackId").toInt(), 0);
    }

    void audioOnlySelectsFirstRow()
    {
        Timeline line;
        line.importSources({Media::Source{}}, 0, {track("audio", 0, 0)});
        QCOMPARE(line.visual(), -1);
        QCOMPARE(line.selected(), 0);
    }

    void selectingAudioKeepsViewport()
    {
        Timeline line;
        load(line, twoClips());
        QSignalSpy visual(&line, &Timeline::visualChanged);
        QSignalSpy selected(&line, &Timeline::selectedChanged);
        line.select(3);
        QCOMPARE(line.selected(), 3);
        QCOMPARE(line.visual(), 0);
        QCOMPARE(visual.count(), 0);
        QCOMPARE(selected.count(), 1);
        QCOMPARE(line.selectedTrack().value("kind").toString(), "Audio");
        QCOMPARE(line.selectedTrack().value("inputIndex").toInt(), 1);
    }

    void selectingPictureMovesViewport()
    {
        Timeline line;
        load(line, twoClips());
        QSignalSpy visual(&line, &Timeline::visualChanged);
        line.select(2);
        QCOMPARE(line.selected(), 2);
        QCOMPARE(line.visual(), 2);
        QCOMPARE(visual.count(), 1);
        line.select(2);
        QCOMPARE(visual.count(), 1);
        line.select(7);
        QCOMPARE(line.selected(), 2);
    }

    void excludedPictureHandsOverSelection()
    {
        Timeline line;
        load(line, twoClips());
        line.sync(twoClips(false));
        QCOMPARE(line.visual(), 2);
        QCOMPARE(line.selected(), 2);
    }

    void audioSelectionSurvivesSync()
    {
        Timeline line;
        load(line, twoClips());
        line.select(1);
        QSignalSpy selected(&line, &Timeline::selectedChanged);
        auto tracks = twoClips();
        auto audio = tracks[1].toMap();
        audio["codec"] = "flac";
        tracks[1] = audio;
        line.sync(tracks);
        QCOMPARE(line.selected(), 1);
        QCOMPARE(selected.count(), 1);
        QCOMPARE(line.selectedTrack().value("codec").toString(), "flac");
    }

    void removedRowFallsBackToViewport()
    {
        Timeline line;
        load(line, twoClips());
        line.select(3);
        line.sync(twoClips().mid(0, 2));
        QCOMPARE(line.rowCount(), 2);
        QCOMPARE(line.selected(), 0);
    }

    void volumeClamps()
    {
        Timeline line;
        QCOMPARE(line.volume(), 100);
        QSignalSpy changed(&line, &Timeline::volumeChanged);
        line.setVolume(140);
        QCOMPARE(changed.count(), 0);
        line.setVolume(-5);
        QCOMPARE(line.volume(), 0);
        QCOMPARE(changed.count(), 1);
    }

    void audibleFollowsIncludedAudio()
    {
        Timeline line;
        line.importSources({Media::Source{}}, 0, {track("video", 0, 0), track("audio", 0, 1)});
        QVERIFY(line.audible());
        line.sync({track("video", 0, 0), track("audio", 0, 1, false)});
        QVERIFY(!line.audible());
    }

    // A stand-in ffplay logs its arguments, so no sound is played.
    void volumeReachesPlayer()
    {
        QTemporaryDir dir;
        QFile player(dir.filePath("ffplay"));
        QVERIFY(player.open(QIODevice::WriteOnly));
        player.write("#!/bin/sh\necho \"$*\" >> \"$FFPLAY_LOG\"\nexec sleep 10\n");
        player.close();
        QVERIFY(player.setPermissions(QFile::ReadOwner | QFile::WriteOwner | QFile::ExeOwner));
        const auto path = qgetenv("PATH");
        const auto restore = qScopeGuard([&] { qputenv("PATH", path); qunsetenv("FFPLAY_LOG"); });
        qputenv("PATH", dir.path().toLocal8Bit() + ':' + path);
        qputenv("FFPLAY_LOG", dir.filePath("log").toLocal8Bit());
        const auto launches = [&] {
            QFile log(dir.filePath("log"));
            return log.open(QIODevice::ReadOnly) ? QString::fromUtf8(log.readAll()).split('\n', Qt::SkipEmptyParts)
                                                 : QStringList{};
        };

        Timeline line;
        auto audio = track("audio", 0, 0);
        audio["seconds"] = 30.0;
        line.importSources({Media::Source{}}, 0, {audio});
        line.setVolume(40);
        line.togglePlayback();
        QTRY_COMPARE(launches().size(), 1);
        QVERIFY(launches()[0].contains("-volume 40 "));
        QVERIFY(launches()[0].contains("-ss 0.000000 "));

        // A drag relaunches once, with the final volume, at the playhead.
        for (int v = 39; v >= 20; --v) line.setVolume(v);
        QTRY_COMPARE(launches().size(), 2);
        QVERIFY(line.playing());
        QVERIFY(launches()[1].contains("-volume 20 "));
        QVERIFY(!launches()[1].contains("-ss 0.000000 "));

        // Pausing drops a pending relaunch.
        line.setVolume(80);
        line.pause();
        QTest::qWait(250);
        QCOMPARE(launches().size(), 2);
    }
};

QTEST_MAIN(TimelineTest)
#include "tst_timeline.moc"
