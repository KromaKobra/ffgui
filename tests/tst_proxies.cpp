#include "exportplan.h"
#include "media.h"
#include "preview.h"
#include "timeline.h"

#include <QDir>
#include <QSignalSpy>
#include <QStandardPaths>
#include <QTemporaryDir>
#include <QtTest>

#include <cmath>

class ProxiesTest : public QObject
{
    Q_OBJECT
    QTemporaryDir m_dir;
    QString m_clip;

    // Every test starts with an empty cache of its own.
    void useCache(const QString &name) { qputenv("XDG_CACHE_HOME", m_dir.filePath(name).toLocal8Bit()); }

    QList<Proxies::Clip> clips() const { return {{m_clip, 0, 25, 2, {1920, 1080}}}; }

    static QStringList files() { return QDir(Proxies::directory()).entryList(QDir::Files); }

    void build(Proxies &proxies)
    {
        proxies.setAssumeSlow(true);
        QSignalSpy ready(&proxies, &Proxies::ready);
        proxies.setClips(clips());
        QTRY_COMPARE_WITH_TIMEOUT(ready.count(), 1, 8000);
    }

    QString readyProxy()
    {
        useCache("edits");
        if (Proxies::find(m_clip, 0).isEmpty()) {
            Proxies proxies;
            build(proxies);
        }
        return Proxies::find(m_clip, 0);
    }

    // Average difference per channel, from 0 to 255.
    static double difference(const QImage &a, const QImage &b)
    {
        const auto x = a.scaled(64, 36, Qt::IgnoreAspectRatio, Qt::SmoothTransformation).convertToFormat(QImage::Format_RGB32);
        const auto y = b.scaled(64, 36, Qt::IgnoreAspectRatio, Qt::SmoothTransformation).convertToFormat(QImage::Format_RGB32);
        double sum = 0;
        for (int row = 0; row < 36; ++row)
            for (int col = 0; col < 64; ++col) {
                const auto p = x.pixel(col, row), q = y.pixel(col, row);
                sum += std::abs(qRed(p) - qRed(q)) + std::abs(qGreen(p) - qGreen(q)) + std::abs(qBlue(p) - qBlue(q));
            }
        return sum / (3 * 36 * 64);
    }

private slots:
    void initTestCase()
    {
        if (QStandardPaths::findExecutable("ffmpeg").isEmpty()) QSKIP("FFmpeg unavailable");
        m_clip = m_dir.filePath("clip.mkv");
        QCOMPARE(QProcess::execute("ffmpeg", {"-v", "error", "-f", "lavfi", "-i", "testsrc2=s=1920x1080:r=25:d=2",
                 "-c:v", "mpeg4", "-q:v", "2", m_clip}), 0);
    }

    void fastAndSmallClipsNeedNone()
    {
        useCache("fast");
        Proxies proxies;
        proxies.setMinimumSpeed(0.05);
        auto small = clips();
        small[0].pixels = {1280, 720};
        proxies.setClips(small);
        proxies.setClips(clips());
        QTest::qWait(1500);
        QCOMPARE(proxies.progress(), -1);
        QVERIFY(files().isEmpty());
    }

    void slowClipGetsOne()
    {
        useCache("slow");
        {
            Proxies proxies;
            QSignalSpy progress(&proxies, &Proxies::progressChanged);
            build(proxies);
            QVERIFY(progress.count() >= 2);
            QCOMPARE(proxies.progress(), -1);
        }
        const auto proxy = Proxies::find(m_clip, 0);
        QVERIFY(!proxy.isEmpty());
        QCOMPARE(files().size(), 1);
        const auto copy = Media::read(QUrl::fromLocalFile(proxy));
        QCOMPARE(copy.image.size(), QSize(1280, 720));
        const auto stream = copy.defaults.value("streams").toList().first().toMap();
        QCOMPARE(stream.value("rate").toDouble(), 25.);
        QVERIFY(qAbs(stream.value("seconds").toDouble() - 2) < 0.05);

        // A changed file never matches its old proxy.
        QFile file(m_clip);
        QVERIFY(file.open(QIODevice::ReadWrite));
        const auto before = file.fileTime(QFileDevice::FileModificationTime);
        QVERIFY(file.setFileTime(before.addSecs(5), QFileDevice::FileModificationTime));
        QVERIFY(Proxies::find(m_clip, 0).isEmpty());
        QVERIFY(file.setFileTime(before, QFileDevice::FileModificationTime));
        QCOMPARE(Proxies::find(m_clip, 0), proxy);
        QVERIFY(Proxies::find(m_clip, 1).isEmpty());
    }

    void interruptedBuildLeavesNothing()
    {
        useCache("interrupted");
        for (const bool quit : {true, false}) {
            auto proxies = std::make_unique<Proxies>();
            proxies->setAssumeSlow(true);
            proxies->setClips(clips());
            QTRY_VERIFY_WITH_TIMEOUT(proxies->progress() >= 0, 5000);
            QTRY_VERIFY_WITH_TIMEOUT(!files().isEmpty(), 5000);
            if (quit) proxies.reset();
            else proxies->setClips({});
            QVERIFY2(files().isEmpty(), qPrintable(files().join(' ')));
        }
        // Left behind by a crash, and by another window that is still writing.
        const auto leave = [](const QString &name, int age) {
            QFile file(Proxies::directory() + "/" + name);
            QVERIFY(file.open(QIODevice::WriteOnly));
            QVERIFY(file.setFileTime(QDateTime::currentDateTime().addSecs(-age), QFileDevice::FileModificationTime));
        };
        leave("old.mkv.1.part", 3600);
        leave("live.mkv.2.part", 5);
        Proxies proxies;
        QCOMPARE(files(), QStringList{"live.mkv.2.part"});
    }

