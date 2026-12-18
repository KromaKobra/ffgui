#include <QGuiApplication>
#include <QIcon>
#include <QQmlApplicationEngine>

int main(int argc, char *argv[])
{
    QGuiApplication app(argc, argv);
    app.setOrganizationName("ffgui");
    app.setApplicationName("ffgui-images");
    QIcon icon(":/qt/qml/FFgui/assets/logo-64.png");
    icon.addFile(":/qt/qml/FFgui/assets/logo-512.png");
    app.setWindowIcon(icon);
    QQmlApplicationEngine engine;
    QObject::connect(&engine, &QQmlApplicationEngine::objectCreationFailed,
                     &app, [] { QCoreApplication::exit(1); }, Qt::QueuedConnection);
    engine.loadFromModule("FFgui", "Main");
    return app.exec();
}
