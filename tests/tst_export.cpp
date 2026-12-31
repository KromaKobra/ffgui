#include "document.h"

#include <QCryptographicHash>
#include <QRegularExpression>
#include <QSignalSpy>
#include <QTemporaryDir>
#include <QtTest>

#include <cmath>

// Exports generated clips with cuts. The two halves of every frame spell its number, so each
// exported frame can be traced to its source. A beep in every second does the same for sound.
// Noise lets most frames differ from their source once they are encoded again.
class ExportTest : public QObject
{
    Q_OBJECT
    QTemporaryDir m_dir;
    static constexpr double fps = 30;
    static constexpr int frames = 240;
    static constexpr QSize size{160, 120};

    struct Decoded {
        QList<int> numbers;
        QList<QByteArray> hashes;
        QList<double> times;
        // When beeps start, and how long the sound is.
        QList<double> beeps;
        double sound = 0;
    };

    static QByteArray run(const QString &program, const QStringList &args)
    {
        QProcess process;
        process.start(program, args);
        process.waitForFinished(60000);
        if (process.exitCode()) qWarning("%s", process.readAllStandardError().constData());
        return process.readAllStandardOutput();
    }

    static Decoded decode(const QString &path, QSize shape = size, const QString &filter = "null")
    {
        Decoded result;
        const auto raw = run("ffmpeg", {"-v", "error", "-xerror", "-i", path, "-map", "0:v:0", "-vf", filter,
            "-fps_mode", "passthrough", "-f", "rawvideo", "-pix_fmt", "rgb24", "pipe:1"});
        const int bytes = shape.width() * shape.height() * 3;
        for (qsizetype at = 0; at + bytes <= raw.size(); at += bytes) {
            const auto frame = QByteArray::fromRawData(raw.constData() + at, bytes);
            const auto digit = [&](int x) {
                const int shade = quint8(frame[(shape.height() / 2 * shape.width() + x) * 3 + 1]);
                return qRound(shade * 219 / 255. / 13);
            };
            result.numbers.append(digit(shape.width() * 3 / 4) * 16 + digit(shape.width() / 4));
            result.hashes.append(QCryptographicHash::hash(frame, QCryptographicHash::Md5));
        }
        for (const auto &line : run("ffprobe", {"-v", "error", "-select_streams", "v:0", "-show_entries",
                                                "frame=best_effort_timestamp_time", "-of", "csv=p=0", path}).split('\n'))
            if (!line.isEmpty()) result.times.append(line.split(',').first().toDouble());
        const auto pcm = run("ffmpeg", {"-v", "error", "-i", path, "-map", "0:a:0?", "-af", "aresample=async=1:first_pts=0",
                                        "-ac", "1", "-ar", "48000", "-f", "s16le", "pipe:1"});
        const auto *samples = reinterpret_cast<const qint16 *>(pcm.constData());
        const int count = int(pcm.size() / 2);
        int quiet = 48000;
        for (int i = 0; i < count; ++i) {
            if (std::abs(samples[i]) < 5000) { ++quiet; continue; }
            if (quiet > 9600) result.beeps.append(i / 48000.);
            quiet = 0;
        }
        result.sound = count / 48000.;
        return result;
    }

    QString path(const QString &name) const { return m_dir.filePath(name); }

    // Frames count up from 0. Sound beeps for the last tenth of every second.
    QString clip(const QString &name, const QStringList &codecs, const QString &videoFilter = "null")
    {
        const auto file = path(name);
        run("ffmpeg", QStringList{"-v", "error", "-y", "-f", "lavfi", "-i",
            QString("color=black:s=%1x%2:r=30:d=%3,format=yuv420p,geq=lum='16+13*if(lt(X,W/2),mod(N,16),floor(N/16))':cb=128:cr=128,noise=alls=2:allf=t,%4")
                .arg(size.width()).arg(size.height()).arg(frames / fps).arg(videoFilter),
            "-f", "lavfi", "-i", QString("aevalsrc='0.8*sin(2*PI*880*t)*gte(mod(t,1),0.9)':s=48000:d=%1").arg(frames / fps)}
            + codecs + QStringList{file});
        return file;
    }

    static QList<int> range(int from, int to)
    {
        QList<int> list;
        for (int i = from; i < to; ++i) list.append(i);
        return list;
    }

