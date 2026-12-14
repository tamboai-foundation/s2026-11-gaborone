#ifndef USERREPOSITORY_H
#define USERREPOSITORY_H

#include <QList>
#include <QString>
#include <QVariantMap>

// Projection d'un User pour l'interface (le pont QML ne voit jamais TModeler).
struct UserDTO {
    int id = 0;
    QString fullName;
    QString bio;
    QString email;
    QString phone;
    QString avatarPath;
    qint64 joinedAt = 0; // millisecondes depuis l'époque (format attendu par QML)

    bool isValid() const { return id > 0; }
    QVariantMap toMap() const;
};

// Accès aux utilisateurs (module 1). Toutes les règles de gestion du compte
// sont appliquées ici, pas dans les écrans : BR-01 (e-mail unique), BR-02
// (mot de passe haché), BR-03 (seul le propriétaire modifie son profil) et
// BR-18 (suppression douce avec anonymisation).
class UserRepository
{
public:
    struct Result {
        UserDTO user;
        QString error;

        bool ok() const { return user.isValid(); }
    };

    Result signUp(const QString &fullName,
                  const QString &email,
                  const QString &phone,
                  const QString &password);

    // identifier : e-mail ou téléphone.
    Result login(const QString &identifier, const QString &password);

    Result byId(int id);
    QList<UserDTO> search(const QString &query);

    bool updateProfile(int id, const QString &fullName, const QString &bio, QString *error = nullptr);
    bool updateProfile(int id,
                       const QString &fullName,
                       const QString &bio,
                       const QString &email,
                       const QString &phone,
                       const QString &avatarPath,
                       QString *error = nullptr);
    bool softDelete(int id, QString *error = nullptr);

    bool emailExists(const QString &email);

    // Jeu de démonstration (section 9 du document de conception) : deux
    // utilisateurs et plus, adresses @example.com, mot de passe « ngoma123 ».
    // Retirable : NGOMA_NO_SEED=1 désactive l'amorçage.
    static void seedDemoUsers();
};

#endif // USERREPOSITORY_H
