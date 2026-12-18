
#ifndef MODELS_H
#define MODELS_H

#include <QObject>
#include <QString>
#include <model/TModel.hpp>

// TModeler C++ (Eclipse) : mêmes packages qu'en Kotlin (ai.tambo.tmodeler.*)
using namespace ai::tambo::tmodeler;

// EXISTING EXAMPLE MODEL
class Note : public TModel<Note> {
    TM_SCHEMA(Note, "ngoma.models", TF(title), TF(content))

public:
    TextField title;
    TextField content;
};


// MODULE 1 — USER
class User : public TModel<User> {
    TM_SCHEMA(User, "ngoma.models",
              TF(fullName), TF(bio), TF(email), TF(phone),
              TF(passwordHash), TF(avatarPath),
              TF(createdAt), TF(updatedAt), TF(deletedAt), TF(isDeleted))

public:
    TextField fullName = init<TextField>().defaults("").len(120).notNull();
    TextField bio = init<TextField>().defaults("").len(500);

    // Either email or phone can identify an account
    // Uniqueness is enforced through partial SQLite indexes
    TextField email = init<TextField>().defaults("").len(190);
    TextField phone = init<TextField>().defaults("").len(32);

    TextField passwordHash = init<TextField>().defaults("").len(255).notNull();
    TextField avatarPath = init<TextField>().defaults("").len(500);

    TimeField createdAt = init<TimeField>().defaults(TimeField::now());
    TimeField updatedAt = init<TimeField>().defaults(TimeField::now());
    TimeField deletedAt;

    BoolField isDeleted = init<BoolField>().defaults(false);

    int userId() const { return key().get(); }
};


// MODULE 2 — MESSAGING 
//   - Conversation.createdBy -> User (modele partage de Group 1)
//   - ConversationMember conserve les reglages personnels par utilisateur
//   - lastReadAt (TimeField) remplace le compteur unread ; valeur initiale = joinedAt
//   - Message.edited / Message.deleted restent des BoolField
//   - unicite (conversation, user) et (message, user, emoji) appliquee dans le repository

class Conversation : public TModel<Conversation> {
    TM_SCHEMA(Conversation, "ngoma.models",
              TF(title), TF(isGroup), TF(createdBy), TF(createdAt), TF(updatedAt))

    TextField title = init<TextField>().defaults("").len(150);
    BoolField isGroup = init<BoolField>().defaults(false);
    ModelField<User> createdBy = init<ModelField<User>>().onDelete(TF::SET_NULL);
    TimeField createdAt = init<TimeField>().defaults(TimeField::now());
    TimeField updatedAt = init<TimeField>().defaults(TimeField::now());
};

class ConversationMember : public TModel<ConversationMember> {
    TM_SCHEMA(ConversationMember, "ngoma.models",
              TF(conversation), TF(user), TF(lastReadAt),
              TF(pinned), TF(muted), TF(archived), TF(joinedAt))

    ModelField<Conversation> conversation = init<ModelField<Conversation>>().onDelete(TF::CASCADE);
    ModelField<User> user = init<ModelField<User>>().onDelete(TF::CASCADE);
    TimeField lastReadAt = init<TimeField>().defaults(TimeField::now());
    BoolField pinned = init<BoolField>().defaults(false);
    BoolField muted = init<BoolField>().defaults(false);
    BoolField archived = init<BoolField>().defaults(false);
    TimeField joinedAt = init<TimeField>().defaults(TimeField::now());
};

class Message : public TModel<Message> {
    TM_SCHEMA(Message, "ngoma.models",
              TF(conversation), TF(author), TF(text), TF(time),
              TF(replyTo), TF(edited), TF(deleted))

    ModelField<Conversation> conversation = init<ModelField<Conversation>>().onDelete(TF::CASCADE);
    ModelField<User> author = init<ModelField<User>>().onDelete(TF::CASCADE);
    TextField text = init<TextField>().defaults("").len(5000);
    TimeField time = init<TimeField>().defaults(TimeField::now());
    ModelField<Message> replyTo = init<ModelField<Message>>().onDelete(TF::SET_NULL);
    BoolField edited = init<BoolField>().defaults(false);
    BoolField deleted = init<BoolField>().defaults(false);
};

class Reaction : public TModel<Reaction> {
    TM_SCHEMA(Reaction, "ngoma.models",
              TF(message), TF(user), TF(emoji), TF(createdAt))

    ModelField<Message> message = init<ModelField<Message>>().onDelete(TF::CASCADE);
    ModelField<User> user = init<ModelField<User>>().onDelete(TF::CASCADE);
    TextField emoji = init<TextField>().defaults("").len(32).notNull();
    TimeField createdAt = init<TimeField>().defaults(TimeField::now());
};

// MODULE 3 — PUBLICATIONS 
class Post : public TModel<Post> {
    TM_SCHEMA(Post, "ngoma.models",
              TF(author), TF(caption), TF(mediaType),
              TF(mediaPath), TF(createdAt), TF(updatedAt), TF(edited))

public:
    ModelField<User> author =
        init<ModelField<User>>().onDelete(TF::CASCADE);

    TextField caption = init<TextField>().defaults("");

    // Allowed values: none, photo, video
    TextField mediaType = init<TextField>().defaults("none");

    // Local file path or URI. No unsupported FileField assumed
    TextField mediaPath = init<TextField>().defaults("");

    TimeField createdAt =
        init<TimeField>().format(TF::DATE_TIME).defaults(TimeField::now());

    TimeField updatedAt =
        init<TimeField>().format(TF::DATE_TIME).defaults(TimeField::now());

    // Set once the caption is modified, same behaviour as Message
    BoolField edited = init<BoolField>().defaults(false);
};


class Comment : public TModel<Comment> {
    TM_SCHEMA(Comment, "ngoma.models",
              TF(post), TF(author), TF(parentComment),
              TF(content), TF(createdAt), TF(updatedAt),
              TF(edited), TF(deleted))

public:
    ModelField<Post> post =
        init<ModelField<Post>>().onDelete(TF::CASCADE);

    ModelField<User> author =
        init<ModelField<User>>().onDelete(TF::CASCADE);

    // Optional parent comment for a reply
    ModelField<Comment> parentComment =
        init<ModelField<Comment>>().onDelete(TF::CASCADE);

    TextField content = init<TextField>().defaults("");

    TimeField createdAt =
        init<TimeField>().format(TF::DATE_TIME).defaults(TimeField::now());

    TimeField updatedAt =
        init<TimeField>().format(TF::DATE_TIME).defaults(TimeField::now());

    // Editing / soft deletion, same behaviour as Message
    BoolField edited = init<BoolField>().defaults(false);
    BoolField deleted = init<BoolField>().defaults(false);
};


class Like : public TModel<Like> {
    TM_SCHEMA(Like, "ngoma.models",
              TF(user), TF(post), TF(comment), TF(createdAt))

public:
    ModelField<User> user =
        init<ModelField<User>>().onDelete(TF::CASCADE);

    // A Like targets either a Post or a Comment, never both.
    ModelField<Post> post =
        init<ModelField<Post>>().onDelete(TF::CASCADE);

    ModelField<Comment> comment =
        init<ModelField<Comment>>().onDelete(TF::CASCADE);

    TimeField createdAt =
        init<TimeField>().format(TF::DATE_TIME).defaults(TimeField::now());
};


// DATABASE
// 2: Comment.edited / Comment.deleted
// 3: Post.edited
constexpr int NGOMA_DB_VERSION = 3;

// dbDir empty: default user data directory (QStandardPaths).
void initTModeler(const QString& dbDir = QString());

#endif 
