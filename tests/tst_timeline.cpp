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
};

QTEST_MAIN(TimelineTest)
#include "tst_timeline.moc"
