#include "document.h"

#include <QSignalSpy>
#include <QTemporaryDir>
#include <QtTest>

class DocumentTest : public QObject
{
    Q_OBJECT

private slots:
    void readsSourcePixels()
    {
        Document document;
        const auto source = QUrl::fromLocalFile(QFINDTESTDATA("fixtures/sample.png"));
        document.open(source);
        QTRY_VERIFY_WITH_TIMEOUT(!document.loading(), 10000);
        QCOMPARE(document.source(), source);
        QCOMPARE(document.pixels(), QSize(640, 480));
        QCOMPARE(document.originalImage().pixelColor(0, 0), QImage(source.toLocalFile()).pixelColor(0, 0));

        const auto channels = document.channels();
        QCOMPARE(channels.size(), 4);
        for (const auto &channel : channels) {
            const auto bins = channel.toList();
            QCOMPARE(bins.size(), 256);
            int total = 0;
            for (const auto &bin : bins)
                total += bin.toInt();
            QCOMPARE(total, 640 * 480);
        }
    }

    void failedOpenPreservesSource()
    {
        Document document;
        const auto source = QUrl::fromLocalFile(QFINDTESTDATA("fixtures/sample.png"));
        document.open(source);
        QTRY_VERIFY_WITH_TIMEOUT(!document.loading(), 10000);
        QSignalSpy errors(&document, &Document::failed);
        document.open(source.resolved(QUrl("missing.png")));
        QTRY_VERIFY_WITH_TIMEOUT(!document.loading(), 10000);
        QCOMPARE(errors.count(), 1);
        QCOMPARE(document.source(), source);
        QCOMPARE(document.pixels(), QSize(640, 480));
    }

    void imageMetadata_data()
    {
        QTest::addColumn<QString>("format");
        for (const auto format : {"png", "jpeg", "webp", "tiff"})
            QTest::newRow(format) << QString(format);
    }

    void imageMetadata()
    {
        QFETCH(QString, format);
        if (QStandardPaths::findExecutable("ffmpeg").isEmpty() || QStandardPaths::findExecutable("exiv2").isEmpty())
            QSKIP("FFmpeg or Exiv2 unavailable");
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        Document document;
        document.open(QUrl::fromLocalFile(QFINDTESTDATA("fixtures/sample.png")));
        QTRY_VERIFY_WITH_TIMEOUT(!document.loading(), 10000);
        auto settings = document.exportDefaults();
        settings.insert(Media::changeFormat(settings, format));
        settings["metadata"] = QVariantList{
            QVariantMap{{"key", "title"}, {"value", "Sample's title"}},
            QVariantMap{{"key", "custom key"}, {"value", "Example"}}
        };
        QSignalSpy errors(&document, &Document::failed);
        const auto path = QUrl::fromLocalFile(dir.filePath("tagged." + format));
        document.save("", path, settings);
        QTRY_VERIFY_WITH_TIMEOUT(!document.busy(), 10000);
        QVERIFY2(errors.isEmpty(), qPrintable(errors.value(0).value(0).toString()));
        document.open(path);
        QTRY_VERIFY_WITH_TIMEOUT(!document.loading(), 10000);
        QCOMPARE(document.exportDefaults()["format"].toString(), format);
        const auto tags = document.exportDefaults().value("metadata").toList();
        QVariantMap fields;
        for (const auto &tag : tags)
            fields.insert(tag.toMap()["key"].toString(), tag.toMap()["value"]);
        QCOMPARE(fields.value("title").toString(), "Sample's title");
        QCOMPARE(fields.value("custom key").toString(), "Example");
    }

    void failedExportPreservesDestination()
    {
        if (QStandardPaths::findExecutable("ffmpeg").isEmpty())
            QSKIP("FFmpeg unavailable");
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        Document document;
        document.open(QUrl::fromLocalFile(QFINDTESTDATA("fixtures/sample.png")));
        QTRY_VERIFY_WITH_TIMEOUT(!document.loading(), 10000);
        const auto path = QUrl::fromLocalFile(dir.filePath("existing.png"));
        QFile output(path.toLocalFile());
        QVERIFY(output.open(QIODevice::WriteOnly));
        output.write("keep me");
        output.close();
        QSignalSpy errors(&document, &Document::failed);
        auto settings = document.exportDefaults();
        document.save("invalid_filter_name", path, settings);
        QTRY_VERIFY_WITH_TIMEOUT(!document.busy(), 10000);
        QCOMPARE(errors.count(), 1);
        settings["streams"] = QVariantList{};
        document.save("", path, settings);
        QCOMPARE(errors.count(), 2);
        QVERIFY(output.open(QIODevice::ReadOnly));
        QCOMPARE(output.readAll(), "keep me");
    }

    void protectsEverySource()
    {
        if (QStandardPaths::findExecutable("ffmpeg").isEmpty()) QSKIP("FFmpeg unavailable");
        QTemporaryDir dir;
        const auto first = QUrl::fromLocalFile(QFINDTESTDATA("fixtures/sample.png"));
        const auto second = QUrl::fromLocalFile(dir.filePath("second.png"));
        QVERIFY(QFile::copy(first.toLocalFile(), second.toLocalFile()));
        Document document;
        document.importFiles({first, second}, {});
        QTRY_VERIFY_WITH_TIMEOUT(!document.loading(), 10000);
        QCOMPARE(document.timeline()->rowCount(), 2);
        auto settings = document.exportDefaults();
        settings.insert(Media::changeFormat(settings, "png"));
        QSignalSpy errors(&document, &Document::failed);
        document.save("", second, settings);
        QCOMPARE(errors.count(), 1);
        QVERIFY(!document.busy());
        document.importFiles({first, QUrl::fromLocalFile(dir.filePath("missing.png"))}, settings);
        QTRY_VERIFY_WITH_TIMEOUT(!document.loading(), 10000);
        QCOMPARE(errors.count(), 2);
        QCOMPARE(document.timeline()->rowCount(), 2);
        QCOMPARE(document.source(), first);
    }

    void protectsInputFile()
    {
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        const auto path = dir.filePath("input.png");
        QVERIFY(QFile::copy(QFINDTESTDATA("fixtures/sample.png"), path));
        Document document;
        document.open(QUrl::fromLocalFile(path));
        QTRY_VERIFY_WITH_TIMEOUT(!document.loading(), 10000);
        QCOMPARE(document.suggestedPath("input.v2", "png").fileName(), "input.v2.png");
        QSignalSpy errors(&document, &Document::failed);
        document.save("", document.source(), document.exportDefaults());
        QCOMPARE(errors.count(), 1);
        QVERIFY(!document.busy());
    }
};

QTEST_GUILESS_MAIN(DocumentTest)
#include "tst_document.moc"
