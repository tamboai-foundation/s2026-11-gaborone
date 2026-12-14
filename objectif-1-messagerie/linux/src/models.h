#ifndef MODELS_H
#define MODELS_H

#include <QObject>

#include <model/TModel.hpp>

// Modèle d'exemple TModeler.
class Note : public TModel<Note> {
    TM_SCHEMA(Note, "ngoma.models", TF(title), TF(content))

    TextField title;
    TextField content;
};

// Module 1 — Gestion des utilisateurs.
//
// Entité d'identité partagée par les trois modules : les conversations, les
// messages et les publications la référencent par un ModelField<User>.
class User : public TModel<User> {
    TM_SCHEMA(User, "ngoma.models",
              TF(fullName), TF(bio), TF(email), TF(phone),
              TF(passwordHash), TF(avatarPath),
              TF(createdAt), TF(updatedAt), TF(deletedAt), TF(isDeleted))

public:
    TextField fullName = init<TextField>().defaults("").len(120).notNull();
    TextField bio = init<TextField>().defaults("").len(500);
    // `unique` crée un index unique SQLite. Un champ texte vide est stocké
    // comme NULL : plusieurs comptes peuvent donc rester sans téléphone,
    // tandis qu'un e-mail ou un numéro renseigné reste unique.
    TextField email = init<TextField>().defaults("").len(190).unique().notNull();
    TextField phone = init<TextField>().defaults("").len(32).unique();
    TextField passwordHash = init<TextField>().defaults("").len(255).notNull();
    TextField avatarPath = init<TextField>().defaults("").len(500);
    TimeField createdAt = init<TimeField>().defaults(TimeField::now());
    TimeField updatedAt = init<TimeField>().defaults(TimeField::now());
    TimeField deletedAt;                                   // nullable : suppression douce
    BoolField isDeleted = init<BoolField>().defaults(false);

    // L'identifiant technique (clé primaire auto-incrémentée) est `key()`.
    int userId() const { return key().get(); }
};

// Incrémenter pour repartir d'une base vide.
constexpr int NGOMA_DB_VERSION = 1;

void initTModeler();

#endif // MODELS_H
