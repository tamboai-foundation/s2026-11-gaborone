#include "models.h"

#include <QDir>
#include <QStandardPaths>
#include <string>

// Register all models
TM_MANAGER(Note)

TM_MANAGER(User)

TM_MANAGER(Conversation)
TM_MANAGER(ConversationMember)
TM_MANAGER(Message)
TM_MANAGER(Reaction)

TM_MANAGER(Post)
TM_MANAGER(Comment)
TM_MANAGER(Like)


namespace {
// Executes a raw SQL statement against the database of a given model.
void createIndex(const std::string& dbId, const char* sql)
{
    TModeler::start().geTdb(dbId).executeSQL(sql);
}
}


void initTModeler(const QString& dbDir)
{
    // Create the application database directory.
    const QString dir = dbDir.isEmpty()
        ? QStandardPaths::writableLocation(QStandardPaths::AppDataLocation) + "/db"
        : dbDir;

    QDir().mkpath(dir);

    // Initialize SQLite and register the shared model package.
    // The SQLite driver ignores dbDir and opens dbName as-is, so the full
    // path is passed as dbName; otherwise the database lands in the cwd.
    TModeler::start()
        .init(Tdb::Builder()
                  .type(Tdb::Type::SQLITE)
                  .dbDir(dir.toStdString())
                  .dbName((dir + "/ngoma-" + QString::number(NGOMA_DB_VERSION) + ".db").toStdString())
                  .accept("ngoma.models")
                  .get());

    // Create/initialize tables (User first: other tables reference it)
    User::tms.all();

    // Messaging
    Conversation::tms.all();
    ConversationMember::tms.all();
    Message::tms.all();
    Reaction::tms.all();

    Post::tms.all();
    Comment::tms.all();
    Like::tms.all();


    // Keep the existing Note table while the example is still used
    Note::tms.all();

    // Foreign key indexes.
    // TModeler's Field::indexed() writes an invalid "INDEX" token inside the
    // column definition, so indexes are created explicitly here instead.
    createIndex(Conversation::tms.dbId(),
                "CREATE INDEX IF NOT EXISTS ngoma_conversation_createdby_idx "
                "ON ngoma_models_Conversation(createdBy)");

    createIndex(ConversationMember::tms.dbId(),
                "CREATE INDEX IF NOT EXISTS ngoma_conversationmember_conversation_idx "
                "ON ngoma_models_ConversationMember(conversation)");
    createIndex(ConversationMember::tms.dbId(),
                "CREATE INDEX IF NOT EXISTS ngoma_conversationmember_user_idx "
                "ON ngoma_models_ConversationMember(user)");

    // One membership row per (conversation, user)
    createIndex(ConversationMember::tms.dbId(),
                "CREATE UNIQUE INDEX IF NOT EXISTS ngoma_conversationmember_unique_idx "
                "ON ngoma_models_ConversationMember(conversation, user)");

    createIndex(Message::tms.dbId(),
                "CREATE INDEX IF NOT EXISTS ngoma_message_conversation_idx "
                "ON ngoma_models_Message(conversation)");
    createIndex(Message::tms.dbId(),
                "CREATE INDEX IF NOT EXISTS ngoma_message_author_idx "
                "ON ngoma_models_Message(author)");

    createIndex(Reaction::tms.dbId(),
                "CREATE INDEX IF NOT EXISTS ngoma_reaction_message_idx "
                "ON ngoma_models_Reaction(message)");
    createIndex(Reaction::tms.dbId(),
                "CREATE INDEX IF NOT EXISTS ngoma_reaction_user_idx "
                "ON ngoma_models_Reaction(user)");

    // Unique email index: multiple empty values are allowed
    createIndex(User::tms.dbId(),
                "CREATE UNIQUE INDEX IF NOT EXISTS "
                "ngoma_user_email_unique_idx "
                "ON ngoma_models_User(email) "
                "WHERE email IS NOT NULL AND email <> ''");

    // Unique phone index: multiple empty values are allowed
    createIndex(User::tms.dbId(),
                "CREATE UNIQUE INDEX IF NOT EXISTS "
                "ngoma_user_phone_unique_idx "
                "ON ngoma_models_User(phone) "
                "WHERE phone IS NOT NULL AND phone <> ''");
}
