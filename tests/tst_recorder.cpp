#include "media.h"
#include "recorder.h"

#include <QSignalSpy>
#include <QStandardPaths>
#include <QTemporaryDir>
#include <QtTest>

#include <csignal>

// Records FFmpeg's test tone in real time. No sound device is involved.
class RecorderTest : public QObject
{
    Q_OBJECT
    // A sine from FFmpeg peaks at an eighth of full scale.
    static constexpr double toneLevel = -18.06;

    static QStringList probe(const QString &path)
    {
        QProcess process;
        process.start("ffprobe", {"-v", "error", "-show_entries", "stream=codec_name,bits_per_raw_sample:format=duration",
                                  "-of", "default=nokey=1:noprint_wrappers=1", path});
        process.waitForFinished();
        return QString::fromUtf8(process.readAllStandardOutput()).split('\n', Qt::SkipEmptyParts);
    }
    static double lengthOf(const QUrl &file) { return probe(file.toLocalFile()).value(2).toDouble(); }
    static qint64 encoder(const Recorder &recorder) { return recorder.findChild<QProcess *>()->processId(); }
    static bool runs(qint64 pid) { return ::kill(pid_t(pid), 0) == 0; }
    static QStringList filesIn(const QTemporaryDir &dir) { return QDir(dir.path()).entryList(QDir::Files); }

private slots:
    void initTestCase()
    {
        QCOMPARE(qgetenv("FFGUI_AUDIO"), "null");
        if (QStandardPaths::findExecutable("ffmpeg").isEmpty() || QStandardPaths::findExecutable("ffprobe").isEmpty())
            QSKIP("FFmpeg or ffprobe unavailable");
    }

    void records()
    {
        QTemporaryDir dir;
        Recorder recorder;
        recorder.setFolder(dir.path());
        QSignalSpy finished(&recorder, &Recorder::finished), failed(&recorder, &Recorder::failed);
        recorder.start();
        QVERIFY(recorder.recording() && !recorder.heard());
        QCOMPARE(recorder.level(), -100.);
        QTRY_VERIFY(recorder.seconds() >= 1);
        QVERIFY(recorder.heard());
        QVERIFY2(qAbs(recorder.level() - toneLevel) < .1, qPrintable(QString::number(recorder.level())));
        recorder.stop();
        QVERIFY(recorder.recording() && recorder.stopping());
        QTRY_VERIFY(!recorder.recording());
        QVERIFY(!recorder.stopping());
        QCOMPARE(finished.count(), 1);
        QVERIFY2(failed.isEmpty(), qPrintable(failed.value(0).value(0).toString()));
        QCOMPARE(finished[0][0].toUrl(), recorder.file());
        const auto info = probe(recorder.file().toLocalFile());
        QCOMPARE(info.value(0), "flac");
        QCOMPARE(info.value(1), "24");
        QVERIFY2(qAbs(info.value(2).toDouble() - recorder.seconds()) < .1, qPrintable(info.value(2)));
    }

    void silence()
    {
        QTemporaryDir dir;
        Recorder recorder;
        recorder.setFolder(dir.path());
        recorder.setDevice("silence");
        recorder.start();
        QTRY_VERIFY(recorder.seconds() >= .5);
        QCOMPARE(recorder.level(), -100.);
        QVERIFY(!recorder.heard());
        QCOMPARE(recorder.quiet(), recorder.seconds());
        recorder.stop();
        QTRY_VERIFY(!recorder.recording());
        QVERIFY(lengthOf(recorder.file()) >= .5);
    }

    void namesNewFiles()
    {
        QTemporaryDir dir;
        const QDateTime time({2026, 12, 31}, {14, 5, 9});
        for (const auto &name : {"Recording 2026-12-31 14.05.09.flac", "Recording 2026-12-31 14.05.09 (2).flac",
                                 "Recording 2026-12-31 14.05.09 (3).flac"}) {
            const auto path = Recorder::pathFor(dir.path(), time);
            QCOMPARE(path, dir.filePath(name));
            QFile file(path);
            QVERIFY(file.open(QIODevice::WriteOnly));
        }
    }

