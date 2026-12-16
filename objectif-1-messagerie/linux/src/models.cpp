#include "models.h"

#include <QDir>
#include <QStandardPaths>
#include <string>

TM_MANAGER(Note)
TM_MANAGER(User)
TM_MANAGER(Conversation)
TM_MANAGER(ConversationMember)
TM_MANAGER(Message)
TM_MANAGER(Reaction)
TM_MANAGER(Post)
TM_MANAGER(Comment)
TM_MANAGER(Like)

void initTModeler()
{
    const QString dir = QStandardPaths::writableLocation(QStandardPaths::AppDataLocation) + "/db";
    QDir().mkpath(dir);

    TModeler::start()
        .init(Tdb::Builder()
                  .type(Tdb::Type::SQLITE)
                  .dbDir(dir.toStdString())
                  .dbName((dir + "/ngoma-" + QString::number(NGOMA_DB_VERSION) + ".db").toStdString())
                  .accept("ngoma.models")
                  .get());


    TModeler::start()
        .geTdb(User::tms.dbId())
        .executeSQL(
            "CREATE UNIQUE INDEX IF NOT EXISTS "
            "ngoma_user_email_unique_idx "
            "ON ngoma_models_User(email) "
            "WHERE email IS NOT NULL AND email <> ''"
        );
    TModeler::start()
        .geTdb(User::tms.dbId())
        .executeSQL(
            "CREATE UNIQUE INDEX IF NOT EXISTS "
            "ngoma_user_phone_unique_idx "
            "ON ngoma_models_User(phone) "
            "WHERE phone IS NOT NULL AND phone <> ''"
        );
}
