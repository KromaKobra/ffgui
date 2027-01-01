#include "exportplan.h"
#include "media.h"

#include <QProcess>
#include <QStandardPaths>
#include <QTemporaryDir>
#include <QtTest>

class CompositionTest : public QObject
{
    Q_OBJECT

    static Media::Source clip(const QString &title)
    {
        Media::Source source;
        const QVariantMap video{{"local", 0}, {"type", "video"}, {"included", true}, {"seconds", 3.}};
        const QVariantMap audio{{"local", 1}, {"type", "audio"}, {"included", true}, {"seconds", 3.}};
        const QVariantMap tag{{"stream", 1}, {"key", "title"}, {"value", title}};
        source.defaults = {{"muxer", "matroska"}, {"container", "matroska"},
                           {"streams", QVariantList{video, audio}}, {"metadata", QVariantList{tag}}};
        return source;
    }

private slots:
    void independentIndices()
    {
        auto project = Media::append({}, clip("first"), 0);
        const auto snapshot = project;
        project = Media::append(project, clip("second"), 1);
        QCOMPARE(snapshot["streams"].toList().size(), 2);
        auto tracks = project["streams"].toList();
        QCOMPARE(tracks.size(), 4);
        for (const int index : {1, 2}) {
            auto track = tracks[index].toMap();
            track["included"] = false;
            tracks[index] = track;
        }
        project["streams"] = tracks;
        const QList<QUrl> inputs{QUrl::fromLocalFile("/a file"), QUrl::fromLocalFile("/b")};
        const auto args = Media::exportPlan(inputs, "vflip", project).arguments;
        QCOMPARE(args.count("-i"), 2);
        QCOMPARE(args.count("-map"), 2);
        QVERIFY(args.contains("0:0"));
        QVERIFY(args.contains("1:1"));
        QVERIFY(args.contains("-filter:0"));
        QVERIFY(!args.contains("-filter:1"));
        QCOMPARE(args.count("-metadata:s:1"), 1);
        QVERIFY(args.contains("title=second"));
        QVERIFY(!args.contains("title=first"));
        QVERIFY(Media::exportPlan({inputs.first()}, "", project).arguments.isEmpty());
    }

    void stillFollowsSelectedDuration()
    {
        auto project = Media::append({}, clip("audio"), 0);
        auto tracks = project["streams"].toList();
        auto still = tracks.first().toMap();
        still.insert({{"image", true}, {"standalone", true}, {"seconds", 0.}});
        tracks[0] = still;
        auto audio = tracks.last().toMap();
        audio["input"] = 1;
        tracks[1] = audio;
        project["streams"] = tracks;
        const QList<QUrl> paths{QUrl::fromLocalFile("/still.png"), QUrl::fromLocalFile("/song.wav")};
        const auto mixed = Media::exportPlan(paths, "", project).arguments;
        QVERIFY(mixed.contains("-stream_loop"));
        QCOMPARE(mixed.value(mixed.indexOf("-t") + 1).toDouble(), 3.);
        audio["included"] = false;
        tracks[1] = audio;
        project["streams"] = tracks;
        QVERIFY(!Media::exportPlan(paths, "", project).arguments.contains("-stream_loop"));
    }

    // A recording that was cut off does not state its length either.
    void unknownLength()
    {
        if (QStandardPaths::findExecutable("ffmpeg").isEmpty() || QStandardPaths::findExecutable("ffprobe").isEmpty())
            QSKIP("FFmpeg or ffprobe unavailable");
        QTemporaryDir dir;
        const auto path = dir.filePath("piped.flac");
        QProcess encoder;
        encoder.setStandardOutputFile(path);
        encoder.start("ffmpeg", {"-v", "error", "-f", "lavfi", "-i", "sine=d=2:r=48000", "-f", "flac", "pipe:1"});
        QVERIFY(encoder.waitForFinished() && !encoder.exitCode());
        const auto source = Media::read(QUrl::fromLocalFile(path));
        QVERIFY2(source.error.isEmpty(), qPrintable(source.error));
        const double seconds = source.defaults["streams"].toList().value(0).toMap()["seconds"].toDouble();
        QVERIFY2(qAbs(seconds - 2) < .02, qPrintable(QString::number(seconds)));
    }
};

QTEST_GUILESS_MAIN(CompositionTest)
#include "tst_composition.moc"