    void listsDevices()
    {
        Recorder recorder;
        recorder.setOutputs({{"a", "Speakers"}, {"b", "Headphones", true}});
        const auto devices = recorder.devices();
        QCOMPARE(devices.size(), 3);
        QCOMPARE(devices[0].toMap(), QVariantMap({{"text", "System default (Headphones)"}, {"value", ""}}));
        QCOMPARE(devices[1].toMap(), QVariantMap({{"text", "Speakers"}, {"value", "a"}}));
        // The choice waits for a device to come back.
        recorder.setDevice("a");
        recorder.setOutputs({{"b", "Headphones", true}});
        QCOMPARE(recorder.device(), "a");
        QCOMPARE(recorder.devices().last().toMap(), QVariantMap({{"text", "Speakers (not available)"}, {"value", "a"}}));
        recorder.setOutputs({{"a", "Speakers"}, {"b", "Headphones", true}});
        QCOMPARE(recorder.devices(), devices);
        recorder.setOutputs({});
        QVERIFY(recorder.devices().isEmpty());
    }

    // PipeWire would go on with another device.
    void deviceDisappears()
    {
        QTemporaryDir dir;
        Recorder recorder;
        recorder.setFolder(dir.path());
        recorder.setOutputs({{"a", "Speakers", true}, {"b", "Headphones"}});
        recorder.setDevice("b");
        QSignalSpy finished(&recorder, &Recorder::finished), failed(&recorder, &Recorder::failed);
        recorder.start();
        QTRY_VERIFY(recorder.seconds() >= .5);
        recorder.setOutputs({{"a", "Speakers", true}, {"b", "Headphones"}, {"c", "Television"}});
        QVERIFY(!recorder.stopping());
        recorder.setOutputs({{"a", "Speakers", true}});
        QTRY_VERIFY(!recorder.recording());
        QCOMPARE(finished.count(), 1);
        QVERIFY(lengthOf(recorder.file()) >= .5);
        QCOMPARE(failed.count(), 1);
        QVERIFY(failed[0][0].toString().contains("Headphones"));
        QVERIFY(failed[0][0].toString().contains("kept"));
        // The next recording must not quietly use another device either.
        QCOMPARE(recorder.device(), "b");
        recorder.start();
        QVERIFY(!recorder.recording());
        QCOMPARE(failed.count(), 2);
        QVERIFY(failed[1][0].toString().contains("Headphones"));
        QCOMPARE(filesIn(dir).size(), 1);
    }

    void defaultChanges()
    {
        QTemporaryDir dir;
        Recorder recorder;
        recorder.setFolder(dir.path());
        recorder.setOutputs({{"a", "Speakers", true}});
        recorder.start();
        QCOMPARE(recorder.source(), "Speakers");
        recorder.setOutputs({{"a", "Speakers"}, {"b", "Headphones", true}});
        QVERIFY(recorder.recording() && !recorder.stopping());
        QCOMPARE(recorder.source(), "Speakers");
    }

    void soundStops()
    {
        QTemporaryDir dir;
        Recorder recorder;
        recorder.setFolder(dir.path());
        recorder.setDevice("pause");
        recorder.start();
        QTRY_VERIFY(recorder.heard());
        QCOMPARE(recorder.quiet(), 0.);
        QTRY_VERIFY(recorder.seconds() >= 1.5);
        QVERIFY(recorder.heard());
        QVERIFY2(qAbs(recorder.quiet() - (recorder.seconds() - 1)) < .06, qPrintable(QString::number(recorder.quiet())));
    }

    void explainsErrors_data()
    {
        QTest::addColumn<QString>("log");
        QTest::addColumn<QString>("reason");
        QTest::newRow("full disk") << "[aost#0:0/flac @ 0x55aad6cab800] Error submitting a packet to the muxer: No space left on device\n"
                                      "[out#0/flac @ 0x55aad6c9f2c0] Error muxing a packet\n" << "The disk is full.";
        QTest::newRow("lost device") << "[in#0/pulse @ 0x562db26a8dc0] Error during demuxing: Generic error in an external library\n"
                                     << "Speakers is no longer available.";
        QTest::newRow("other") << "[in#0 @ 0x5639857f0dc0] [x @ 0x1] Unknown trouble.\nMore lines\n" << "FFmpeg reported: Unknown trouble.";
        QTest::newRow("nothing") << "" << "The recording ended unexpectedly.";
    }

