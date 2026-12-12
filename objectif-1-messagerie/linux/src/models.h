#ifndef MODELS_H
#define MODELS_H

#include <QObject>

#include <model/TModel.hpp>

// ---------------------------------------------------------------------------
// Module 1 SI - Gestion des utilisateurs (Group 1)
// Reference pour les FK du module messagerie.
// ---------------------------------------------------------------------------
class User : public TModel<User> {
    TM_SCHEMA(User, "ngoma.models", TF(name), TF(bio), TF(joinedAt))

    TextField name;
    TextField bio;
    IntField joinedAt;   // timestamp (ms)
};

// ---------------------------------------------------------------------------
// Module 2 SI - Messagerie (Group 2)
// ---------------------------------------------------------------------------
class Conversation : public TModel<Conversation> {
    TM_SCHEMA(Conversation, "ngoma.models", TF(title), TF(pinned), TF(muted), TF(archived), TF(unread), TF(createdAt))

    TextField title;
    BoolField pinned;
    BoolField muted;
    BoolField archived;
    IntField unread;
    IntField createdAt;  // timestamp (ms)
};

class Message : public TModel<Message> {
    TM_SCHEMA(Message, "ngoma.models", TF(conversation), TF(author), TF(text), TF(time), TF(replyTo), TF(edited), TF(deleted), TF(reactions))

    ModelField<Conversation> conversation;   // FK -> Conversation
    ModelField<User> author;                 // FK -> User
    TextField text;
    IntField time;                          // timestamp (ms)
    IntField replyTo;                       // 0 = pas de reponse
    BoolField edited;
    BoolField deleted;
    JsonField reactions;                    // { emoji: count } (version embarquee)
};

class Reaction : public TModel<Reaction> {
    TM_SCHEMA(Reaction, "ngoma.models", TF(message), TF(user), TF(emoji))

    ModelField<Message> message;             // FK -> Message
    ModelField<User> user;                   // FK -> User
    TextField emoji;
};

// Incrémenter pour repartir d'une base vide.
constexpr int NGOMA_DB_VERSION = 2;

void initTModeler();

#endif // MODELS_H
