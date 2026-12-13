#include <QGuiApplication>
#include <QIcon>
#include <QQmlApplicationEngine>
#include <QQuickStyle>

#include "InboxService.hpp"
#include "viewmodels.hpp"

int main(int argc, char *argv[])
{
    initTModeler();

    QGuiApplication app(argc, argv);
    app.setWindowIcon(QIcon(":/ngoma.png"));
    QQuickStyle::setStyle("Basic");

    // ViewModels TModeler, utilisables en QML : import models 1.0
    qmlRegisterType<UserViewModel>("models", 1, 0, "UserViewModel");
    qmlRegisterType<ConversationViewModel>("models", 1, 0, "ConversationViewModel");
    qmlRegisterType<ConversationMemberViewModel>("models", 1, 0, "ConversationMemberViewModel");
    qmlRegisterType<MessageViewModel>("models", 1, 0, "MessageViewModel");
    qmlRegisterType<ReactionViewModel>("models", 1, 0, "ReactionViewModel");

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