    void explainsErrors()
    {
        QFETCH(QString, log);
        QTEST(Recorder::explain(log, "Speakers"), "reason");
    }

    void missingEncoder()
    {
        QTemporaryDir dir;
        Recorder recorder;
        recorder.setFolder(dir.path());
        QSignalSpy finished(&recorder, &Recorder::finished), failed(&recorder, &Recorder::failed);
        const auto path = qgetenv("PATH");
        qputenv("PATH", "/nonexistent");
        recorder.start();
        QTRY_VERIFY_WITH_TIMEOUT(!recorder.recording(), 2000);
        qputenv("PATH", path);
        QCOMPARE(failed.count(), 1);
        QVERIFY(failed[0][0].toString().contains("PATH"));
        QVERIFY(finished.isEmpty() && filesIn(dir).isEmpty());
    }

    // Two windows of the app, for example.
    void sameMoment()
    {
        QTemporaryDir dir;
        Recorder one, two;
        for (auto *recorder : {&one, &two}) {
            recorder->setFolder(dir.path());
            recorder->start();
        }
        QTRY_VERIFY(one.seconds() >= .3 && two.seconds() >= .3);
        one.stop();
        two.stop();
        QTRY_VERIFY(!one.recording() && !two.recording());
        QVERIFY(one.file() != two.file());
        QCOMPARE(filesIn(dir).size(), 2);
        QVERIFY(lengthOf(one.file()) >= .3 && lengthOf(two.file()) >= .3);
    }

    void killedBeforeSound()
    {
        QTemporaryDir dir;
        Recorder recorder;
        recorder.setFolder(dir.path());
        QSignalSpy failed(&recorder, &Recorder::failed);
        recorder.start();
        QVERIFY(recorder.findChild<QProcess *>()->waitForStarted());
        ::kill(pid_t(encoder(recorder)), SIGKILL);
        QTRY_VERIFY(!recorder.recording());
        QCOMPARE(failed.count(), 1);
        QVERIFY(!failed[0][0].toString().contains("kept"));
        QVERIFY(filesIn(dir).isEmpty());
    }

    void refusesMissingDevice()
    {
        QTemporaryDir dir;
        Recorder recorder;
        recorder.setFolder(dir.path());
        QSignalSpy failed(&recorder, &Recorder::failed);
        recorder.setOutputs({});
        recorder.start();
        QCOMPARE(failed.count(), 1);
        QVERIFY(!recorder.recording());
        recorder.setOutputs({{"a", "Speakers", true}});
        recorder.setDevice("gone");
        recorder.start();
        QCOMPARE(failed.count(), 2);
        QVERIFY(!recorder.recording());
        QVERIFY(filesIn(dir).isEmpty());
    }

    void folderNotWritable()
    {
        QTemporaryDir dir;
        QFile file(dir.filePath("file"));
        QVERIFY(file.open(QIODevice::WriteOnly));
        file.close();
        Recorder recorder;
        recorder.setFolder(file.fileName());
        QSignalSpy finished(&recorder, &Recorder::finished), failed(&recorder, &Recorder::failed);
        recorder.start();
        QTRY_COMPARE(failed.count(), 1);
        QVERIFY(failed[0][0].toString().contains(file.fileName()));
        QVERIFY(!recorder.recording());
        recorder.setFolder(dir.filePath("new/folder"));
        recorder.start();
        QTRY_VERIFY(recorder.seconds() > 0);
        recorder.stop();
        QTRY_VERIFY(!recorder.recording());
        QCOMPARE(finished.count(), 1);
        QCOMPARE(failed.count(), 1);
    }