    static void open(Document &document, const QString &file, const Ranges &cuts, QVariantMap &settings, bool filtered = false)
    {
        document.open(QUrl::fromLocalFile(file));
        QTRY_VERIFY_WITH_TIMEOUT(!document.loading(), 15000);
        settings = document.exportDefaults();
        settings["cuts"] = Cuts::toVariant(cuts);
        document.timeline()->sync(settings["streams"].toList(), settings["cuts"].toList(), filtered);
        QTRY_VERIFY_WITH_TIMEOUT(!document.timeline()->indexing(), 15000);
    }

    static void save(Document &document, const QString &target, const QVariantMap &settings, const QString &filters = {})
    {
        QSignalSpy errors(&document, &Document::failed);
        QSignalSpy saved(&document, &Document::saved);
        document.save(filters, QUrl::fromLocalFile(target), settings);
        QTRY_VERIFY_WITH_TIMEOUT(!document.busy(), 60000);
        QVERIFY2(errors.isEmpty(), qPrintable(errors.value(0).value(0).toString()));
        QCOMPARE(saved.count(), 1);
    }

    static void checkEven(const QList<double> &times)
    {
        for (int i = 1; i < times.size(); ++i)
            QVERIFY2(qAbs(times[i] - times[i - 1] - 1 / fps) < 0.0025,
                     qPrintable(QString("frame %1 after %2 s").arg(i).arg(times[i] - times[i - 1])));
    }

    // A decoder may drop the frames that it holds back when these change in the middle of a file.
    // FFmpeg's does not, so comparing frames would miss it.
    static void checkJoins(const QString &file)
    {
        QProcess process;
        process.setProcessChannelMode(QProcess::MergedChannels);
        process.start("ffmpeg", {"-v", "verbose", "-i", file, "-map", "0:v", "-c", "copy", "-bsf:v", "trace_headers", "-f", "null", "-"});
        QVERIFY(process.waitForFinished(60000));
        QMap<QString, QSet<QString>> values;
        static const QRegularExpression field(
            " (profile_idc|max_num_ref_frames|max_num_reorder_frames|max_dec_frame_buffering) .*= (\\d+)");
        for (const auto &line : QString::fromUtf8(process.readAll()).split('\n'))
            if (const auto match = field.match(line); match.hasMatch()) values[match.captured(1)].insert(match.captured(2));
        QVERIFY(values.contains("max_num_ref_frames"));
        for (auto it = values.cbegin(); it != values.cend(); ++it)
            QVERIFY2(it->size() == 1, qPrintable(it.key() + ": " + QStringList(it->cbegin(), it->cend()).join(", ")));
    }

    static constexpr int gop = 40;
    // An intro of 33 frames and an interjection from frame 105 to 150.
    static Ranges cuts() { return {{0, 33 / fps}, {105 / fps, 150 / fps}}; }

private slots:
    void initTestCase()
    {
        if (QStandardPaths::findExecutable("ffmpeg").isEmpty()) QSKIP("FFmpeg unavailable");
        QVERIFY(m_dir.isValid());
    }

