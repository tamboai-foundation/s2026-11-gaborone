#ifndef MODELS_H
#define MODELS_H

#include <QObject>

#include <model/TModel.hpp>

// ---------------------------------------------------------------------------
// Module 1 - Gestion des utilisateurs (Group 1)
// Modele partage : toutes les autres entites referencent cet utilisateur.
// ---------------------------------------------------------------------------
class User : public TModel<User> {
    TM_SCHEMA(User, "ngoma.models",
              TF(fullName), TF(bio), TF(email), TF(phone),
              TF(passwordHash), TF(avatarPath),
              TF(createdAt), TF(updatedAt), TF(deletedAt), TF(isDeleted))

public:
    TextField fullName = init<TextField>().defaults("").len(120).notNull();
    TextField bio = init<TextField>().defaults("").len(500);

    // Email et telephone sont les identifiants de connexion uniques.
    TextField email = init<TextField>().defaults("").len(190).unique().notNull();
    TextField phone = init<TextField>().defaults("").len(32).unique().notNull();

    TextField passwordHash = init<TextField>().defaults("").len(255).notNull();
    TextField avatarPath = init<TextField>().defaults("").len(500);

    TimeField createdAt = init<TimeField>().defaults(TimeField::now());
    TimeField updatedAt = init<TimeField>().defaults(TimeField::now());
    TimeField deletedAt;                                    // nullable (soft delete)
    BoolField isDeleted = init<BoolField>().defaults(false);

    // Cle primaire technique auto-incrementee.
    int userId() const { return key().get(); }
};

// ---------------------------------------------------------------------------
// Module 2 - Messagerie (InboxService)
// Modele partage : Conversation, ConversationMember, Message, Reaction
// ---------------------------------------------------------------------------
// Decisions validees avec le Team Lead :
//   - Conversation.createdBy -> User (modele partage de Group 1)
//   - ConversationMember conserve les reglages personnels par utilisateur
//   - lastReadAt (TimeField) remplace le compteur unread ; valeur initiale = joinedAt
//   - Message.edited / Message.deleted restent des BoolField (pas de dates nullables)
//   - unicite (conversation, user) et (message, user, emoji) appliquee dans le repository
//     (TModeler ne supporte pas les contraintes UNIQUE composites)
// ---------------------------------------------------------------------------

class Conversation : public TModel<Conversation> {
    TM_SCHEMA(Conversation, "ngoma.models",
              TF(title), TF(isGroup), TF(createdBy), TF(createdAt), TF(updatedAt))

    TextField title = init<TextField>().defaults("").len(150);
    BoolField isGroup = init<BoolField>().defaults(false);  // false = conversation directe (1-1)
    ModelField<User> createdBy = init<ModelField<User>>().onDelete(TF::SET_NULL).indexed(true);
    TimeField createdAt = init<TimeField>().defaults(TimeField::now());
    TimeField updatedAt = init<TimeField>().defaults(TimeField::now());  // derniere activite (tri inbox)
};

class ConversationMember : public TModel<ConversationMember> {
    TM_SCHEMA(ConversationMember, "ngoma.models",
              TF(conversation), TF(user), TF(lastReadAt),
              TF(pinned), TF(muted), TF(archived), TF(joinedAt))

    ModelField<Conversation> conversation = init<ModelField<Conversation>>().onDelete(TF::CASCADE).indexed(true);
    ModelField<User> user = init<ModelField<User>>().onDelete(TF::CASCADE).indexed(true);
    TimeField lastReadAt = init<TimeField>().defaults(TimeField::now());  // initialise a l'adhesion
    BoolField pinned = init<BoolField>().defaults(false);
    BoolField muted = init<BoolField>().defaults(false);
    BoolField archived = init<BoolField>().defaults(false);
    TimeField joinedAt = init<TimeField>().defaults(TimeField::now());

    // Unicite (conversation, user) : verifiee dans le repository avant insertion.
};

class Message : public TModel<Message> {
    TM_SCHEMA(Message, "ngoma.models",
              TF(conversation), TF(author), TF(text), TF(time),
              TF(replyTo), TF(edited), TF(deleted))

    ModelField<Conversation> conversation = init<ModelField<Conversation>>().onDelete(TF::CASCADE).indexed(true);
    ModelField<User> author = init<ModelField<User>>().onDelete(TF::CASCADE).indexed(true);
    TextField text = init<TextField>().defaults("").len(5000);
    TimeField time = init<TimeField>().defaults(TimeField::now());  // date d'envoi
    ModelField<Message> replyTo = init<ModelField<Message>>().onDelete(TF::SET_NULL);  // null = pas de reponse
    BoolField edited = init<BoolField>().defaults(false);
    BoolField deleted = init<BoolField>().defaults(false);          // soft delete
};

class Reaction : public TModel<Reaction> {
    TM_SCHEMA(Reaction, "ngoma.models",
              TF(message), TF(user), TF(emoji), TF(createdAt))

    ModelField<Message> message = init<ModelField<Message>>().onDelete(TF::CASCADE).indexed(true);
    ModelField<User> user = init<ModelField<User>>().onDelete(TF::CASCADE).indexed(true);
    TextField emoji = init<TextField>().defaults("").len(32).notNull();
    TimeField createdAt = init<TimeField>().defaults(TimeField::now());

    // Unicite (message, user, emoji) : verifiee dans le repository avant insertion.
};

// Incrementer quand on change volontairement la version de la base.
constexpr int NGOMA_DB_VERSION = 3;

void initTModeler();

#endif // MODELS_H
