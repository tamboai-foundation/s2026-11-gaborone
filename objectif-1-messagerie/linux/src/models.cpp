#include "models.h"

#include <QDir>
#include <QStandardPaths>
#include <string>

// Register all models
TM_MANAGER(Note)

TM_MANAGER(User)



TM_MANAGER(Post)
TM_MANAGER(Comment)
TM_MANAGER(Like)

// Group 2 - Messaging
TM_MANAGER(Conversation)
TM_MANAGER(ConversationMember)
TM_MANAGER(Message)
TM_MANAGER(Reaction)


void initTModeler()
{
    // Create the application database directory.
    const QString dir =
        QStandardPaths::writableLocation(QStandardPaths::AppDataLocation)
        + "/db";

    QDir().mkpath(dir);

    // Initialize SQLite and register the shared model package
    TModeler::start()
        .init(Tdb::Builder()
                  .type(Tdb::Type::SQLITE)
                  .dbDir(dir.toStdString())
                  .dbName("ngoma-" + std::to_string(NGOMA_DB_VERSION) + ".db")
                  .accept("ngoma.models")
                  .get());

    // Create/initialize tables
    User::tms.all();


    Post::tms.all();
    Comment::tms.all();
    Like::tms.all();

    // Group 2 - Messaging
    Conversation::tms.all();
    ConversationMember::tms.all();
    Message::tms.all();
    Reaction::tms.all();

    // Keep the existing Note table while the example is still used
    Note::tms.all();

    // Unique email index: multiple empty values are allowed
    TModeler::start()
        .geTdb(User::tms.dbId())
        .executeSQL(
            "CREATE UNIQUE INDEX IF NOT EXISTS "
            "ngoma_user_email_unique_idx "
            "ON ngoma_models_User(email) "
            "WHERE email IS NOT NULL AND email <> ''"
        );

    // Unique phone index: multiple empty values are allowed
    TModeler::start()
        .geTdb(User::tms.dbId())
        .executeSQL(
            "CREATE UNIQUE INDEX IF NOT EXISTS "
            "ngoma_user_phone_unique_idx "
            "ON ngoma_models_User(phone) "
            "WHERE phone IS NOT NULL AND phone <> ''"
        );
}