    void cutsExactly_data()
    {
        QTest::addColumn<QString>("name");
        QTest::addColumn<QStringList>("codecs");
        QTest::addColumn<int>("copied");
        const QString keys = QString::number(gop);
        const QStringList x264{"-c:v", "libx264", "-preset", "medium", "-g", keys, "-c:a", "aac"};
        // At most three frames before the interjection depend on frames after it.
        QTest::newRow("h264 mp4") << "a.mp4" << x264 << 142;
        QTest::newRow("h264 mkv") << "b.mkv" << x264 << 142;
        const auto structure = [&](const QString &b) { return QStringList{"-c:v", "libx264", "-bf", b, "-g", keys, "-c:a", "aac"}; };
        QTest::newRow("h264 no B-frames") << "h.mp4" << structure("0") << 145;
        QTest::newRow("h264 one B-frame") << "i.mp4" << structure("1") << 143;
        QTest::newRow("h264 many B-frames") << "j.mp4" << structure("8") << 137;
        QTest::newRow("h264 mov") << "k.mov" << structure("0") << 145;
        QTest::newRow("h264 many references") << "l.mp4" << structure("3") + QStringList{"-refs", "6"} << 142;
        QTest::newRow("h264 one reference") << "m.mp4" << structure("0") + QStringList{"-refs", "1"} << 145;
        QTest::newRow("h264 main") << "n.mp4" << structure("2") + QStringList{"-profile:v", "main"} << 142;
        QTest::newRow("h264 baseline") << "o.mp4" << structure("0") + QStringList{"-profile:v", "baseline"} << 145;
        QTest::newRow("h264 other encoder") << "p.mp4" << QStringList{"-c:v", "libopenh264", "-b:v", "1M", "-g", "32", "-c:a", "aac"} << 121;
        QTest::newRow("vp9 webm") << "c.webm" << QStringList{"-c:v", "libvpx-vp9", "-deadline", "realtime", "-cpu-used", "8",
                                                             "-g", keys, "-c:a", "libopus"} << 145;
        QTest::newRow("av1 mkv") << "d.mkv" << QStringList{"-c:v", "libsvtav1", "-preset", "10", "-g", keys, "-c:a", "libopus"} << 138;
        QTest::newRow("hevc mp4") << "e.mp4" << QStringList{"-c:v", "libx265", "-preset", "veryfast", "-g", keys, "-c:a", "aac"} << 0;
        QTest::newRow("ffv1 mkv") << "f.mkv" << QStringList{"-c:v", "ffv1", "-c:a", "flac"} << 162;
        QTest::newRow("mjpeg mov") << "g.mov" << QStringList{"-c:v", "mjpeg", "-q:v", "3", "-c:a", "pcm_s16le"} << 162;
    }
    void cutsExactly()
    {
        QFETCH(QString, name);
        QFETCH(QStringList, codecs);
        QFETCH(int, copied);
        if (!Media::encoders("video").contains(codecs[1])) QSKIP("Encoder unavailable");
        const auto source = clip(name, codecs);
        Document document;
        QVariantMap settings;
        open(document, source, cuts(), settings);
        QCOMPARE(settings["streams"].toList().first().toMap()["codec"].toString(), "copy");
        const auto target = path("cut-" + name);
        save(document, target, settings);

        const auto before = decode(source), after = decode(target);
        QCOMPARE(before.numbers, range(0, frames));
        const auto wanted = range(33, 105) + range(150, frames);
        QCOMPARE(after.numbers, wanted);
        checkEven(after.times);
        // Every frame that the timeline does not mark is the original, bit for bit.
        const auto marks = Cuts::fromVariant(document.timeline()->data(document.timeline()->index(0), Timeline::Encoded).toList());
        int untouched = 0;
        for (int i = 0; i < wanted.size(); ++i) {
            const double time = (wanted[i] + 0.5) / fps;
            if (std::any_of(marks.cbegin(), marks.cend(), [time](const Range &r) { return time > r.from && time < r.to; })) continue;
            QVERIFY2(after.hashes[i] == before.hashes[wanted[i]], qPrintable(QString::number(wanted[i])));
            ++untouched;
        }
        QVERIFY2(untouched >= copied, qPrintable(QString::number(untouched)));
        if (codecs[1].contains("264")) checkJoins(target);
        QVERIFY2(qAbs(document.timeline()->encodedDuration() * fps - (wanted.size() - untouched)) < 0.1,
                 qPrintable(QString::number(document.timeline()->encodedDuration() * fps)));

        // Beeps at 1.9, 2.9, 5.9, 6.9 and 7.9 seconds in the source.
        const QList<double> beeps{0.8, 1.8, 3.3, 4.3, 5.3};
        QCOMPARE(after.beeps.size(), beeps.size());
        for (int i = 0; i < beeps.size(); ++i)
            QVERIFY2(qAbs(after.beeps[i] - beeps[i]) < 0.022, qPrintable(QString::number(after.beeps[i])));
        QVERIFY2(qAbs(after.sound - wanted.size() / fps) < 0.05, qPrintable(QString::number(after.sound)));
    }

    // The keyframes that encoders place every so often are all found, whatever the container.
    void findsKeyframes_data()
    {
        QTest::addColumn<QString>("name");
        QTest::newRow("mp4") << "keys.mp4";
        QTest::newRow("mkv") << "keys.mkv";
        QTest::newRow("ts") << "keys.ts";
    }
    void findsKeyframes()
    {
        QFETCH(QString, name);
        const auto index = Media::indexPackets(clip(name, {"-c:v", "libx264", "-g", "60", "-sc_threshold", "0", "-an"}));
        QCOMPARE(index.value(0).times.size(), frames);
        QCOMPARE(index.value(0).keys, (QList<int>{0, 60, 120, 180}));
    }

    void copiesWithoutCuts()
    {
        const auto source = clip("plain.mp4", {"-c:v", "libx264", "-c:a", "aac"});
        Document document;
        QVariantMap settings;
        open(document, source, {}, settings);
        QVERIFY(document.command({}, QUrl::fromLocalFile("/out.mp4"), settings).contains("-c:0 copy"));
        QCOMPARE(document.timeline()->encodedDuration(), 0.);
        const auto target = path("plain-out.mp4");
        save(document, target, settings);
        QCOMPARE(decode(target).hashes, decode(source).hashes);
    }

