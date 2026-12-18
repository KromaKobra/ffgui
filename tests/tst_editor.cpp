#include "document.h"
#include "preview.h"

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

    QQuickItem *visibleItem(const QString &name, QQuickItem *parent = nullptr)
    {
        if (!parent)
            parent = window->contentItem();
        for (auto *child : parent->childItems()) {
            if (!child->isVisible())
                continue;
            if (child->objectName() == name)
                return child;
            if (auto *found = visibleItem(name, child))
                return found;
        }
        return nullptr;
    }

    void press(const QString &name, double x = 0.5)
    {
        auto *item = visibleItem(name);
        QVERIFY2(item, qPrintable(name));
        QVERIFY2(item->isEnabled(), qPrintable(name));
        click(item->mapToScene({x * item->width(), item->height()/2}).toPoint());
    }

    QImage frame()
    {
        return visibleItem("imageFrame")->property("frame").value<QImage>();
    }

    void waitForPreview()
    {
        QCoreApplication::processEvents();
        auto *preview = doc->findChild<Preview *>();
        QVERIFY(preview);
        QTRY_VERIFY_WITH_TIMEOUT(!preview->rendering(), 10000);
        QVERIFY2(preview->error().isEmpty(), qPrintable(preview->error()));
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

    void init()
    {
        eval("doc.load(doc.sample())");
        QTest::qWait(50);
    }

    void cropAndHistory()
    {
        QVERIFY(eval("doc.tool === '' && !doc.dirty && doc.filters === ''").toBool());
        QVERIFY(!visibleItem("crop"));
        QVERIFY(!visibleItem("cropSection"));
        press("toolCrop");
        QVERIFY(visibleItem("crop"));
        QVERIFY(visibleItem("cropSection"));
        QVERIFY(!visibleItem("brightness"));
        const int x = eval("doc.draft.values.x").toInt();
        QTest::mousePress(window, Qt::LeftButton, {}, {530, 400});
        QTest::mouseMove(window, {550, 408});
        QTest::mouseMove(window, {580, 415});
        QTest::mouseRelease(window, Qt::LeftButton, {}, {580, 415});
        QVERIFY(eval("doc.draft.values.x").toInt() > x);
        press("ratio1:1");
        press("circle");
        QVERIFY(eval("doc.draft.values.w === doc.draft.values.h && doc.draft.values.circle").toBool());
        QVERIFY(eval("doc.cursor === 0 && !doc.dirty && doc.filters === ''").toBool());
        capture("crop");
        press("applyAction");
        QVERIFY(!visibleItem("crop"));
        QVERIFY(eval("doc.cursor === 1 && doc.dirty && doc.filters.startsWith('crop=')").toBool());
        QVERIFY(eval("doc.resultW === doc.resultH && doc.resultW < doc.pixels.width").toBool());
        const auto first = doc->property("filters");
        if (!QStandardPaths::findExecutable("ffmpeg").isEmpty()) {
            waitForPreview();
            capture("applied");
        }
        press("toolCrop");
        eval("doc.draft.move(1e5,1e5); doc.draft.resize(1e5,1e5)");
        QVERIFY(eval("doc.draft.values.x + doc.draft.values.w <= doc.resultW").toBool());
        QTest::keyClick(window, Qt::Key_Return, Qt::ControlModifier);
        QVERIFY(eval("doc.state.steps.length === 2 && doc.cursor === 2").toBool());
        eval("doc.restore(1)");
        QCOMPARE(doc->property("filters"), first);
        eval("doc.restore(0)");
        QVERIFY(eval("doc.canRedo && !doc.dirty && !doc.filters").toBool());
        eval("doc.restore(2)");
        QVERIFY(eval("doc.state.steps.length === 2").toBool());
    }

    void exclusiveTools()
    {
        press("toolCrop");
        press("ratio4:5");
        press("toolResize");
        QVERIFY(visibleItem("outW"));
        QVERIFY(!visibleItem("cropSection"));
        eval("doc.draft.output('outW', 420)");
        QVERIFY(eval("doc.displayW === 420 && doc.displayH === 315 && !doc.filters").toBool());
        press("cancelAction");
        QVERIFY(eval("doc.tool === '' && !doc.dirty").toBool());
        press("toolTransform");
        eval("doc.draft.update({turns: 1})");
        QVERIFY(eval("doc.displayW === doc.pixels.height && doc.resultW === doc.pixels.width").toBool());
        press("toolStraighten");
        press("angleSlider", 0.8);
        QVERIFY(eval("doc.previewFilters.startsWith('rotate=') && doc.filters === ''").toBool());
        QTest::keyClick(window, Qt::Key_Escape);
        QVERIFY(eval("doc.tool === '' && doc.cursor === 0 && !doc.previewFilters").toBool());
        press("toolExport");
        QVERIFY(!visibleItem("applyAction"));
        QVERIFY(!visibleItem("angleSlider"));
    }

    void liveAdjustments()
    {
        if (QStandardPaths::findExecutable("ffmpeg").isEmpty())
            QSKIP("FFmpeg unavailable");
        press("toolAdjustments");
        QVERIFY(!visibleItem("applyAction"));
        QVERIFY(!visibleItem("cropSection"));
        press("brightnessSlider", 0.6);
        const auto brightness = eval("doc.state.brightness").toNumber();
        QVERIFY(brightness > 0);
        press("toolColor");
        QVERIFY(!visibleItem("brightness"));
        press("grayscale");
        waitForPreview();
        const auto edited = frame();
        QVERIFY(edited != doc->originalImage());
        const auto pixel = edited.pixelColor(400, 400);
        QVERIFY(qAbs(pixel.red() - pixel.green()) < 3);
        press("toolCrop");
        QVERIFY(visibleItem("crop"));
        QCOMPARE(frame(), edited);
        press("toolAdjustments");
        QCOMPARE(visibleItem("brightness")->property("value").toDouble(), brightness);
        QVERIFY(eval("doc.filters.includes('hue=s=0') && !doc.filters.includes('crop')").toBool());
        press("comparison", 0.25);
        QCOMPARE(frame(), doc->originalImage());
        press("comparison", 0.75);
        QCOMPARE(frame(), edited);
        press("toolEyedropper");
        click({530, 400});
        QVERIFY(eval("doc.pickedColor.startsWith('#')").toBool());
        press("toolText");
        press("caption");
        QTest::keyClick(window, Qt::Key_A);
        QTest::keyClick(window, Qt::Key_B);
        press("toolAdjustments");
        QVERIFY(eval("doc.state.text === 'ab' && doc.history[doc.cursor].data.text === 'ab'").toBool());
        press("toolText");
        engine.globalObject().setProperty("caption", "She's here: [50%], today;");
        eval("doc.change('Caption', {text: caption})");
        waitForPreview();
        QVERIFY(frame() != edited);
        press("toolColor");
        QVERIFY(eval("doc.state.text.length && doc.state.grayscale").toBool());
        waitForPreview();
        capture("color");
    }

    void rapidSwitches()
    {
        if (QStandardPaths::findExecutable("ffmpeg").isEmpty())
            QSKIP("FFmpeg unavailable");
        eval("doc.selectTool('Straighten'); doc.draft.update({angle: 15}); doc.refreshPreview()");
        eval("doc.selectTool('Adjustments'); doc.update({brightness: 0.8}); doc.refreshPreview()");
        eval("doc.update({brightness: -0.8}); doc.refreshPreview(); doc.commit('Brightness')");
        waitForPreview();
        QVERIFY(frame().pixelColor(0,0).lightness() < 90);
        eval("doc.selectTool('Transform'); doc.draft.update({turns: 1}); doc.refreshPreview()");
        eval("doc.resetAll(); doc.refreshPreview()");
        QTest::qWait(350);
        QCOMPARE(frame(), doc->originalImage());
        QVERIFY(eval("!doc.filters && !doc.preview.hasFrame && !doc.preview.rendering").toBool());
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

    }

    void exportImage()
    {
        if (QStandardPaths::findExecutable("ffmpeg").isEmpty())
            QSKIP("ffmpeg unavailable");
        eval("doc.selectTool('Crop'); doc.draft.resize(600, 480); doc.draft.move(42, 30); doc.apply()");
        waitForPreview();
        QCOMPARE(frame().size(), QSize(600, 480));
        QCOMPARE(frame().pixelColor(10,10), doc->originalImage().pixelColor(52,40));
        eval("doc.selectTool('Transform'); doc.draft.update({turns: 1}); doc.apply()");
        eval("doc.selectTool('Resize'); doc.draft.output('outW', 320); doc.apply()");
        eval("doc.selectTool('Straighten'); doc.draft.update({angle: 3}); doc.apply()");
        eval("doc.change('Brightness', {brightness: 0.12})");
        waitForPreview();
        const auto result = frame();
        QCOMPARE(result.size(), QSize(320, 400));
        press("toolCrop");
        press("comparison", 0.25);
        QVERIFY(!visibleItem("crop"));
        QCOMPARE(frame(), doc->originalImage());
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
            QCOMPARE(QImageReader(path).size(), result.size());
            if (format == "png")
                QCOMPARE(QImage(path).convertToFormat(QImage::Format_RGB32), result.convertToFormat(QImage::Format_RGB32));
        }
    }
};

QTEST_MAIN(EditorTest)
#include "tst_editor.moc"
