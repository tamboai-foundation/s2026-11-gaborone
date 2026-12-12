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
    TimeField joinedAt = init<TimeField>().format(TF::DATE_TIME);
};

// ---------------------------------------------------------------------------
// Module 2 SI - Messagerie (Group 2)
// Ameliore par rapport a la proposition initiale :
//   - ConversationMember pour les reglages personnels (pinned/muted/archived/unread)
//   - TimeField (DATE_TIME) au lieu d'IntField pour les timestamps
//   - ModelField<Message> replyTo avec SET_NULL (FK typee)
//   - onDelete CASCADE / SET_NULL pour l'integrite referentielle
//   - index sur les FK pour les requetes (messages d'une conversation, etc.)
//   - Reaction en entite separee (on sait qui a reagi) plutot qu'un compteur
// ---------------------------------------------------------------------------

class Conversation : public TModel<Conversation> {
    TM_SCHEMA(Conversation, "ngoma.models", TF(title), TF(isGroup), TF(createdAt), TF(updatedAt))

    TextField title;
    BoolField isGroup;                       // false = conversation directe (1-1)
    TimeField createdAt = init<TimeField>().format(TF::DATE_TIME);
    TimeField updatedAt = init<TimeField>().format(TF::DATE_TIME);  // derniere activite (tri inbox)
};

class ConversationMember : public TModel<ConversationMember> {
    TM_SCHEMA(ConversationMember, "ngoma.models", TF(conversation), TF(user), TF(unread), TF(pinned), TF(muted), TF(archived), TF(joinedAt))

    ModelField<Conversation> conversation = init<ModelField<Conversation>>().onDelete(TF::CASCADE).indexed(true);
    ModelField<User> user = init<ModelField<User>>().onDelete(TF::CASCADE).indexed(true);
    IntField unread;
    BoolField pinned;
    BoolField muted;
    BoolField archived;
    TimeField joinedAt = init<TimeField>().format(TF::DATE_TIME);
};

class Message : public TModel<Message> {
    TM_SCHEMA(Message, "ngoma.models", TF(conversation), TF(author), TF(text), TF(time), TF(replyTo), TF(edited), TF(deleted), TF(editedAt))

    ModelField<Conversation> conversation = init<ModelField<Conversation>>().onDelete(TF::CASCADE).indexed(true);
    ModelField<User> author = init<ModelField<User>>().onDelete(TF::CASCADE).indexed(true);
    TextField text;
    TimeField time = init<TimeField>().format(TF::DATE_TIME);   // date d'envoi
    ModelField<Message> replyTo = init<ModelField<Message>>().onDelete(TF::SET_NULL);  // 0/null = pas de reponse
    BoolField edited;
    BoolField deleted;                      // soft delete : garde la place, vide le texte
    TimeField editedAt = init<TimeField>().format(TF::DATE_TIME);
};

class Reaction : public TModel<Reaction> {
    TM_SCHEMA(Reaction, "ngoma.models", TF(message), TF(user), TF(emoji), TF(createdAt))

    ModelField<Message> message = init<ModelField<Message>>().onDelete(TF::CASCADE).indexed(true);
    ModelField<User> user = init<ModelField<User>>().onDelete(TF::CASCADE).indexed(true);
    TextField emoji;
    TimeField createdAt = init<TimeField>().format(TF::DATE_TIME);
};

// Incrémenter pour repartir d'une base vide.
constexpr int NGOMA_DB_VERSION = 3;

void initTModeler();

#endif // MODELS_H
