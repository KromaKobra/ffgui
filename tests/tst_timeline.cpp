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

    // One second at ten frames per second.
    static QVariantList film()
    {
        auto picture = track("video", 0, 0);
        picture.insert({{"rate", 10.}, {"frames", 10}});
        return {picture, track("audio", 0, 1)};
    }

    static Ranges ranges(const QVariantList &list) { return Cuts::fromVariant(list); }

    void cutsSnapToFrames()
    {
        Timeline line;
        line.importSources({Media::Source{}}, 0, film());
        QCOMPARE(line.editedDuration(), 1.);
        QCOMPARE(ranges(line.cutsWith(0.12, 0.38)), (Ranges{{0.1, 0.4}}));
        QCOMPARE(ranges(line.cutsWith(0.72, 5)), (Ranges{{0.7, 1}}));
        QVERIFY(line.cutsWith(0.42, 0.38).isEmpty());
        // Something always has to stay.
        QVERIFY(line.cutsWith(0, 1).isEmpty());
        QSignalSpy changed(&line, &Timeline::cutsChanged);
        line.sync(film(), line.cutsWith(0.1, 0.4));
        QCOMPARE(changed.count(), 1);
        QCOMPARE(line.editedDuration(), 0.7);
        QCOMPARE(ranges(line.cutsWith(0.4, 0.5)), (Ranges{{0.1, 0.5}}));
        QVERIFY(line.cutsWith(0, 0.1).size() == 1 && line.cutsWith(0.4, 1).size() == 1);
        line.sync(film(), line.cutsWith(0, 0.1));
        QVERIFY(line.cutsWith(0.4, 1).isEmpty());
    }

    void cutEdgesStopAtNeighbours()
    {
        Timeline line;
        line.importSources({Media::Source{}}, 0, film());
        line.sync(film(), Cuts::toVariant({{0.1, 0.3}, {0.6, 0.8}}));
        QCOMPARE(ranges(line.cutsMoved(1, 0.44, 0.8)), (Ranges{{0.1, 0.3}, {0.4, 0.8}}));
        QCOMPARE(ranges(line.cutsMoved(1, 0.05, 0.8)), (Ranges{{0.1, 0.3}, {0.3, 0.8}}));
        QCOMPARE(ranges(line.cutsMoved(0, 0.1, 0.9)), (Ranges{{0.1, 0.6}, {0.6, 0.8}}));
        // An edge cannot pass the other one.
        QCOMPARE(ranges(line.cutsMoved(1, 0.95, 0.8)), (Ranges{{0.1, 0.3}, {0.7, 0.8}}));
        QCOMPARE(ranges(line.cutsMoved(1, 0.6, 0.2)), (Ranges{{0.1, 0.3}, {0.6, 0.7}}));
        QCOMPARE(ranges(line.cutsWithout(0)), (Ranges{{0.6, 0.8}}));
        line.seek(0.65);
        QCOMPARE(line.cutAtPlayhead(), 1);
        line.seek(0.8);
        QCOMPARE(line.cutAtPlayhead(), -1);
        // Dragging the last kept frame away is refused.
        line.sync(film(), Cuts::toVariant({{0, 0.9}}));
        QCOMPARE(ranges(line.cutsMoved(0, 0, 1)), (Ranges{{0, 0.9}}));
    }

    void marksInEitherOrder()
    {
        Timeline line;
        line.importSources({Media::Source{}}, 0, film());
        QVERIFY(!line.marked());
        // Marks include the frame that is on screen.
        line.seek(0.72);
        line.markEnd();
        QVERIFY(line.marked());
        QCOMPARE(line.markFrom(), 0.);
        QCOMPARE(line.markTo(), 0.8);
        line.seek(0.3);
        line.markStart();
        QCOMPARE(line.markFrom(), 0.3);
        QCOMPARE(line.markTo(), 0.8);
        // A start behind the end begins a new selection that runs to the end.
        line.seek(0.9);
        line.markStart();
        QCOMPARE(line.markFrom(), 0.9);
        QCOMPARE(line.markTo(), 1.);
        line.clearMark();
        QVERIFY(!line.marked());
    }

    void marksWhatIsEncoded()
    {
        Timeline line;
        auto tracks = film();
        auto picture = tracks[0].toMap();
        picture["codec"] = "copy";
        tracks[0] = picture;
        line.importSources({Media::Source{}}, 0, tracks);
        const auto encoded = [&](int row) { return ranges(line.data(line.index(row), Timeline::Encoded).toList()); };
        QCOMPARE(encoded(0), Ranges{});
        // The sound uses an encoder here.
        QCOMPARE(encoded(1), (Ranges{{0, 1}}));
        QCOMPARE(line.encodedDuration(), 0.);
        line.sync(tracks, {}, true);
        QCOMPARE(encoded(0), (Ranges{{0, 1}}));
        QCOMPARE(line.encodedDuration(), 1.);
        // Without a packet list, a cut re-encodes everything that stays.
        line.sync(tracks, Cuts::toVariant({{0.2, 0.5}}));
        QCOMPARE(encoded(0), (Ranges{{0, 0.2}, {0.5, 1}}));
    }

    // Files that join a project with cuts are read as well.
    void indexesLaterInputs()
    {
        Media::Source first, second;
        first.url = QUrl::fromLocalFile("/nowhere/first.mp4");
        second.url = QUrl::fromLocalFile("/nowhere/second.mp4");
        const auto cuts = Cuts::toVariant({{0.2, 0.5}});
        Timeline line;
        line.importSources({first}, 0, film());
        QVERIFY(!line.indexing());
        line.sync(film(), cuts);
        QVERIFY(line.indexing());
        QTRY_VERIFY(!line.indexing());
        line.importSources({second}, 1, film() + QVariantList{track("video", 1, 0)}, cuts);
        QVERIFY(line.indexing());
        QTRY_VERIFY(!line.indexing());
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
