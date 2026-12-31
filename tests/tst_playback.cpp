#include "timeline.h"

#include <QSignalSpy>
#include <QStandardPaths>
#include <QTemporaryDir>
#include <QtTest>

#include <cmath>

// Plays generated clips in real time. The left and right halves of every frame are two
// shades that spell its number, so the picture on screen can be checked against the clock.
class PlaybackTest : public QObject
{
    Q_OBJECT
    QTemporaryDir m_dir;
    static constexpr double fps = 30;
    static constexpr int frames = 120;

    struct Seen { int number; int inverted; qint64 index; double time; };

    QString clip(const QString &name) const { return m_dir.filePath(name + ".mkv"); }

    // Two base 16 digits. Wide steps survive the conversion to RGB.
    static int number(const QImage &image, bool inverted)
    {
        const auto digit = [&](int x) {
            const int shade = image.pixelColor(x, image.height() / 2).green();
            return qRound((inverted ? 255 - shade : shade) * 219 / 255. / 13);
        };
        return digit(image.width() * 3 / 4) * 16 + digit(image.width() / 4);
    }

    static Media::Source source(const QString &path)
    {
        Media::Source source;
        source.url = QUrl::fromLocalFile(path);
        source.pictures[0] = QImage(320, 240, QImage::Format_RGB32);
        return source;
    }

    static void load(Timeline &line, const QString &path, bool sound, double soundSeconds = frames / fps,
                     const Ranges &cuts = {})
    {
        QVariantList tracks{QVariantMap{{"type", "video"}, {"input", 0}, {"local", 0}, {"included", true},
            {"seconds", frames / fps}, {"rate", fps}, {"frames", frames}}};
        if (sound)
            tracks.append(QVariantMap{{"type", "audio"}, {"input", 0}, {"local", 1}, {"included", true},
                                      {"seconds", soundSeconds}});
        line.importSources({source(path)}, 0, tracks, Cuts::toVariant(cuts));
        line.player()->setView({}, {320, 240});
    }

    // Stands in for a window refreshing at 120 Hz.
    static void watch(Timeline &line, QList<Seen> &seen)
    {
        auto *refresh = new QTimer(&line);
        refresh->setTimerType(Qt::PreciseTimer);
        connect(refresh, &QTimer::timeout, &line, &Timeline::advance);
        connect(line.player(), &Player::frameChanged, &line, [&line, &seen] {
            auto *player = line.player();
            if (player->hasFrame())
                seen.append({number(player->frame(), false), number(player->frame(), true),
                             player->frameIndex(), line.position()});
        });
        refresh->start(8);
    }

    static void checkOrder(const QList<Seen> &seen)
    {
        for (int i = 0; i < seen.size(); ++i) {
            QCOMPARE(seen[i].number, int(seen[i].index));
            if (i) QVERIFY2(seen[i].index > seen[i - 1].index, qPrintable(QString::number(seen[i].index)));
        }
    }

private slots:
    void initTestCase()
    {
        if (QStandardPaths::findExecutable("ffmpeg").isEmpty()) QSKIP("FFmpeg unavailable");
        QVERIFY(m_dir.isValid());
        const QString picture = "color=black:s=320x240:r=30:d=4,format=yuv420p,geq=lum='16+13*if(lt(X,W/2),mod(N,16),floor(N/16))':cb=128:cr=128";
        const QStringList video{"-v", "error", "-f", "lavfi", "-i", picture};
        const QStringList codec{"-c:v", "ffv1", "-c:a", "pcm_s16le"};
        QCOMPARE(QProcess::execute("ffmpeg", video + codec + QStringList{clip("silent")}), 0);
        for (const auto &[name, length] : {std::pair{"sound", 4}, {"short", 1}})
            QCOMPARE(QProcess::execute("ffmpeg", video + QStringList{"-f", "lavfi", "-i",
                     QString("sine=f=440:d=%1").arg(length)} + codec + QStringList{clip(name)}), 0);
    }

