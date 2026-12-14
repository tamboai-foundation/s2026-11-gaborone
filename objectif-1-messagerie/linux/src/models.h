
#ifndef MODELS_H
#define MODELS_H

#include <QObject>
#include <model/TModel.hpp>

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



// MODULE 3 — PUBLICATIONS 
class Post : public TModel<Post> {
    TM_SCHEMA(Post, "ngoma.models",
              TF(author), TF(caption), TF(mediaType),
              TF(mediaPath), TF(createdAt), TF(updatedAt))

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
};


class Comment : public TModel<Comment> {
    TM_SCHEMA(Comment, "ngoma.models",
              TF(post), TF(author), TF(parentComment),
              TF(content), TF(createdAt), TF(updatedAt))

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
// Increment centrally only when a deliberate schema migration/reset is needed
constexpr int NGOMA_DB_VERSION = 1;

void initTModeler();

#endif 
