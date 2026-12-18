#include "document.h"
#include <QImageReader>

#include <QQmlApplicationEngine>
#include <QQuickItem>
#include <QQuickWindow>
#include <QStandardPaths>
#include <QTemporaryDir>
#include <QtTest>

class EditorTest : public QObject
{
    Q_OBJECT
    QQmlApplicationEngine engine;
    QQuickWindow *window = nullptr;
    Document *doc = nullptr;

    QJSValue eval(const QString &expression)
    {
        const auto result = engine.evaluate(expression);
        if (result.isError())
            QTest::qFail(qPrintable(result.toString()), __FILE__, __LINE__);
        return result;
    }

    void click(QPoint at)
    {
        QTest::mouseClick(window, Qt::LeftButton, {}, at);
        QTest::qWait(180);
    }

    void capture(const QString &name)
    {
        if (qEnvironmentVariableIsSet("FFGUI_SCREENSHOTS"))
            QVERIFY(window->grabWindow().save(name + ".png"));
    }

private slots:
    void initTestCase()
    {
        engine.loadFromModule("FFgui", "Main");
        QVERIFY(!engine.rootObjects().isEmpty());
        window = qobject_cast<QQuickWindow *>(engine.rootObjects().first());
        QVERIFY(window);
        QVERIFY(QTest::qWaitForWindowExposed(window));
        doc = window->findChild<Document *>("document");
        QVERIFY(doc);
        auto dock = window->findChild<QObject *>("dock");
        QVERIFY(dock);
        engine.globalObject().setProperty("doc", engine.newQObject(doc));
        engine.globalObject().setProperty("dock", engine.newQObject(dock));
        QTest::qWait(300);
        capture("editor");
    }

    void cropAndHistory()
    {
        QVERIFY(doc->pixels().isValid());
        QCOMPARE(doc->channels().size(), 4);
        const int x = eval("doc.state.x").toInt();
        QTest::mousePress(window, Qt::LeftButton, {}, {530, 400});
        QTest::mouseMove(window, {550, 408});
        QTest::mouseMove(window, {580, 415});
        QTest::mouseRelease(window, Qt::LeftButton, {}, {580, 415});
        QVERIFY(eval("doc.state.x").toInt() > x);
        QCOMPARE(eval("doc.cursor").toInt(), 1);
        eval("doc.restore(0)");
        QCOMPARE(eval("doc.state.x").toInt(), x);
        QVERIFY(eval("doc.canRedo").toBool());
        click({1160, 309});
        QVERIFY(!eval("doc.state.circle").toBool());
        QVERIFY(!eval("doc.canRedo").toBool());
        click({1214, 180});
        QCOMPARE(eval("doc.state.aspect").toString(), "4:5");
        QVERIFY(eval("Math.abs(doc.state.w - doc.state.h * 0.8) < 1").toBool());
    }

    void inspector()
    {
        auto section = window->findChild<QQuickItem *>("cropSection");
        QVERIFY(section);
        click({1060,154});
        QVERIFY(!section->property("expanded").toBool());
        click({1060,154});
        QVERIFY(section->property("expanded").toBool());
        // Changing the angle from the slider updates the dial and command.
        click({1260,272});
        QVERIFY(eval("doc.state.angle !== 0 && doc.filters.includes('rotate=')").toBool());
        click({1313,272});
        QCOMPARE(eval("doc.state.angle").toInt(), 0);
        click({1035,523});
        QVERIFY(!eval("doc.state.crop").toBool());
        click({1322,523});
        QVERIFY(eval("doc.state.crop").toBool());
        eval("doc.move(1e5, 1e5); doc.resize(1e5, 1e5)");
        QVERIFY(eval("doc.state.x + doc.state.w <= doc.pixels.width && doc.state.y + doc.state.h <= doc.pixels.height").toBool());
        eval("doc.commit('Bounds')");
    }

    void panels()
    {
        click({161, 83});
        QVERIFY(eval("dock.panel('histogram').isCurrent").toBool());
        click({1113, 83});
        QVERIFY(eval("dock.panel('history').isCurrent").toBool());
        capture("panels");
        eval("dock.closePanel('history')");
        QVERIFY(!eval("dock.panel('history').isOpen").toBool());
        eval("dock.openPanel('history')");
        QVERIFY(eval("dock.panel('history').isOpen").toBool());
        eval("dock.popOut('history')");
        QTest::qWait(200);
        QVERIFY(eval("dock.panel('history').isPoppedOut").toBool());
        eval("dock.resetLayout()");
        QTest::qWait(250);
        QVERIFY(eval("dock.panel('inspector').isCurrent && dock.panel('viewport').isCurrent").toBool());
        QVERIFY(!eval("dock.panel('history').isPoppedOut").toBool());
        window->resize(870, 550);
        QTest::qWait(200);
        click({20, 235});
        QCOMPARE(eval("doc.tool").toString(), "Adjustments");
        capture("compact");
        window->resize(1344,756);
        eval("doc.load(doc.sample(), true)");
    }

    void exportImage()
    {
        if (QStandardPaths::findExecutable("ffmpeg").isEmpty())
            QSKIP("ffmpeg unavailable");
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        QSignalSpy saved(doc, &Document::saved);
        QSignalSpy errors(doc, &Document::failed);
        for (const QString format : {"png", "jpg", "webp"}) {
            const auto path = dir.filePath("photo's export." + format);
            doc->save(doc->property("filters").toString(), QUrl::fromLocalFile(path), format);
            QTRY_VERIFY_WITH_TIMEOUT(!doc->busy(), 10000);
            QVERIFY2(errors.isEmpty(), qPrintable(errors.value(0).value(0).toString()));
            QCOMPARE(saved.count(), 1);
            saved.clear();
            QCOMPARE(QImageReader(path).size(), QSize(1080,1080));
        }
        doc->save("", doc->source(), "png");
        QCOMPARE(errors.count(), 1);
        QVERIFY(!doc->busy());
    }
};

QTEST_MAIN(EditorTest)
#include "tests.moc"