    void showsEveryFrameOnTime_data()
    {
        QTest::addColumn<QString>("name");
        QTest::addColumn<bool>("sound");
        QTest::addColumn<double>("length");
        QTest::newRow("with sound") << "sound" << true << 4.;
        QTest::newRow("silent") << "silent" << false << 4.;
        QTest::newRow("sound ends first") << "short" << true << 1.;
    }
    void showsEveryFrameOnTime()
    {
        QFETCH(QString, name);
        QFETCH(bool, sound);
        QFETCH(double, length);
        Timeline line;
        load(line, clip(name), sound, length);
        QList<Seen> seen;
        watch(line, seen);
        line.togglePlayback();
        QTRY_VERIFY_WITH_TIMEOUT(!seen.isEmpty(), 5000);
        QElapsedTimer real;
        real.start();
        QTRY_VERIFY_WITH_TIMEOUT(!line.playing(), 6000);
        // Playback ran at normal speed, to the end, through the sound running out.
        QVERIFY2(qAbs(real.elapsed() - 4000) < 250, qPrintable(QString::number(real.elapsed())));
        QCOMPARE(line.position(), line.duration());
        checkOrder(seen);
        QVERIFY2(seen.size() >= frames * 0.95, qPrintable(QString::number(seen.size())));
        QCOMPARE(seen.last().number, frames - 1);
        // advance() moves the playhead after the frame, so compare with the following one.
        for (int i = 1; i < seen.size(); ++i)
            QVERIFY2(qAbs(seen[i].time - seen[i].index / fps) < 0.05, qPrintable(QString::number(seen[i].time)));
        QCOMPARE(line.player()->audio().underruns(), 0);
    }

    void skipsCuts_data()
    {
        QTest::addColumn<bool>("sound");
        QTest::addColumn<QList<int>>("limits");
        // Frame numbers where cuts start and end, in turn.
        const QList<int> few{0, 20, 50, 70}, end{40, 60, 100, 120};
        QTest::newRow("with sound") << true << few;
        QTest::newRow("silent") << false << few;
        QTest::newRow("up to the end") << true << end;
        // More ranges than one decoder takes on.
        QTest::newRow("many") << true << QList<int>{12, 17, 29, 34, 46, 51, 63, 68, 80, 85, 97, 102};
    }
    void skipsCuts()
    {
        QFETCH(bool, sound);
        QFETCH(QList<int>, limits);
        Ranges cuts;
        QList<int> wanted;
        for (int i = 0; i < limits.size(); i += 2) cuts.append({limits[i] / fps, limits[i + 1] / fps});
        for (int i = 0; i < frames; ++i)
            if (std::none_of(cuts.cbegin(), cuts.cend(), [i](const Range &cut) { return i + 0.5 > cut.from * fps && i + 0.5 < cut.to * fps; }))
                wanted.append(i);
        Timeline line;
        load(line, clip(sound ? "sound" : "silent"), sound, frames / fps, cuts);
        QList<Seen> seen;
        watch(line, seen);
        line.togglePlayback();
        QTRY_VERIFY_WITH_TIMEOUT(!seen.isEmpty(), 5000);
        QElapsedTimer real;
        real.start();
        QTRY_VERIFY_WITH_TIMEOUT(!line.playing(), 6000);
        QVERIFY2(qAbs(real.elapsed() - wanted.size() / fps * 1000) < 250, qPrintable(QString::number(real.elapsed())));
        // Every picture is the right one for its place, and the playhead is on it in the source.
        for (int i = 0; i < seen.size(); ++i) {
            QCOMPARE(seen[i].number, wanted.value(int(seen[i].index)));
            if (i) QVERIFY2(seen[i].index > seen[i - 1].index, qPrintable(QString::number(seen[i].index)));
        }
        QVERIFY2(seen.size() >= wanted.size() * 0.95, qPrintable(QString::number(seen.size())));
        QCOMPARE(seen.last().number, wanted.last());
        QCOMPARE(line.player()->audio().underruns(), 0);
        // It ends on a frame that stays, and Play starts over.
        QCOMPARE(line.cutAtPlayhead(), -1);
        seen.clear();
        line.togglePlayback();
        QTRY_VERIFY_WITH_TIMEOUT(!seen.isEmpty(), 5000);
        QCOMPARE(seen.first().number, wanted.first());
    }

    void playsOnFromInsideACut()
    {
        Timeline line;
        load(line, clip("sound"), true, frames / fps, {{30 / fps, 60 / fps}});
        QList<Seen> seen;
        watch(line, seen);
        line.seek(45 / fps);
        QCOMPARE(line.cutAtPlayhead(), 0);
        line.togglePlayback();
        QTRY_VERIFY_WITH_TIMEOUT(seen.size() > 3, 5000);
        QCOMPARE(seen.first().number, 60);
        // Resuming needs no new decoder after a cut either.
        line.pause();
        const auto shown = seen.size();
        QElapsedTimer wait;
        wait.start();
        line.togglePlayback();
        QTRY_VERIFY_WITH_TIMEOUT(seen.size() > shown, 2000);
        QVERIFY2(wait.elapsed() < 120, qPrintable(QString::number(wait.elapsed())));
        QCOMPARE(seen[shown].number, seen[shown - 1].number + 1);
    }