    // Editing the picture changes every frame. The cut stays exact.
    void editsWithCuts()
    {
        const auto source = clip("edited.mp4", {"-c:v", "libx264", "-c:a", "aac"});
        Document document;
        QVariantMap settings;
        open(document, source, cuts(), settings, true);
        QVERIFY(qAbs(document.timeline()->encodedDuration() - 162 / fps) < 0.01);
        const auto target = path("edited-out.mp4");
        save(document, target, settings, "hflip,scale=80:60");
        const auto after = decode(target, {80, 60}, "hflip");
        QCOMPARE(after.numbers, range(33, 105) + range(150, frames));
        checkEven(after.times);
        QVERIFY(qAbs(after.sound - 162 / fps) < 0.05);
    }

    // The player turns the picture. Copied and encoded parts have to agree on that.
    void keepsRotation()
    {
        const auto flat = clip("flat.mp4", {"-c:v", "libx264", "-g", QString::number(gop), "-an"});
        const auto source = path("turned.mp4");
        run("ffmpeg", {"-v", "error", "-y", "-display_rotation", "90", "-i", flat, "-c", "copy", source});
        Document document;
        QVariantMap settings;
        open(document, source, cuts(), settings);
        QCOMPARE(document.pixels(), size.transposed());
        const auto target = path("turned-out.mp4");
        save(document, target, settings);
        // Turn the picture back to read its numbers.
        QCOMPARE(decode(target, size, "transpose=1").numbers, range(33, 105) + range(150, frames));
    }

    // MPEG-TS starts at 1.4 seconds, and here the sound starts half a second after the picture.
    void linesUpLateStreams()
    {
        const auto plain = clip("late.mkv", {"-c:v", "libx264", "-g", QString::number(gop), "-c:a", "aac"});
        const auto source = path("late.ts");
        run("ffmpeg", {"-v", "error", "-y", "-i", plain, "-itsoffset", "0.5", "-i", plain, "-map", "0:v", "-map", "1:a",
                       "-c", "copy", source});
        Document document;
        QVariantMap settings;
        open(document, source, {{105 / fps, 150 / fps}}, settings);
        settings.insert(Media::changeFormat(settings, "matroska"));
        const auto target = path("late-out.mkv");
        save(document, target, settings);
        const auto after = decode(target);
        QCOMPARE(after.numbers, range(0, 105) + range(150, frames));
        // Beeps at 1.4, 2.4, 3.4 and then 5.4, 6.4, 7.4 and 8.4 seconds, with 1.5 seconds cut.
        const QList<double> beeps{1.4, 2.4, 3.4, 3.9, 4.9, 5.9, 6.9};
        QCOMPARE(after.beeps.size(), beeps.size());
        for (int i = 0; i < beeps.size(); ++i)
            QVERIFY2(qAbs(after.beeps[i] - after.times.first() - beeps[i]) < 0.03, qPrintable(QString::number(after.beeps[i])));
    }

    // The other way round: the picture starts 0.3 seconds after the sound.
    void linesUpLatePicture()
    {
        const auto plain = clip("early.mkv", {"-c:v", "libx264", "-g", QString::number(gop), "-c:a", "aac"});
        const auto source = path("early.ts");
        run("ffmpeg", {"-v", "error", "-y", "-i", plain, "-itsoffset", "0.3", "-i", plain, "-map", "1:v", "-map", "0:a",
                       "-c", "copy", source});
        Document document;
        QVariantMap settings;
        // The file starts with the sound decoder's priming packet, a fiftieth of a second early.
        const double late = 9 / fps + 1024 / 48000.;
        open(document, source, {{0, late + 33 / fps}, {late + 105 / fps, late + 150 / fps}}, settings);
        settings.insert(Media::changeFormat(settings, "matroska"));
        const auto target = path("early-out.mkv");
        save(document, target, settings);
        const auto after = decode(target);
        QCOMPARE(after.numbers, range(33, 105) + range(150, frames));
        checkEven(after.times);
        // Frame 0 was shown 0.3 seconds into the sound.
        const QList<double> beeps{0.5, 1.5, 3., 4., 5.};
        QVERIFY(after.beeps.size() >= beeps.size());
        for (int i = 0; i < beeps.size(); ++i)
            QVERIFY2(qAbs(after.beeps[i] - beeps[i]) < 0.04, qPrintable(QString("%1: %2").arg(i).arg(after.beeps[i])));
    }

