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
        QVERIFY(document.open(source));
        QCOMPARE(document.source(), source);
        QCOMPARE(document.pixels(), QSize(640, 480));
        QVERIFY(document.sampleColor(-1, 0).isEmpty());
        QCOMPARE(document.sampleColor(0, 0), QImage(source.toLocalFile()).pixelColor(0, 0).name().toUpper());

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
        QVERIFY(document.open(source));
        QSignalSpy errors(&document, &Document::failed);
        QVERIFY(!document.open(source.resolved(QUrl("missing.png"))));
        QCOMPARE(errors.count(), 1);
        QCOMPARE(document.source(), source);
        QCOMPARE(document.pixels(), QSize(640, 480));
    }

    void protectsInputFile()
    {
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        const auto path = dir.filePath("input.png");
        QVERIFY(QFile::copy(QFINDTESTDATA("fixtures/sample.png"), path));
        Document document;
        QVERIFY(document.open(QUrl::fromLocalFile(path)));
        QCOMPARE(document.suggestedPath("input.png", "png").fileName(), "input-edited.png");
        QSignalSpy errors(&document, &Document::failed);
        document.save("", document.source(), "png");
        QCOMPARE(errors.count(), 1);
        QVERIFY(!document.busy());
    }
};

QTEST_GUILESS_MAIN(DocumentTest)
#include "tst_document.moc"