    void stoppedAtOnce()
    {
        QTemporaryDir dir;
        Recorder recorder;
        recorder.setFolder(dir.path());
        QSignalSpy finished(&recorder, &Recorder::finished), failed(&recorder, &Recorder::failed);
        recorder.start();
        recorder.stop();
        QTRY_VERIFY(!recorder.recording());
        // Whether anything was captured is up to timing. Either way there is one clear answer.
        QCOMPARE(finished.count() + failed.count(), 1);
        QCOMPARE(filesIn(dir).size(), finished.count());
    }

    void killedEncoder()
    {
        QTemporaryDir dir;
        Recorder recorder;
        recorder.setFolder(dir.path());
        QSignalSpy finished(&recorder, &Recorder::finished), failed(&recorder, &Recorder::failed);
        recorder.start();
        QTRY_VERIFY(recorder.seconds() >= 1);
        ::kill(pid_t(encoder(recorder)), SIGKILL);
        QTRY_VERIFY(!recorder.recording());
        QCOMPARE(finished.count(), 1);
        QCOMPARE(failed.count(), 1);
        const auto source = Media::read(recorder.file());
        QVERIFY2(source.error.isEmpty(), qPrintable(source.error));
        QVERIFY(source.defaults["streams"].toList().value(0).toMap()["seconds"].toDouble() > .5);
    }

    void hungEncoder()
    {
        QTemporaryDir dir;
        Recorder recorder;
        recorder.setFolder(dir.path());
        QSignalSpy finished(&recorder, &Recorder::finished), failed(&recorder, &Recorder::failed);
        recorder.start();
        QTRY_VERIFY(recorder.seconds() >= .5);
        ::kill(pid_t(encoder(recorder)), SIGSTOP);
        recorder.stop();
        QTRY_VERIFY_WITH_TIMEOUT(!recorder.recording(), 8000);
        QCOMPARE(finished.count(), 1);
        QVERIFY(failed.isEmpty());
    }

    void closing()
    {
        QTemporaryDir dir;
        qint64 pid = 0;
        {
            Recorder recorder;
            recorder.setFolder(dir.path());
            recorder.start();
            QTRY_VERIFY(recorder.seconds() >= .5);
            pid = encoder(recorder);
            QVERIFY(runs(pid));
        }
        QVERIFY(!runs(pid));
        QCOMPARE(filesIn(dir).size(), 1);
        QVERIFY(lengthOf(QUrl::fromLocalFile(dir.filePath(filesIn(dir)[0]))) >= .5);
    }

    // FFmpeg would record for ever if nobody told it that FFgui is gone.
    void appCrash()
    {
        QTemporaryDir dir;
        QProcess app;
        app.start(QCoreApplication::applicationFilePath(), {"--child", dir.path()});
        QTRY_VERIFY_WITH_TIMEOUT(app.canReadLine(), 5000);
        const auto pid = app.readLine().trimmed().toLongLong();
        QVERIFY(pid > 0 && runs(pid));
        app.kill();
        QVERIFY(app.waitForFinished());
        QTRY_VERIFY_WITH_TIMEOUT(!runs(pid), 2000);
        QCOMPARE(filesIn(dir).size(), 1);
        QVERIFY(lengthOf(QUrl::fromLocalFile(dir.filePath(filesIn(dir)[0]))) >= .5);
    }
};

// Stands in for an app that crashes while recording.
static int recordUntilKilled(QCoreApplication &app, const QString &folder)
{
    Recorder recorder;
    recorder.setFolder(folder);
    QObject::connect(&recorder, &Recorder::progressed, &app, [&recorder, told = false]() mutable {
        if (told || recorder.seconds() < .5) return;
        told = true;
        QTextStream(stdout) << recorder.findChild<QProcess *>()->processId() << Qt::endl;
    });
    recorder.start();
    return app.exec();
}

int main(int argc, char *argv[])
{
    QCoreApplication app(argc, argv);
    if (argc == 3 && qstrcmp(argv[1], "--child") == 0) return recordUntilKilled(app, argv[2]);
    RecorderTest test;
    return QTest::qExec(&test, argc, argv);
}

#include "tst_recorder.moc"
