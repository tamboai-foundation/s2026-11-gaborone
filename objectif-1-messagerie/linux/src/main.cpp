#include <QGuiApplication>
#include <QIcon>
#include <QQmlApplicationEngine>
#include <QQuickStyle>

#include "accountbridge.h"
#include "models.h"
#include "userrepository.h"
#include "viewmodels.hpp"

int main(int argc, char *argv[])
{
    QGuiApplication app(argc, argv);
    app.setOrganizationName("TAMBOai");
    app.setApplicationName("NGoma");
    app.setWindowIcon(QIcon(":/ngoma.png"));
    QQuickStyle::setStyle("Basic");

    initTModeler();
    UserRepository::seedDemoUsers();

    // Pont du module 1 (utilisateurs) : import Ngoma 1.0 / Account.
    AccountBridge account;
    qmlRegisterSingletonInstance("Ngoma", 1, 0, "Account", &account);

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
