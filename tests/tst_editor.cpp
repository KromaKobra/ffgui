#include "document.h"
#include "media.h"
#include "preview.h"
#include "recorder.h"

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
    Recorder *recorder = nullptr;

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

    // Finds a visible item by its text, such as a dock tab title.
    QQuickItem *visibleText(const QString &text, QQuickItem *parent = nullptr)
    {
        if (!parent)
            parent = window->contentItem();
        for (auto *child : parent->childItems()) {
            if (!child->isVisible())
                continue;
            if (child->property("text").toString() == text)
                return child;
            if (auto *found = visibleText(text, child))
                return found;
        }
        return nullptr;
    }

    void clickText(const QString &text)
    {
        auto *item = visibleText(text);
        QVERIFY2(item, qPrintable(text));
        click(item->mapToScene({item->width()/2, item->height()/2}).toPoint());
    }

    // Clicks a button of an open dialog, which can be a window of its own.
    void answer(const QString &button)
    {
        for (auto *candidate : QGuiApplication::topLevelWindows()) {
            auto *dialog = qobject_cast<QQuickWindow *>(candidate);
            auto *item = dialog && dialog->isVisible() ? visibleText(button, dialog->contentItem()) : nullptr;
            if (!item) continue;
            QTest::mouseClick(dialog, Qt::LeftButton, {}, item->mapToScene({item->width()/2, item->height()/2}).toPoint());
            QTest::qWait(100);
            return;
        }
        QFAIL(qPrintable(button));
    }

    // Scrolls an inspector row into view, as a user would before clicking it.
    void reveal(QQuickItem *item)
    {
        for (auto *parent = item->parentItem(); parent; parent = parent->parentItem()) {
            if (parent->property("isQuiltInspector").toBool()) {
                QMetaObject::invokeMethod(parent, "reveal", Q_ARG(QQuickItem *, item));
                QTest::qWait(250);
                return;
            }
        }
    }

    void press(const QString &name, double x = 0.5)
    {
        auto *item = visibleItem(name);
        QVERIFY2(item, qPrintable(name));
        QVERIFY2(item->isEnabled(), qPrintable(name));
        reveal(item);
        click(item->mapToScene({x * item->width(), item->height()/2}).toPoint());
    }

    QImage frame()
    {
        return visibleItem("imageFrame")->property("frame").value<QImage>();
    }

    void loadMedia(const QString &path, bool append = false)
    {
        engine.globalObject().setProperty("mediaFile", QUrl::fromLocalFile(path).toString());
        eval(append ? "doc.addFiles([mediaFile])" : "doc.load(mediaFile)");
        QTRY_VERIFY_WITH_TIMEOUT(!doc->loading(), 15000);
        QTest::qWait(100);
    }

    void exportTo(const QString &path)
    {
        QSignalSpy saved(doc, &Document::saved);
        QSignalSpy errors(doc, &Document::failed);
        engine.globalObject().setProperty("destination", QUrl::fromLocalFile(path).toString());
        eval("doc.save(doc.filters, destination, doc.state)");
        QTRY_VERIFY_WITH_TIMEOUT(!doc->busy(), 15000);
        QVERIFY2(errors.isEmpty(), qPrintable(errors.value(0).value(0).toString()));
        QCOMPARE(saved.count(), 1);
    }

    QByteArray decode(const QString &path, bool audio)
    {
        QProcess decoder;
        decoder.start("ffmpeg", {"-v", "error", "-i", path, "-map", audio ? "0:a:0" : "0:v:0",
                                 "-f", audio ? "s16le" : "rawvideo", "pipe:1"});
        if (!decoder.waitForFinished() || decoder.exitCode()) return {};
        return decoder.readAllStandardOutput();
    }

    // Records a test tone. The app adds it to the timeline.
    void record(const QTemporaryDir &folder)
    {
        QVERIFY(recorder);
        recorder->setFolder(folder.path());
        recorder->start();
        QTRY_VERIFY(recorder->seconds() >= 1);
        recorder->stop();
        QTRY_VERIFY(!recorder->recording());
        QTRY_VERIFY(!doc->loading());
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
        recorder = window->findChild<Recorder *>("recorder");
        auto dock = window->findChild<QObject *>("dock");
        QVERIFY(dock);
        engine.globalObject().setProperty("doc", engine.newQObject(doc));
        engine.globalObject().setProperty("dock", engine.newQObject(dock));
        QTest::qWait(300);

        // The app starts empty and waits for the user to open something.
        capture("empty");
        QVERIFY(!doc->loading());
        QCOMPARE(doc->timeline()->rowCount(), 0);
        QVERIFY(eval("!doc.hasMedia && !doc.dirty && !doc.canUndo && !doc.canExport").toBool());
        QVERIFY(visibleItem("openFirst"));
        press("recordFirst");
        QVERIFY(eval("dock.panel('record').isCurrent").toBool());
        QVERIFY(visibleItem("recordButton")->isEnabled());
        QVERIFY(!visibleItem("undo")->isEnabled() && !visibleItem("redo")->isEnabled());
        eval("dock.openPanel('export')");
        QVERIFY(!visibleItem("exportButton")->isEnabled());

        // The first file starts a clean project. The next one is stacked on it.
        const auto still = QFINDTESTDATA("fixtures/sample.png");
        loadMedia(still, true);
        QCOMPARE(doc->timeline()->rowCount(), 1);
        QVERIFY(!visibleItem("emptyState"));
        QVERIFY(eval("doc.hasMedia && !doc.dirty && doc.history.length === 1 && doc.canExport").toBool());
        loadMedia(still, true);
        QCOMPARE(doc->timeline()->rowCount(), 2);
        QVERIFY(eval("doc.dirty && doc.canUndo").toBool());
    }

    void init()
    {
        loadMedia(QFINDTESTDATA("fixtures/sample.png"));
        eval("dock.openPanel('inspector')");
        QTest::qWait(50);
    }

    void cropAndHistory()
    {
        QVERIFY(eval("!doc.cropping && !doc.pending && !doc.dirty && doc.filters === ''").toBool());
        QVERIFY(!visibleItem("crop"));
        QVERIFY(!visibleItem("cropSection"));
        press("cropButton");
        QVERIFY(visibleItem("crop"));
        QVERIFY(visibleItem("cropSection"));
        QVERIFY(!visibleItem("brightness"));
        const int x = eval("doc.draft.values.x").toInt();
        QTest::mousePress(window, Qt::LeftButton, {}, {530, 295});
        QTest::mouseMove(window, {550, 303});
        QTest::mouseMove(window, {580, 310});
        QTest::mouseRelease(window, Qt::LeftButton, {}, {580, 310});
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
        press("cropButton");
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
        press("undo");
        QVERIFY(eval("doc.cursor === 1 && doc.state.steps.length === 1").toBool());
        press("redo");
        QVERIFY(eval("doc.cursor === 2 && doc.state.steps.length === 2").toBool());
        QVERIFY(!visibleItem("redo")->isEnabled());
    }

    void imageDraft()
    {
        // The selected picture track shows image controls and adjustments together.
        QVERIFY(eval("doc.pictureSelected && doc.timeline.selected === 0").toBool());
        QVERIFY(visibleItem("streamSection"));
        QVERIFY(visibleItem("outW"));
        QVERIFY(visibleItem("brightness"));
        QVERIFY(!visibleItem("applyAction")->isEnabled());
        eval("doc.draft.output('outW', 420); doc.draft.update({turns: 1})");
        QVERIFY(eval("doc.displayW === 315 && doc.displayH === 420 && !doc.filters").toBool());
        QTest::qWait(250);
        capture("image");
        QVERIFY(visibleItem("applyAction")->isEnabled());
        press("cropButton");
        QVERIFY(!visibleItem("outW"));
        QVERIFY(!visibleItem("brightness"));
        press("ratio4:5");
        press("cancelAction");
        QVERIFY(eval("!doc.cropping && !doc.dirty && doc.displayW === 315").toBool());
        press("cropButton");
        eval("doc.draft.resize(100,150)");
        press("applyAction");
        QVERIFY(eval("!doc.cropping && !doc.pending && doc.cursor === 1 && doc.resultW === 100 && doc.resultH === 150").toBool());
        QVERIFY(eval("doc.filters.startsWith('scale=420:315:flags=lanczos,transpose=clock,crop=100:150')").toBool());
        eval("doc.restore(0)");
        press("angleSlider", 0.8);
        QVERIFY(eval("doc.previewFilters.startsWith('rotate=') && doc.filters === ''").toBool());
        QTest::keyClick(window, Qt::Key_Escape);
        QVERIFY(eval("!doc.pending && doc.cursor === 0 && !doc.previewFilters").toBool());
        press("angleSlider", 0.8);
        press("cancelAction");
        QVERIFY(eval("!doc.pending && doc.draft.values.angle === 0").toBool());
    }

    void exportInspector()
    {
        if (QStandardPaths::findExecutable("ffmpeg").isEmpty())
            QSKIP("FFmpeg unavailable");
        clickText("Export");
        QVERIFY(eval("dock.panel('export').isCurrent && !dock.panel('inspector').isCurrent").toBool());
        QVERIFY(!visibleItem("applyAction"));
        QVERIFY(eval("doc.state.format === 'png' && doc.state.streams.length === 1").toBool());
        QVERIFY(eval("doc.containers.length > 100 && doc.exportCommand.includes('-map 0:0')").toBool());
        QCOMPARE(visibleItem("codec0")->property("currentText").toString(), "png");
        capture("export");
        auto *button = visibleItem("exportButton");
        QVERIFY(button);
        const auto position = button->mapToScene(QPointF());
        press("includeStream0");
        QVERIFY(!button->isEnabled());
        press("includeStream0");
        QVERIFY(button->isEnabled());
        press("container");
        for (char c : QByteArray("webp")) QTest::keyClick(window, c);
        QTest::keyClick(window, Qt::Key_Return);
        QTRY_COMPARE(eval("doc.state.format").toString(), "webp");
        QCOMPARE(visibleItem("outputSuffix")->property("text").toString(), ".webp");
        QCOMPARE(eval("doc.state.streams[0].codec").toString(), "libwebp");
        QTRY_COMPARE(visibleItem("codec0")->property("currentText").toString(), "libwebp");
        press("addMetadata");
        press("tagKey0");
        for (char c : QByteArray("title")) QTest::keyClick(window, c);
        press("tagValue0");
        for (char c : QByteArray("demo")) QTest::keyClick(window, c);
        QTest::keyClick(window, Qt::Key_Return);
        QVERIFY(eval("doc.exportCommand.includes('title=demo')").toBool());
        QCOMPARE(visibleItem("codec0")->property("currentText").toString(), "libwebp");
        press("removeTag0");
        QVERIFY(!eval("doc.exportCommand.includes('title=demo')").toBool());
        eval("for (let i=0;i<20;i++) doc.change('Add', {metadata:doc.state.metadata.concat([{key:'key'+i,value:'abc',stream:-1}])})");
        QTest::qWait(100);
        auto *inspector = visibleItem("exportSettings");
        QVERIFY(inspector->property("contentHeight").toReal() > inspector->height());
        const auto point = inspector->mapToScene(QPointF(50, 80));
        QWheelEvent wheel(point, window->mapToGlobal(point.toPoint()), {}, {0, -600}, Qt::NoButton,
                          Qt::NoModifier, Qt::NoScrollPhase, false);
        QCoreApplication::sendEvent(window, &wheel);
        QTRY_VERIFY(inspector->property("contentY").toReal() > 100);
        QTest::qWait(200);
        QCOMPARE(button->mapToScene(QPointF()), position);
        capture("exportScrolled");
    }

    void multiStreamExport()
    {
        if (QStandardPaths::findExecutable("ffmpeg").isEmpty() || QStandardPaths::findExecutable("ffprobe").isEmpty())
            QSKIP("FFmpeg or ffprobe unavailable");
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        const auto source = dir.filePath("sample.clip.mkv");
        QCOMPARE(QProcess::execute("ffmpeg", {"-v", "error", "-f", "lavfi", "-i", "color=red:s=80x60:r=5",
                 "-f", "lavfi", "-i", "sine=d=1", "-t", "1", "-map", "0", "-map", "1", "-map", "1",
                 "-c:v", "ffv1", "-c:a", "pcm_s16le", "-metadata", "title=Original",
                 "-metadata:s:2", "title=Last track", source}), 0);
        engine.globalObject().setProperty("video", QUrl::fromLocalFile(source).toString());
        eval("doc.load(video)");
        QTRY_VERIFY_WITH_TIMEOUT(!doc->loading(), 10000);
        QCOMPARE(doc->pixels(), QSize(80,60));
        QCOMPARE(eval("doc.state.format").toString(), "mkv");
        eval("dock.openPanel('export')");
        QVERIFY(visibleItem("codec2"));
        capture("streams");
        press("includeStream1");
        press("codec0");
        for (char c : QByteArray("ffv1")) QTest::keyClick(window, c);
        QTest::keyClick(window, Qt::Key_Return);
        QTRY_COMPARE(eval("doc.state.streams[0].codec").toString(), "ffv1");
        eval("doc.change('Edit', {brightness:0.1, metadata:"
             "doc.state.metadata.filter(t=>t.key !== 'title' || t.stream >= 0).concat([{key:'artist',value:\"O'Neil\",stream:-1}])})");
        const auto command = eval("doc.exportCommand").toString();
        QVERIFY2(command.contains("-map 0:2") && !command.contains("-map 0:1"), qPrintable(command));
        QVERIFY(command.contains("-metadata:s:1") && !command.contains("Original"));
        QVERIFY(!command.contains("-frames:v"));
        QSignalSpy saved(doc, &Document::saved);
        QSignalSpy errors(doc, &Document::failed);
        const auto path = dir.filePath("export.mkv");
        doc->save(doc->property("filters").toString(), QUrl::fromLocalFile(path), eval("doc.state").toVariant().toMap());
        QTRY_VERIFY_WITH_TIMEOUT(!doc->busy(), 10000);
        QVERIFY2(errors.isEmpty(), qPrintable(errors.value(0).value(0).toString()));
        QCOMPARE(saved.count(), 1);
        QProcess probe;
        probe.start("ffprobe", {"-v", "error", "-count_frames", "-show_entries",
                    "stream=index,codec_name,nb_read_frames:format_tags:stream_tags", "-of", "json", path});
        QVERIFY(probe.waitForFinished());
        const auto json = probe.readAllStandardOutput();
        QVERIFY2(json.contains("Last track") && json.contains("O'Neil") && !json.contains("Original"), json.constData());
        const auto streams = QJsonDocument::fromJson(json).object()["streams"].toArray();
        QCOMPARE(streams.size(), 2);
        QCOMPARE(streams.at(0).toObject()["nb_read_frames"].toString(), "5");
        QCOMPARE(streams.at(1).toObject()["codec_name"].toString(), "pcm_s16le");

        const auto mp4 = dir.filePath("converted.mp4");
        engine.globalObject().setProperty("destination", QUrl::fromLocalFile(mp4).toString());
        eval("doc.setContainer('mp4')");
        QTRY_VERIFY(!doc->loading());
        eval("doc.setStream(0,{codec:'mpeg4'}); doc.setStream(2,{codec:'aac'});"
             "doc.save(doc.filters, destination, doc.state)");
        QTRY_VERIFY_WITH_TIMEOUT(!doc->busy(), 10000);
        QVERIFY2(errors.isEmpty(), qPrintable(errors.value(0).value(0).toString()));
        QCOMPARE(saved.count(), 2);
        eval("doc.load(destination)");
        QTRY_VERIFY_WITH_TIMEOUT(!doc->loading(), 10000);
        QCOMPARE(eval("doc.state.format").toString(), "mp4");
        QCOMPARE(eval("doc.state.streams.length").toInt(), 2);
        QCOMPARE(eval("doc.state.streams[0].sourceCodec").toString(), "mpeg4");
        QCOMPARE(eval("doc.state.streams[1].sourceCodec").toString(), "aac");
    }

    void stackedVideo()
    {
        if (QStandardPaths::findExecutable("ffmpeg").isEmpty() || QStandardPaths::findExecutable("ffprobe").isEmpty())
            QSKIP("FFmpeg or ffprobe unavailable");
        QTemporaryDir dir;
        const auto a = dir.filePath("A.mkv");
        const auto b = dir.filePath("B.mkv");
        for (const auto &path : {a, b}) {
            QCOMPARE(QProcess::execute("ffmpeg", {"-v", "error", "-f", "lavfi", "-i",
                     path == a ? "testsrc2=s=160x120:r=10" : "color=blue:s=160x120:r=10",
                     "-f", "lavfi", "-i", path == a ? "sine=f=330" : "sine=f=880",
                     "-t", "1", "-c:v", "ffv1", "-c:a", "pcm_s16le", path}), 0);
        }
        loadMedia(a);
        auto *line = doc->timeline();
        QCOMPARE(line->rowCount(), 2);
        QCOMPARE(line->frameCount(), 10);
        const auto start = frame().convertToFormat(QImage::Format_RGB32);
        press("timelineRuler", 0.55);
        waitForPreview();
        QCOMPARE(line->frame(), 5);
        QVERIFY(frame().convertToFormat(QImage::Format_RGB32) != start);
        const auto fifth = frame();
        press("nextFrame");
        waitForPreview();
        QCOMPARE(line->frame(), 6);
        QVERIFY(frame() != fifth);
        loadMedia(b, true);
        QCOMPARE(line->rowCount(), 4);
        QCOMPARE(line->duration(), 1.);
        eval("doc.restore(doc.cursor-1)");
        QCOMPARE(line->rowCount(), 2);
        eval("doc.restore(doc.cursor+1)");
        QCOMPARE(line->rowCount(), 4);
        eval("dock.openPanel('export')");
        press("includeStream1");
        press("includeStream2");
        eval("doc.setStream(0, {codec:'ffv1'})");
        QTest::qWait(120);
        capture("stacked");
        const auto cmd = eval("doc.exportCommand").toString();
        QVERIFY2(cmd.contains("-map 0:0") && cmd.contains("-map 1:1")
                 && !cmd.contains("-map 0:1") && !cmd.contains("-map 1:0"), qPrintable(cmd));
        const auto result = dir.filePath("mix.mkv");
        exportTo(result);
        const auto video = decode(result, false);
        const auto audio = decode(result, true);
        QVERIFY(!video.isEmpty() && !audio.isEmpty());
        QCOMPARE(video, decode(a, false));
        QCOMPARE(audio, decode(b, true));
        QVERIFY(audio != decode(a, true));

        engine.globalObject().setProperty("firstClip", QUrl::fromLocalFile(a).toString());
        engine.globalObject().setProperty("secondClip", QUrl::fromLocalFile(b).toString());
        eval("doc.addFiles([firstClip, secondClip], true)");
        QTRY_VERIFY_WITH_TIMEOUT(!doc->loading(), 15000);
        QCOMPARE(line->rowCount(), 4);
        QCOMPARE(line->position(), 0.);
        eval("dock.openPanel('export')");
        QTRY_VERIFY(visibleItem("timelineTrack2"));
        press("timelineTrack2", 0.05);
        QCOMPARE(line->visual(), 2);
        QCOMPARE(line->selected(), 2);
        QVERIFY(eval("dock.panel('inspector').isCurrent").toBool());
        QVERIFY(frame().pixelColor(50,50).blue() > 200);
        eval("dock.openPanel('export')");
        press("includeStream2");
        QCOMPARE(line->visual(), 0);
        QCOMPARE(line->selected(), 0);
    }

    void selectionDrivesInspector()
    {
        if (QStandardPaths::findExecutable("ffmpeg").isEmpty() || QStandardPaths::findExecutable("ffprobe").isEmpty())
            QSKIP("FFmpeg or ffprobe unavailable");
        QTemporaryDir dir;
        const auto clip = dir.filePath("clip.mkv");
        QCOMPARE(QProcess::execute("ffmpeg", {"-v", "error", "-f", "lavfi", "-i", "testsrc2=s=160x120:r=10",
                 "-f", "lavfi", "-i", "sine=f=440", "-t", "1", "-c:v", "ffv1", "-c:a", "flac", clip}), 0);
        loadMedia(clip);
        auto *line = doc->timeline();
        QCOMPARE(line->rowCount(), 2);
        QVERIFY(visibleItem("outW"));

        // An audio track shows its stream settings and keeps the picture in the viewport.
        press("timelineTrack1", 0.05);
        QCOMPARE(line->selected(), 1);
        QCOMPARE(line->visual(), 0);
        QVERIFY(visibleItem("streamSection"));
        QVERIFY(!visibleItem("outW"));
        QVERIFY(!visibleItem("brightness"));
        QVERIFY(eval("!doc.pictureSelected && doc.hasPicture").toBool());
        QCOMPARE(visibleItem("selectedCodec")->property("currentText").toString(), "copy");
        capture("audioSelected");
        press("includeSelected");
        QVERIFY(!eval("doc.state.streams[1].included").toBool());
        QVERIFY(!visibleItem("selectedCodec")->isEnabled());
        press("includeSelected");

        // An unapplied image change keeps the selection until it is applied or discarded.
        press("timelineTrack0", 0.05);
        QCOMPARE(line->selected(), 0);
        press("angleSlider", 0.8);
        QVERIFY(eval("!!doc.pending").toBool());
        press("timelineTrack1", 0.05);
        QCOMPARE(line->selected(), 0);
        QTest::keyClick(window, Qt::Key_Escape);
        QVERIFY(eval("!doc.pending").toBool());
        press("timelineTrack1", 0.05);
        QCOMPARE(line->selected(), 1);
    }

    // Cuts by keyboard, mouse and toolbar, through undo and out to a file.
    void cutsOnTimeline()
    {
        if (!Media::encoders("video").contains("libx264")) QSKIP("Encoder unavailable");
        QTemporaryDir dir;
        const auto clip = dir.filePath("film.mp4");
        QCOMPARE(QProcess::execute("ffmpeg", {"-v", "error", "-f", "lavfi", "-i", "testsrc2=s=160x120:r=30", "-f", "lavfi", "-i",
                 "sine=f=440:r=48000", "-t", "10", "-c:v", "libx264", "-g", "60", "-c:a", "aac", clip}), 0);
        loadMedia(clip);
        auto *line = doc->timeline();
        const auto cuts = [&] { return Cuts::fromVariant(eval("doc.state.cuts").toVariant().toList()); };
        const auto at = [&](double seconds) {
            auto *ruler = visibleItem("timelineRuler");
            return ruler->mapToScene({ruler->width() * seconds / line->duration(), 6}).toPoint();
        };
        QCOMPARE(line->duration(), 10.);
        QCOMPARE(eval("doc.state.streams[0].codec").toString(), "copy");
        QVERIFY(!visibleItem("cutSection")->isEnabled() && !visibleItem("restoreSection")->isEnabled());

        // An intro: everything before the frame on screen.
        click(at(2));
        line->seek(2);
        QTest::keyClick(window, Qt::Key_BracketLeft);
        QCOMPARE(cuts(), (Ranges{{0, 2}}));
        QVERIFY(visibleItem("cut0"));

        // An interjection, from its first to its last frame.
        line->seek(5);
        QTest::keyClick(window, Qt::Key_I);
        QVERIFY(visibleItem("markedSection"));
        line->seek(6.98);
        QTest::keyClick(window, Qt::Key_O);
        press("cutSection");
        QCOMPARE(cuts(), (Ranges{{0, 2}, {5, 7}}));
        QVERIFY(!line->marked() && !visibleItem("markedSection"));
        QCOMPARE(line->editedDuration(), 6.);
        QTRY_VERIFY(!line->indexing());
        // Copying resumes at the keyframes at 2 and 8 seconds, so only one second is encoded, plus
        // at most two frames before the cut.
        QVERIFY2(line->encodedDuration() >= 1 && line->encodedDuration() < 1.07, qPrintable(QString::number(line->encodedDuration())));
        QTRY_VERIFY(visibleItem("encodedPart"));
        const auto summary = visibleItem("cutSummary")->property("text").toString();
        QVERIFY2(summary.contains("Result 00:06.000") && summary.contains("re-encodes 1."), qPrintable(summary));
        capture("cuts");

        // Undo and redo.
        QTest::keyClick(window, Qt::Key_Z, Qt::ControlModifier);
        QCOMPARE(cuts(), (Ranges{{0, 2}}));
        QCOMPARE(line->editedDuration(), 8.);
        eval("doc.restore(doc.cursor + 1)");
        QCOMPARE(cuts().size(), 2);

        // Dragging an edge is one step in the history and shows the frame beside it.
        const int before = eval("doc.history.length").toInt();
        const auto from = at(7) + QPoint(0, 40), to = at(9) + QPoint(0, 40);
        QTest::mousePress(window, Qt::LeftButton, {}, from);
        for (int i = 1; i <= 10; ++i) QTest::mouseMove(window, from + (to - from) * i / 10, 10);
        const auto dragged = cuts();
        QCOMPARE(dragged.size(), 2);
        QVERIFY2(qAbs(dragged[1].to - 9) < 0.05, qPrintable(QString::number(dragged[1].to)));
        QCOMPARE(dragged[1].from, 5.);
        QCOMPARE(line->position(), dragged[1].to);
        QTest::mouseRelease(window, Qt::LeftButton, {}, to);
        QCOMPARE(eval("doc.history.length").toInt(), before + 1);
        // Clicking in a cut still moves the playhead, and the cut can be restored from there.
        click(at(1) + QPoint(0, 40));
        QVERIFY(qAbs(line->position() - 1) < 0.05);
        QCOMPARE(line->cutAtPlayhead(), 0);
        QTest::keyClick(window, Qt::Key_Delete, Qt::ShiftModifier);
        QCOMPARE(cuts().size(), 1);
        QTest::keyClick(window, Qt::Key_Z, Qt::ControlModifier);

        // Zooming keeps the time under the pointer. A frame is then wide enough to hit.
        auto *head = visibleItem("playhead");
        line->seek(4);
        const auto pointer = at(4);
        for (int i = 0; i < 30; ++i) QTest::wheelEvent(window, pointer, {0, 120}, {}, Qt::ControlModifier);
        QTest::qWait(50);
        QVERIFY(qAbs(head->mapToScene({0, 0}).x() - pointer.x()) < 14);
        click(pointer + QPoint(30, 0));
        QVERIFY2(line->frame() > 120 && line->frame() < 124, qPrintable(QString::number(line->frame())));
        QVERIFY(visibleItem("timelineScroll"));
        capture("zoomed");
        // The page turns when the playhead leaves it.
        line->seek(8);
        QTest::qWait(50);
        QVERIFY(visibleItem("playhead"));
        for (int i = 0; i < 12; ++i) QTest::keyClick(window, Qt::Key_Minus);
        QVERIFY(!visibleItem("timelineScroll"));

        eval("doc.change('Cuts', {cuts: [{from: 0, to: 2}, {from: 5, to: 7}]})");
        const auto output = dir.filePath("short.mp4");
        exportTo(output);
        loadMedia(output);
        QCOMPARE(line->frameCount(), 180);
        QCOMPARE(eval("doc.state.cuts.length").toInt(), 0);
        QVERIFY(!visibleItem("cut0"));

        // Cutting everything is refused.
        const int steps = eval("doc.history.length").toInt();
        eval("doc.cut(0, doc.timeline.duration)");
        QCOMPARE(eval("doc.history.length").toInt(), steps);
        QVERIFY(eval("doc.status").toString().contains("at least one frame"));
    }

    void audioAndImage()
    {
        if (QStandardPaths::findExecutable("ffmpeg").isEmpty() || QStandardPaths::findExecutable("ffprobe").isEmpty())
            QSKIP("FFmpeg or ffprobe unavailable");
        QTemporaryDir dir;
        const auto audio = dir.filePath("sound.wav");
        QCOMPARE(QProcess::execute("ffmpeg", {"-v", "error", "-f", "lavfi", "-i", "sine=d=2", audio}), 0);
        loadMedia(audio);
        auto *line = doc->timeline();
        QCOMPARE(line->rowCount(), 1);
        QCOMPARE(line->duration(), 2.);
        QVERIFY(!line->waveform().isNull());
        QVERIFY(visibleItem("streamSection"));
        QVERIFY(!visibleItem("outW"));
        QVERIFY(!visibleItem("cropButton"));
        press("timelineRuler", 0.75);
        QVERIFY(qAbs(line->position() - 1.5) < .01);
        capture("audio");
        const auto state = eval("JSON.stringify(doc.state)").toString();
        press("playbackVolume", 0.5);
        QVERIFY(qAbs(line->volume() - 50) <= 2);
        QCOMPARE(visibleItem("playbackVolume")->property("value").toInt(), line->volume());
        QCOMPARE(eval("JSON.stringify(doc.state)").toString(), state);
        capture("volume");
        // The transport keys still work after using the slider.
        line->seek(0.);
        QTest::keyClick(window, Qt::Key_Space);
        QVERIFY(line->playing());
        QTest::keyClick(window, Qt::Key_Space);
        QVERIFY(!line->playing());
        line->seek(0.);
        press("playPause");
        QVERIFY(line->playing());
        QTRY_VERIFY(line->position() > .2);
        press("playPause");
        QVERIFY(!line->playing());
        line->seek(20.);
        QCOMPARE(line->position(), 2.);
        line->step(-1);
        QCOMPARE(line->position(), 1.99);
        line->seek(1.5);
        const auto still = QFINDTESTDATA("fixtures/sample.png");
        loadMedia(still, true);
        QCOMPARE(line->rowCount(), 2);
        QCOMPARE(line->selected(), 0);
        press("timelineTrack1", 0.05);
        QVERIFY(visibleItem("outW"));
        QVERIFY(qAbs(line->position() - 1.5) < .01);
        QCOMPARE(frame().size(), QSize(640,480));
        QCOMPARE(eval("doc.state.format").toString(), "mkv");
        const auto output = dir.filePath("illustrated.mkv");
        capture("illustrated");
        eval("doc.draft.output('outW', 320); doc.draft.update({angle:3}); doc.apply()");
        QVERIFY(eval("doc.filters.includes('scale=320:240') && doc.filters.includes('rotate=3')").toBool());
        exportTo(output);
        loadMedia(output);
        QCOMPARE(line->rowCount(), 2);
        QCOMPARE(doc->pixels(), QSize(320,240));
        QCOMPARE(line->frameCount(), 50);
        QVERIFY(qAbs(line->duration() - 2.) < .05);
    }

    void recordingJoinsTimeline()
    {
        if (QStandardPaths::findExecutable("ffmpeg").isEmpty() || QStandardPaths::findExecutable("ffprobe").isEmpty())
            QSKIP("FFmpeg or ffprobe unavailable");
        QTemporaryDir dir;
        record(dir);
        auto *line = doc->timeline();
        QCOMPARE(line->rowCount(), 2);
        QCOMPARE(line->index(1, 0).data(Timeline::StreamType).toString(), "audio");
        QVERIFY(qAbs(line->duration() - recorder->seconds()) < .1);
        QVERIFY(eval("doc.history.length === 2 && doc.canUndo").toBool());
        // FFgui must not record itself.
        line->togglePlayback();
        QVERIFY(line->playing());
        recorder->start();
        QVERIFY(!line->playing());
        recorder->stop();
        QTRY_VERIFY(!recorder->recording());
        QTRY_VERIFY(!doc->loading());
        eval("doc.restore(0)");
        QCOMPARE(line->rowCount(), 1);
    }

    void recordPanel()
    {
        if (QStandardPaths::findExecutable("ffmpeg").isEmpty() || QStandardPaths::findExecutable("ffprobe").isEmpty())
            QSKIP("FFmpeg or ffprobe unavailable");
        QTemporaryDir dir;
        recorder->setFolder(dir.path());
        QTest::keyClick(window, Qt::Key_R, Qt::ControlModifier);
        QTRY_VERIFY(visibleItem("recordButton"));
        QVERIFY(visibleItem("recordDevice")->property("displayText").toString().startsWith("System default"));
        // All tabs beside it fit in the default layout.
        const double left = visibleItem("recordButton")->mapToScene({}).x() - 12;
        QVERIFY(visibleText("Inspector")->mapToScene({}).x() >= left);
        press("recordButton");
        QTRY_VERIFY(recorder->seconds() >= 1);
        QVERIFY(!visibleItem("recordDevice")->isEnabled());
        QCOMPARE(visibleItem("recordDevice")->property("displayText").toString(), "Test tone");
        QVERIFY(!visibleItem("recordHint"));
        QVERIFY(visibleItem("statusText")->property("text").toString().startsWith("Recording 00:0"));
        capture("record");
        press("recordButton");
        QTRY_COMPARE(doc->timeline()->rowCount(), 2);
        QTRY_VERIFY(!doc->loading());
        QVERIFY(visibleItem("recordDevice")->isEnabled());
        capture("recorded");

        // On its own timeline, it is cut and exported like any other file.
        press("openRecording");
        QTRY_COMPARE(doc->timeline()->rowCount(), 1);
        QTRY_VERIFY(!doc->loading());
        QCOMPARE(eval("doc.state.format").toString(), "flac");
        QCOMPARE(eval("doc.state.streams[0].codec").toString(), "copy");
        const auto whole = decode(recorder->file().toLocalFile(), true);
        eval("doc.cut(0, .5)");
        QTRY_VERIFY(!doc->timeline()->indexing());
        for (const QString format : {"wav", "mp3"}) {
            engine.globalObject().setProperty("container", format);
            eval("doc.setContainer(container)");
            QTRY_COMPARE(eval("doc.state.format").toString(), format);
            QTRY_VERIFY(!doc->loading());
            const auto output = dir.filePath("take." + format);
            exportTo(output);
            const auto sound = decode(output, true);
            QVERIFY(!sound.isEmpty());
            // MP3 pads its ends.
            const double removed = double(whole.size() - sound.size()) / 2 / 48000;
            QVERIFY2(qAbs(removed - .5) < (format == "wav" ? .01 : .1), qPrintable(QString::number(removed)));
        }

        // The menu entry stops a recording from anywhere.
        recorder->start();
        eval("dock.openPanel('inspector')");
        QTRY_VERIFY(recorder->seconds() > 0);
        QTest::keyClick(window, Qt::Key_R, Qt::ControlModifier);
        QVERIFY(recorder->stopping());
        QTRY_VERIFY(!recorder->recording());
        QTRY_VERIFY(!doc->loading());
    }

    void recordHints()
    {
        if (QStandardPaths::findExecutable("ffmpeg").isEmpty()) QSKIP("FFmpeg unavailable");
        QTemporaryDir dir;
        recorder->setFolder(dir.path());
        eval("dock.openPanel('record')");
        QTRY_VERIFY(visibleItem("recordButton"));
        recorder->setDevice("silence");
        QCOMPARE(visibleItem("recordDevice")->property("displayText").toString(), "Silence");
        press("recordButton");
        QTRY_VERIFY(visibleItem("recordHint"));
        QVERIFY(recorder->seconds() > 2);
        QVERIFY(visibleItem("recordHint")->property("text").toString().startsWith("No sound"));
        capture("silence");
        press("recordButton");
        QTRY_VERIFY(!recorder->recording());
        QTRY_VERIFY(!doc->loading());

        // Sound that stops for good also deserves a word.
        recorder->setDevice("pause");
        recorder->start();
        QTRY_VERIFY(recorder->seconds() >= 3.5);
        QVERIFY(!visibleItem("recordHint"));
        QTRY_VERIFY(visibleItem("recordHint"));
        QVERIFY(recorder->quiet() > 5);
        recorder->stop();
        QTRY_VERIFY(!recorder->recording());
        QTRY_VERIFY(!doc->loading());
        recorder->setDevice("");

        recorder->setOutputs({});
        QTRY_VERIFY(visibleItem("recordHint"));
        QCOMPARE(visibleItem("recordHint")->property("text").toString(), "No output device found.");
        QVERIFY(!visibleItem("recordButton")->isEnabled());
        // The choice survives a change of the list.
        recorder->setOutputs({{"silence", "Silence"}, {"tone", "Test tone", true}});
        QTRY_VERIFY(visibleItem("recordButton")->isEnabled());
        QTRY_COMPARE(visibleItem("recordDevice")->property("displayText").toString(), "System default (Test tone)");
        recorder->setDevice("tone");
        recorder->setOutputs({{"tone", "Test tone", true}, {"silence", "Silence"}});
        QTRY_COMPARE(visibleItem("recordDevice")->property("displayText").toString(), "Test tone");
        recorder->setDevice("");
    }

    // A recording can end by itself, and unapplied changes are not in the history.
    void recordingKeepsDraft()
    {
        if (QStandardPaths::findExecutable("ffmpeg").isEmpty() || QStandardPaths::findExecutable("ffprobe").isEmpty())
            QSKIP("FFmpeg or ffprobe unavailable");
        QTemporaryDir dir;
        eval("doc.draft.output('outW', 320)");
        QCOMPARE(eval("doc.pending.w").toInt(), 320);
        record(dir);
        QCOMPARE(doc->timeline()->rowCount(), 2);
        QCOMPARE(eval("doc.pending ? doc.pending.w : 0").toInt(), 320);
        eval("doc.startCrop(); doc.draft.update({x: 40, w: 200})");
        record(dir);
        QCOMPARE(doc->timeline()->rowCount(), 3);
        QVERIFY(eval("doc.cropping && doc.draft.values.x === 40 && doc.draft.values.w === 200").toBool());
        eval("doc.apply()");
        QCOMPARE(eval("doc.resultW").toInt(), 200);
        QCOMPARE(eval("doc.state.streams.length").toInt(), 3);
        QCOMPARE(eval("doc.history.length").toInt(), 4);
    }

    void newTimelineAsksFirst()
    {
        if (QStandardPaths::findExecutable("ffmpeg").isEmpty() || QStandardPaths::findExecutable("ffprobe").isEmpty())
            QSKIP("FFmpeg or ffprobe unavailable");
        QTemporaryDir dir;
        record(dir);
        eval("dock.openPanel('record'); doc.cut(0, .5)");
        press("openRecording");
        QTRY_VERIFY(!doc->loading());
        QCOMPARE(doc->timeline()->rowCount(), 2);
        QVERIFY(eval("doc.state.cuts.length === 1 && doc.canUndo").toBool());
        auto *question = window->findChild<QObject *>("replaceDialog");
        QVERIFY(question);
        QTRY_VERIFY(question->property("visible").toBool());
        answer("Cancel");
        QTRY_VERIFY(!question->property("visible").toBool());
        QCOMPARE(doc->timeline()->rowCount(), 2);
        press("openRecording");
        QTRY_VERIFY(question->property("visible").toBool());
        capture("replace");
        answer("OK");
        QTRY_COMPARE(doc->timeline()->rowCount(), 1);
        QVERIFY(eval("doc.state.cuts.length === 0").toBool());
        QTRY_VERIFY(!doc->loading());
    }

    void recordingWaitsForExport()
    {
        if (QStandardPaths::findExecutable("ffmpeg").isEmpty() || QStandardPaths::findExecutable("ffprobe").isEmpty())
            QSKIP("FFmpeg or ffprobe unavailable");
        QTemporaryDir dir;
        record(dir);
        loadMedia(QFINDTESTDATA("fixtures/sample.png"));
        QSignalSpy saved(doc, &Document::saved);
        const auto output = dir.filePath("still.png");
        engine.globalObject().setProperty("destination", QUrl::fromLocalFile(output).toString());
        engine.globalObject().setProperty("take", recorder->file().toString());
        eval("doc.save(doc.filters, destination, doc.state); doc.addRecording(take); doc.addRecording(take)");
        QVERIFY(doc->busy());
        QCOMPARE(doc->timeline()->rowCount(), 1);
        QTRY_COMPARE(doc->timeline()->rowCount(), 3);
        QCOMPARE(saved.count(), 1);
        QVERIFY(!QImage(output).isNull());
    }

    void liveAdjustments()
    {
        if (QStandardPaths::findExecutable("ffmpeg").isEmpty())
            QSKIP("FFmpeg unavailable");
        QVERIFY(!visibleItem("applyAction")->isEnabled());
        QVERIFY(!visibleItem("cropSection"));
        press("brightnessSlider", 0.6);
        const auto brightness = eval("doc.state.brightness").toNumber();
        QVERIFY(brightness > 0);
        QVERIFY(visibleItem("saturation"));
        press("grayscale");
        waitForPreview();
        const auto edited = frame();
        QVERIFY(edited != doc->originalImage());
        const auto pixel = edited.pixelColor(400, 400);
        QVERIFY(qAbs(pixel.red() - pixel.green()) < 3);
        press("cropButton");
        QVERIFY(visibleItem("crop"));
        QCOMPARE(frame(), edited);
        press("cancelAction");
        QCOMPARE(visibleItem("brightness")->property("value").toDouble(), brightness);
        QVERIFY(eval("doc.filters.includes('hue=s=0') && !doc.filters.includes('crop')").toBool());
        press("comparison", 0.25);
        QCOMPARE(frame(), doc->originalImage());
        press("comparison", 0.75);
        QCOMPARE(frame(), edited);
        capture("adjustments");
        press("resetAdjustments");
        QVERIFY(eval("!doc.state.grayscale && !doc.filters").toBool());
    }

    void rapidSwitches()
    {
        if (QStandardPaths::findExecutable("ffmpeg").isEmpty())
            QSKIP("FFmpeg unavailable");
        eval("doc.draft.update({angle: 15}); doc.refreshPreview()");
        eval("doc.cancel(); doc.update({brightness: 0.8}); doc.refreshPreview()");
        eval("doc.update({brightness: -0.8}); doc.refreshPreview(); doc.commit('Brightness')");
        waitForPreview();
        QVERIFY(frame().pixelColor(0,0).lightness() < 90);
        eval("doc.draft.update({turns: 1}); doc.refreshPreview()");
        eval("doc.resetAll(); doc.refreshPreview()");
        QTest::qWait(350);
        QCOMPARE(frame(), doc->originalImage());
        QVERIFY(eval("!doc.filters && !doc.preview.hasFrame && !doc.preview.rendering").toBool());
    }

    void panels()
    {
        clickText("Histogram");
        QVERIFY(eval("dock.panel('histogram').isCurrent").toBool());
        clickText("History");
        QVERIFY(eval("dock.panel('history').isCurrent && !dock.panel('inspector').isCurrent").toBool());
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
        QTest::qWait(500);
        QVERIFY(visibleItem("adjustmentsSection"));
        capture("compact");
        window->resize(1344,756);

    }

    void exportImage()
    {
        if (QStandardPaths::findExecutable("ffmpeg").isEmpty())
            QSKIP("ffmpeg unavailable");
        eval("doc.startCrop(); doc.draft.move(0, 0); doc.draft.resize(500, 400); doc.draft.move(42, 30); doc.apply()");
        waitForPreview();
        QCOMPARE(frame().size(), QSize(500, 400));
        QCOMPARE(frame().pixelColor(10,10), doc->originalImage().pixelColor(52,40));
        eval("doc.draft.update({turns: 1}); doc.apply()");
        eval("doc.draft.output('outW', 320); doc.apply()");
        eval("doc.draft.update({angle: 3}); doc.apply()");
        eval("doc.change('Brightness', {brightness: 0.12})");
        waitForPreview();
        const auto result = frame();
        QCOMPARE(result.size(), QSize(320, 400));
        press("cropButton");
        press("comparison", 0.25);
        QVERIFY(!visibleItem("crop"));
        QCOMPARE(frame(), doc->originalImage());
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        QSignalSpy saved(doc, &Document::saved);
        QSignalSpy errors(doc, &Document::failed);
        for (const QString format : {"png", "jpg", "webp"}) {
            const auto path = dir.filePath("photo's export." + format);
            eval("doc.setContainer('" + format + "')");
            QTRY_VERIFY(!doc->loading());
            doc->save(doc->property("filters").toString(), QUrl::fromLocalFile(path), eval("doc.state").toVariant().toMap());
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