    void cacheStaysWithinItsLimit()
    {
        useCache("limit");
        QVERIFY(QDir().mkpath(Proxies::directory()));
        for (int i = 0; i < 4; ++i) {
            QFile file(Proxies::directory() + QString("/%1.mkv").arg(i));
            QVERIFY(file.open(QIODevice::WriteOnly));
            QVERIFY(file.resize(1 << 20));
            // Number 2 is the oldest, then 0, 1 and 3.
            const int age = QList<int>{300, 200, 400, 100}[i];
            QVERIFY(file.setFileTime(QDateTime::currentDateTime().addSecs(-age), QFileDevice::FileModificationTime));
        }
        Proxies proxies;
        proxies.setLimit(5 << 19);
        proxies.trim();
        QCOMPARE(files(), (QStringList{"1.mkv", "3.mkv"}));

        // The proxy of an open clip survives any limit.
        proxies.setLimit(1 << 30);
        build(proxies);
        proxies.setLimit(1);
        proxies.trim();
        QCOMPARE(files(), QStringList{QFileInfo(Proxies::find(m_clip, 0)).fileName()});
        proxies.setClips({});
        proxies.trim();
        QVERIFY(files().isEmpty());
    }

    void editsMatchTheOriginal_data()
    {
        QTest::addColumn<QString>("filters");
        QTest::addColumn<QSize>("size");
        QTest::newRow("plain") << QString() << QSize(1920, 1080);
        QTest::newRow("crop") << "crop=800:600:1000:300:exact=1,eq=contrast=1.3" << QSize(800, 600);
        QTest::newRow("turn") << "transpose=clock,hflip" << QSize(1080, 1920);
    }
    void editsMatchTheOriginal()
    {
        QFETCH(QString, filters);
        QFETCH(QSize, size);
        const auto proxy = readyProxy();
        QVERIFY(!proxy.isEmpty());

        // Playback reads the proxy.
        Player player;
        player.setView(filters, size);
        player.start(0.8, {m_clip, 0, 25, 2, {1920, 1080}, proxy}, {});
        QTRY_VERIFY_WITH_TIMEOUT((player.advance(), player.hasFrame()), 5000);
        QCOMPARE(player.frameIndex(), 20);
        const auto played = player.frame();
        player.pause();

        // A still shows the proxy first, then the original.
        Preview preview;
        QList<QImage> stills;
        connect(&preview, &Preview::frameChanged, this, [&] { if (preview.hasFrame()) stills.append(preview.frame()); });
        preview.request(QUrl::fromLocalFile(m_clip), filters, size, "edit", 0, 19.75 / 25, proxy, {1920, 1080});
        QTRY_VERIFY_WITH_TIMEOUT(!preview.rendering(), 10000);
        QVERIFY2(preview.error().isEmpty(), qPrintable(preview.error()));
        QCOMPARE(stills.size(), 2);
        QCOMPARE(stills[1].size(), size);
        QVERIFY2(difference(stills[0], stills[1]) < 4, qPrintable(QString::number(difference(stills[0], stills[1]))));
        QVERIFY2(difference(played, stills[1]) < 4, qPrintable(QString::number(difference(played, stills[1]))));
    }

    void newerRequestReplacesTheOriginal()
    {
        const auto proxy = readyProxy();
        QVERIFY(!proxy.isEmpty());
        Preview preview;
        const auto ask = [&](int frame) {
            preview.request(QUrl::fromLocalFile(m_clip), {}, {1920, 1080}, "edit", 0, (frame - 0.25) / 25, proxy, {1920, 1080});
        };
        for (int frame = 5; frame < 45; frame += 4) {
            ask(frame);
            QTest::qWait(15);
        }
        // Going back to an earlier request must not report the stopped job as an error.
        ask(5);
        ask(9);
        ask(5);
        QTRY_VERIFY_WITH_TIMEOUT(!preview.rendering(), 10000);
        QVERIFY2(preview.error().isEmpty(), qPrintable(preview.error()));
        QCOMPARE(preview.frame().size(), QSize(1920, 1080));
    }

    void timelineUsesItWithoutExportingIt()
    {
        useCache("timeline");
        const auto source = Media::read(QUrl::fromLocalFile(m_clip));
        const auto settings = Media::append({}, source, 0);
        Timeline line;
        line.proxies()->setAssumeSlow(true);
        line.importSources({source}, 0, settings.value("streams").toList());
        line.player()->setView({}, {1920, 1080});
        QCOMPARE(line.visualProxy(), QString());

        // Playback that starts on the original moves to the proxy when it is ready.
        QTimer refresh;
        connect(&refresh, &QTimer::timeout, &line, &Timeline::advance);
        refresh.start(8);
        line.togglePlayback();
        QTRY_VERIFY_WITH_TIMEOUT(!line.visualProxy().isEmpty(), 8000);
        line.seek(0);
        line.togglePlayback();
        QTRY_VERIFY_WITH_TIMEOUT(line.position() > 0.5, 5000);
        QCOMPARE(line.player()->stats().dropped, 0);
        const auto args = Media::exportPlan({QUrl::fromLocalFile(m_clip)}, {}, settings).arguments;
        QVERIFY(args.contains(m_clip));
        QVERIFY(!args.join(' ').contains(Proxies::directory()));
    }
};

QTEST_GUILESS_MAIN(ProxiesTest)
#include "tst_proxies.moc"
