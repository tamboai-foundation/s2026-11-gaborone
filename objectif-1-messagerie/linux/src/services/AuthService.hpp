#ifndef AUTHSERVICE_HPP
#define AUTHSERVICE_HPP

#include <QObject>
#include <QVariant>
#include <QVariantMap>
#include <QSettings>
#include <QString>

#include "models.h"
#include "services/PasswordHasher.hpp"
#include "services/TimeUtils.hpp"
#include "services/UserService.hpp"

// Account handling: registration, login, session persistence and profile
// updates. The session only stores the current user id in QSettings.
class AuthService {
public:
    AuthService()
    {
        restoreSession();
    }

    int currentUserId() const { return m_currentUserId; }
    bool isLoggedIn() const { return m_currentUserId > 0; }

    User currentUser() const
    {
        if (!isLoggedIn()) {
            return User();
        }
        return UserService::findById(m_currentUserId);
    }

    QVariantMap currentUserMap() const
    {
        const User user = currentUser();
        if (!UserService::isValid(user) || ngoma::toBool(user.isDeleted)) {
            return {};
        }
        return UserService::toMap(user);
    }

    // A null QObject pointer converts to QML `null` when logged out.
    QVariant currentUserVariant() const
    {
        const QVariantMap map = currentUserMap();
        if (map.isEmpty()) {
            return QVariant::fromValue<QObject*>(nullptr);
        }
        return map;
    }

    bool restoreSession()
    {
        QSettings settings;
        const int id = settings.value(QStringLiteral("session/userId"), 0).toInt();
        if (id <= 0) {
            m_currentUserId = 0;
            return false;
        }

        const User user = UserService::findById(id);
        if (!UserService::isValid(user) || ngoma::toBool(user.isDeleted)) {
            m_currentUserId = 0;
            settings.remove(QStringLiteral("session/userId"));
            return false;
        }

        m_currentUserId = id;
        return true;
    }

    bool registerUser(const QString& name, const QString& identifier,
                      const QString& password, QString* error = nullptr)
    {
        const QString fullName = name.trimmed();
        const QString account = identifier.trimmed();
        const QString pwd = password;

        if (fullName.isEmpty()) {
            return fail(error, QStringLiteral("Le nom est obligatoire."));
        }
        if (account.isEmpty()) {
            return fail(error, QStringLiteral("Indiquez un e-mail ou un téléphone."));
        }
        if (pwd.size() < 4) {
            return fail(error, QStringLiteral("Le mot de passe doit contenir au moins 4 caractères."));
        }
        if (UserService::isValid(UserService::findByIdentifier(account))) {
            return fail(error, QStringLiteral("Un compte existe déjà avec cet identifiant."));
        }

        const bool isEmail = account.contains('@');

        User user;
        user.fullName = ngoma::dbText(fullName);
        user.bio = "";
        user.email = isEmail ? ngoma::dbText(account.toLower()) : "";
        user.phone = isEmail ? "" : ngoma::dbText(account);
        user.passwordHash = ngoma::hashPassword(pwd).toStdString();
        user.avatarPath = "";
        user.createdAt.set(ngoma::now());
        user.updatedAt.set(ngoma::now());
        user.isDeleted.set(false);

        if (user.save() == 0) {
            return fail(error, QStringLiteral("Impossible de créer le compte."));
        }

        setSession(user.key().get());
        return true;
    }

    bool login(const QString& identifier, const QString& password, QString* error = nullptr)
    {
        const User user = UserService::findByIdentifier(identifier);
        if (!UserService::isValid(user) || ngoma::toBool(user.isDeleted)) {
            return fail(error, QStringLiteral("Identifiant ou mot de passe incorrect."));
        }
        if (!ngoma::verifyPassword(password, ngoma::toQString(user.passwordHash))) {
            return fail(error, QStringLiteral("Identifiant ou mot de passe incorrect."));
        }

        setSession(user.key().get());
        return true;
    }

    void logout()
    {
        m_currentUserId = 0;
        QSettings settings;
        settings.remove(QStringLiteral("session/userId"));
    }

    bool updateProfile(const QString& name, const QString& bio)
    {
        User user = currentUser();
        if (!UserService::isValid(user)) {
            return false;
        }

        const QString fullName = name.trimmed();
        if (!fullName.isEmpty()) {
            user.fullName = ngoma::dbText(fullName);
        }
        user.bio = ngoma::dbText(bio.trimmed());
        user.updatedAt.set(ngoma::now());

        return user.update() > 0;
    }

    // Soft deletion: the row is kept, the account can no longer log in.
    bool deleteAccount()
    {
        User user = currentUser();
        if (!UserService::isValid(user)) {
            return false;
        }

        user.isDeleted.set(true);
        user.deletedAt.set(ngoma::now());
        user.updatedAt.set(ngoma::now());
        user.update();

        logout();
        return true;
    }

private:
    void setSession(int userId)
    {
        m_currentUserId = userId;
        QSettings settings;
        settings.setValue(QStringLiteral("session/userId"), userId);
    }

    static bool fail(QString* error, const QString& message)
    {
        if (error) {
            *error = message;
        }
        return false;
    }

    int m_currentUserId = 0;
};

#endif // AUTHSERVICE_HPP
