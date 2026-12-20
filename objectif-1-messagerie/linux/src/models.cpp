#include "models.h"

#include <QDir>
#include <QStandardPaths>
#include <string>

// Register all models
TM_MANAGER(Note)
TM_MANAGER(User)
TM_MANAGER(Session)

TM_MANAGER(Conversation)
TM_MANAGER(ConversationMember)
TM_MANAGER(Message)
TM_MANAGER(Reaction)

TM_MANAGER(Post)
TM_MANAGER(Comment)
TM_MANAGER(Like)

void initTModeler()
{
    // Dossier de la base de données de l'application
    const QString dir =
        QStandardPaths::writableLocation(QStandardPaths::AppDataLocation)
        + "/db";

    QDir().mkpath(dir);

    // SQLite + package de modèles partagé
    // Les tables sont créées par TModeler à la première utilisation de chaque modèle
    // (AppService) On n'appelle PAS X::tms.all() ici : avec la bibliothèque précompilée
    TModeler::start()
        .init(Tdb::Builder()
                  .type(Tdb::Type::SQLITE)
                  .dbDir(dir.toStdString())
                  .dbName("ngoma-" + std::to_string(NGOMA_DB_VERSION) + ".db")
                  .accept("ngoma.models")
                  .get());
}

// Index uniques partiels sur User.email / User.phone (plusieurs valeurs vides autorisées)
// À appeler quand la table User existe ( AppService le fait après chaque inscription)
void ensureUserIndexes()
{
    TModeler::start()
        .geTdb(User::tms.dbId())
        .executeSQL(
            "CREATE UNIQUE INDEX IF NOT EXISTS "
            "ngoma_user_email_unique_idx "
            "ON ngoma_models_User(email) "
            "WHERE email IS NOT NULL AND email <> ''");

    TModeler::start()
        .geTdb(User::tms.dbId())
        .executeSQL(
            "CREATE UNIQUE INDEX IF NOT EXISTS "
            "ngoma_user_phone_unique_idx "
            "ON ngoma_models_User(phone) "
            "WHERE phone IS NOT NULL AND phone <> ''");
}