    // Holding an arrow key repeats about 30 times a second.
    void stepsWithoutWaiting()
    {
        Timeline line;
        load(line, clip("sound"), true);
        auto *player = line.player();
        line.seek(40 / fps);
        // The first step has nothing to go by. Later ones find their frame waiting.
        line.step(1);
        QTRY_COMPARE_WITH_TIMEOUT(player->hasFrame() ? number(player->frame(), false) : -1, 41, 3000);
        QVERIFY(player->holding());
        const auto walk = [&](int from, int direction, int steps) {
            for (int i = 1; i <= steps; ++i) {
                QTest::qWait(33);
                line.step(direction);
                QCOMPARE(line.frame(), from + direction * i);
                QElapsedTimer wait;
                wait.start();
                while (number(player->frame(), false) != from + direction * i && wait.elapsed() < 1000) QTest::qWait(1);
                QVERIFY2(wait.elapsed() < 50, qPrintable(QString("frame %1 took %2 ms").arg(from + direction * i).arg(wait.elapsed())));
            }
        };
        QTest::qWait(300);
        walk(41, 1, 30);
        walk(71, -1, 45);
        walk(26, 1, 5);
        // Edits apply to these frames as well.
        player->setView("negate", {320, 240});
        line.step(1);
        QTRY_COMPARE_WITH_TIMEOUT(number(player->frame(), true), 32, 3000);
        // The ends of the clip.
        line.seek(1 / fps);
        for (int i = 0; i < 3; ++i) line.step(-1);
        QCOMPARE(line.frame(), 0);
        QTRY_COMPARE_WITH_TIMEOUT(number(player->frame(), true), 0, 3000);
        // Anything else ends the walk.
        line.seek(2);
        QVERIFY(!player->holding());
    }

    void pauseResumesAtOnce()
    {
        Timeline line;
        load(line, clip("sound"), true);
        QList<Seen> seen;
        watch(line, seen);
        line.togglePlayback();
        QTRY_VERIFY_WITH_TIMEOUT(line.position() > 0.8, 5000);
        line.togglePlayback();
        const double at = line.position();
        const auto shown = seen.size();
        QTest::qWait(300);
        QCOMPARE(line.position(), at);
        QCOMPARE(seen.size(), shown);
        QCOMPARE(seen.last().index, line.frame());

        QElapsedTimer wait;
        wait.start();
        line.togglePlayback();
        QTRY_VERIFY_WITH_TIMEOUT(seen.size() > shown, 2000);
        QVERIFY2(wait.elapsed() < 120, qPrintable(QString::number(wait.elapsed())));
        QCOMPARE(seen[shown].index, seen[shown - 1].index + 1);
        QTest::qWait(400);
        line.pause();
        checkOrder(seen);
    }

    void playsFromTheSeekPoint()
    {
        Timeline line;
        load(line, clip("sound"), true);
        QList<Seen> seen;
        watch(line, seen);
        line.togglePlayback();
        QTRY_VERIFY_WITH_TIMEOUT(line.position() > 0.3, 5000);
        for (int target : {100, 45, 0}) {
            line.seek(target / fps);
            QVERIFY(!line.playing());
            seen.clear();
            line.togglePlayback();
            QTRY_VERIFY_WITH_TIMEOUT(seen.size() > 3, 5000);
            QCOMPARE(seen.first().number, target);
            checkOrder(seen);
        }
    }

