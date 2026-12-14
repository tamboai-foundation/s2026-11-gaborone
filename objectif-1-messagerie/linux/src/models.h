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
// Entité d'identité partagée par les conversations, les messages et les
// publications : chacun de ces modèles référencera User par un
// ModelField<User>. Voir docs/m1-utilisateurs.md pour le catalogue complet,
// les relations et les règles de gestion.
class User : public TModel<User> {
    TM_SCHEMA(User, "ngoma.models",
              TF(fullName), TF(bio), TF(email), TF(phone),
              TF(passwordHash), TF(avatarPath),
              TF(createdAt), TF(updatedAt), TF(deletedAt), TF(isDeleted))

public:
    TextField fullName = init<TextField>().defaults("").len(120).notNull();
    TextField bio = init<TextField>().defaults("").len(500);
    // `unique` crée un index unique sous SQLite. Un champ texte vide est
    // stocké comme NULL, donc plusieurs comptes peuvent rester sans
    // téléphone, tandis qu'un numéro renseigné ne peut appartenir qu'à un
    // seul compte.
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

// Incrémenter uniquement si une colonne existante change de type ou
// disparaît. Ajouter une table (comme `User`) ne nécessite pas de reset :
// la table est créée à la première utilisation.
constexpr int NGOMA_DB_VERSION = 1;

void initTModeler();

#endif // MODELS_H
