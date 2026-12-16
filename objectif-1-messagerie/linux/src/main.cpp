#include <QGuiApplication>
#include <QIcon>
#include <QQmlApplicationEngine>
#include <QQuickStyle>

#include "viewmodels.hpp"
#include "services/SeedService.hpp"

int main(int argc, char *argv[])
{
    QGuiApplication app(argc, argv);

    // Needed by QStandardPaths: gives the database a proper user data directory.
    QGuiApplication::setOrganizationName("TamboTech");
    QGuiApplication::setApplicationName("NGoma");

    app.setWindowIcon(QIcon(":/ngoma.png"));
    QQuickStyle::setStyle("Basic");

    // Must run after the application object exists, so QStandardPaths is valid.
    initTModeler();

    // Demo accounts and publications, only when the database is empty.
    SeedService::seedGlobal();

    // ViewModel d'exemple, utilisable en QML : import models 1.0
    qmlRegisterType<NoteViewModel>("models", 1, 0, "NoteViewModel");

    QQmlApplicationEngine engine;
    QObject::connect(
        &engine,
        &QQmlApplicationEngine::objectCreationFailed,
        &app,
        []() { QCoreApplication::exit(-1); },
        Qt::QueuedConnection);

    engine.loadFromModule("ai.tambo.foundation.ngoma", "Main");

    return app.exec();
}