    void editsWhilePlaying()
    {
        Timeline line;
        load(line, clip("sound"), true);
        QList<Seen> seen;
        watch(line, seen);
        line.togglePlayback();
        QTRY_VERIFY_WITH_TIMEOUT(line.position() > 0.6, 5000);
        line.player()->setView("negate", {320, 240});
        QTRY_VERIFY_WITH_TIMEOUT(line.position() > 2.5, 5000);
        line.pause();
        int first = -1;
        for (int i = 0; i < seen.size(); ++i) {
            const bool edited = seen[i].number != int(seen[i].index);
            if (edited && first < 0) first = i;
            QVERIFY(edited == (first >= 0));
            if (edited) QCOMPARE(seen[i].inverted, int(seen[i].index));
            // The old stream covers for the new one while that starts.
            if (i) QVERIFY2(seen[i].index - seen[i - 1].index <= 3, qPrintable(QString::number(seen[i].index)));
        }
        QVERIFY(first > 0);
        QCOMPARE(line.player()->stats().restarts, 1);
        QCOMPARE(line.player()->audio().underruns(), 0);

        // A filter FFmpeg rejects leaves the picture running and is not retried forever.
        line.togglePlayback();
        line.player()->setView("no_such_filter", {320, 240});
        const auto before = seen.size();
        QTRY_VERIFY_WITH_TIMEOUT(line.position() > 3.3, 5000);
        QVERIFY(seen.size() > before + 10);
        QCOMPARE(line.player()->stats().restarts, 1);
    }

    // The realtime filter limits FFmpeg to half speed, like a clip too heavy to decode.
    void slowDecoderWithoutSoundShowsAll()
    {
        Timeline line;
        load(line, clip("silent"), false);
        line.player()->setView("realtime=speed=0.5", {320, 240});
        QList<Seen> seen;
        watch(line, seen);
        line.togglePlayback();
        QTRY_VERIFY_WITH_TIMEOUT(line.position() > 1, 8000);
        line.pause();
        checkOrder(seen);
        QVERIFY2(line.player()->stats().dropped <= 1, qPrintable(QString::number(line.player()->stats().dropped)));
    }

    void slowDecoderKeepsSound()
    {
        Timeline line;
        load(line, clip("sound"), true);
        line.player()->setView("realtime=speed=0.5", {320, 240});
        QList<Seen> seen;
        watch(line, seen);
        line.togglePlayback();
        QTRY_VERIFY_WITH_TIMEOUT(!seen.isEmpty(), 5000);
        QElapsedTimer real;
        real.start();
        QTRY_VERIFY_WITH_TIMEOUT(line.position() > 3.5, 8000);
        QVERIFY2(qAbs(real.elapsed() - 3500) < 250, qPrintable(QString::number(real.elapsed())));
        line.pause();
        checkOrder(seen);
        QCOMPARE(line.player()->audio().underruns(), 0);
        // Video that falls a second behind skips ahead instead of drifting away.
        QVERIFY(line.player()->stats().restarts >= 1);
        QVERIFY2(line.player()->stats().worstLag < 1.6, qPrintable(QString::number(line.player()->stats().worstLag)));
    }

    // The owner renders by hand, so every sample can be checked.
    void volumeKeepsTheDecoder()
    {
        AudioPlayer audio(AudioPlayer::Manual);
        audio.open(clip("sound"), 1, 0);
        QTRY_VERIFY_WITH_TIMEOUT(audio.ready(), 5000);
        const auto block = [&audio] {
            QTest::qWait(5);
            std::vector<float> out(480 * 2);
            audio.render(out.data(), qsizetype(out.size()));
            return out;
        };
        const auto peak = [](const std::vector<float> &samples) {
            float most = 0;
            for (float s : samples) most = std::max(most, std::abs(s));
            return most;
        };
        QCOMPARE(peak(block()), 0.f);
        audio.play();
        block();
        const float full = peak(block());
        QVERIFY(full > 0.05f);
        std::vector<float> all;
        for (float volume : {0.5f, 0.25f, 0.f, 1.f}) {
            audio.setVolume(volume);
            const auto fade = block();
            all.insert(all.end(), fade.begin(), fade.end());
            const auto steady = block();
            all.insert(all.end(), steady.begin(), steady.end());
            QVERIFY(qAbs(peak(steady) - full * volume) < full * 0.02f);
        }
        // No clicks: a 440 Hz tone moves less than 6% of its peak between samples.
        for (size_t i = 2; i < all.size(); ++i)
            QVERIFY(std::abs(all[i] - all[i - 2]) < full * 0.08f);
        QCOMPARE(audio.underruns(), 0);
        // Every rendered sample counts as played, with none skipped or repeated.
        QVERIFY(qAbs(audio.position() - 10 * 0.01) < 0.011);
        audio.pause();
        block();
        QCOMPARE(peak(block()), 0.f);
    }
};

QTEST_GUILESS_MAIN(PlaybackTest)
#include "tst_playback.moc"