    void avoidsOpenKeyframes_data()
    {
        QTest::addColumn<QString>("options");
        QTest::newRow("with B-frames") << "open-gop=1:bframes=3:b-adapt=0";
        QTest::newRow("without B-frames") << "open-gop=1:bframes=0";
        QTest::newRow("intra refresh") << "intra-refresh=1:bframes=0";
    }
    void avoidsOpenKeyframes()
    {
        QFETCH(QString, options);
        const auto source = clip("open.mkv", {"-c:v", "libx264", "-g", QString::number(gop), "-x264-params", options, "-c:a", "aac"});
        Document document;
        QVariantMap settings;
        open(document, source, cuts(), settings);
        const auto target = path("open-out.mkv");
        save(document, target, settings);
        const auto after = decode(target);
        QCOMPARE(after.numbers, range(33, 105) + range(150, frames));
        checkEven(after.times);
    }

    // Every third frame is missing in the middle, so counting frames would cut in the wrong place.
    void followsVariableRate()
    {
        const auto source = clip("variable.mkv", {"-fps_mode", "vfr", "-c:v", "libx264", "-g", QString::number(gop), "-c:a", "aac"},
                                 "select='not(between(n,60,180)*not(mod(n,3)))'");
        Document document;
        QVariantMap settings;
        open(document, source, cuts(), settings);
        const auto target = path("variable-out.mkv");
        save(document, target, settings);
        QList<int> wanted;
        for (int i : range(33, 105) + range(150, frames))
            if (i < 60 || i > 180 || i % 3) wanted.append(i);
        const auto after = decode(target);
        QCOMPARE(after.numbers, wanted);
        for (int i = 0; i < wanted.size(); ++i) {
            const int edited = wanted[i] < 105 ? wanted[i] - 33 : wanted[i] - 78;
            QVERIFY2(qAbs(after.times[i] - edited / fps) < 0.012, qPrintable(QString("%1 at %2").arg(wanted[i]).arg(after.times[i])));
        }
    }

    // The shown command does what the export does. The video is not the first stream here.
    void commandMatchesExport()
    {
        const auto plain = clip("ordered.mkv", {"-c:v", "libx264", "-g", QString::number(gop), "-c:a", "aac"});
        const auto source = path("it's $odd.mkv");
        run("ffmpeg", {"-v", "error", "-y", "-i", plain, "-map", "0:a", "-map", "0:v", "-c", "copy", source});
        Document document;
        QVariantMap settings;
        open(document, source, cuts(), settings);
        const auto exported = path("app.mkv"), scripted = path("shell's.mkv");
        save(document, exported, settings);
        const auto command = document.command({}, QUrl::fromLocalFile(scripted), settings);
        run("sh", {"-c", command});
        const auto wanted = decode(exported);
        QCOMPARE(wanted.numbers, range(33, 105) + range(150, frames));
        QCOMPARE(decode(scripted).hashes, wanted.hashes);
        // Neither leaves anything behind.
        QVERIFY(QDir(m_dir.path()).entryList({".ffgui*"}, QDir::AllEntries | QDir::Hidden).isEmpty());
    }

    // A GIF's frames build on each other, so it has to be encoded again.
    void cutsGif()
    {
        const auto source = clip("loop.gif", {"-an"});
        Document document;
        QVariantMap settings;
        open(document, source, cuts(), settings);
        const auto target = path("loop-out.gif");
        save(document, target, settings);
        // The few colors of a GIF hide the numbers, but encoding them again changes nothing.
        const auto before = decode(source).hashes;
        QCOMPARE(before.size(), frames);
        QCOMPARE(decode(target).hashes, before.mid(33, 72) + before.mid(150));
    }

    void failedStepKeepsDestination()
    {
        const auto source = clip("gone.mp4", {"-c:v", "libx264", "-g", QString::number(gop), "-c:a", "aac"});
        Document document;
        QVariantMap settings;
        open(document, source, cuts(), settings);
        QVERIFY(QFile::remove(source));
        QFile target(path("existing.mp4"));
        QVERIFY(target.open(QIODevice::WriteOnly));
        target.write("keep me");
        target.close();
        QSignalSpy errors(&document, &Document::failed);
        document.save({}, QUrl::fromLocalFile(target.fileName()), settings);
        QTRY_VERIFY_WITH_TIMEOUT(!document.busy(), 15000);
        QCOMPARE(errors.count(), 1);
        QVERIFY(target.open(QIODevice::ReadOnly));
        QCOMPARE(target.readAll(), "keep me");
    }
};

QTEST_GUILESS_MAIN(ExportTest)
#include "tst_export.moc"
