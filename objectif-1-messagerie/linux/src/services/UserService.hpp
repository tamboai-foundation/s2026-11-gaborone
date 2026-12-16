#ifndef USERSERVICE_HPP
#define USERSERVICE_HPP

#include <algorithm>
#include <string>
#include <vector>

#include <QVariantList>
#include <QVariantMap>

#include "models.h"
#include "services/TimeUtils.hpp"

// Read access to the User model, shaped the way the QML layer expects it:
// { id, name, bio, joinedAt }.
class UserService {
public:
    static QVariantMap toMap(User user)
    {
        QVariantMap map;
        map["id"] = user.key().get();
        map["name"] = ngoma::toQString(user.fullName);
        map["bio"] = ngoma::toQString(user.bio);
        map["joinedAt"] = ngoma::toMillis(user.createdAt);
        return map;
    }

    static User findById(int id)
    {
        return User::tms.get(id);
    }

    static bool isValid(User user)
    {
        return !user.isNull() && !user.key().empty();
    }

    static User findByEmail(const QString& email)
    {
        const std::string needle = email.trimmed().toLower().toStdString();
        for (auto& user : User::tms.all()) {
            if (ngoma::toBool(user.isDeleted)) {
                continue;
            }
            if (ngoma::toQString(user.email).toLower().toStdString() == needle) {
                return user;
            }
        }
        return User();
    }

    static User findByPhone(const QString& phone)
    {
        const std::string needle = phone.trimmed().toStdString();
        for (auto& user : User::tms.all()) {
            if (ngoma::toBool(user.isDeleted)) {
                continue;
            }
            if (ngoma::toQString(user.phone).toStdString() == needle) {
                return user;
            }
        }
        return User();
    }

    // Email when the identifier contains '@', phone otherwise.
    static User findByIdentifier(const QString& identifier)
    {
        const QString trimmed = identifier.trimmed();
        if (trimmed.isEmpty()) {
            return User();
        }
        return trimmed.contains('@') ? findByEmail(trimmed) : findByPhone(trimmed);
    }

    // Exact (case-insensitive) full name lookup, used when a conversation is
    // created from a person's name.
    static User findByName(const QString& name, int excludeId = 0)
    {
        const QString needle = name.trimmed().toLower();
        for (auto& user : User::tms.all()) {
            if (ngoma::toBool(user.isDeleted) || user.key().get() == excludeId) {
                continue;
            }
            if (ngoma::toQString(user.fullName).toLower() == needle) {
                return user;
            }
        }
        return User();
    }

    // All users (current one first), optionally filtered on name or bio.
    static std::vector<User> search(const QString& query, int currentUserId)
    {
        const QString needle = query.trimmed().toLower();

        std::vector<User> result;
        for (auto& user : User::tms.all()) {
            if (ngoma::toBool(user.isDeleted)) {
                continue;
            }
            if (!needle.isEmpty()) {
                const QString name = ngoma::toQString(user.fullName).toLower();
                const QString bio = ngoma::toQString(user.bio).toLower();
                if (!name.contains(needle) && !bio.contains(needle)) {
                    continue;
                }
            }
            result.push_back(user);
        }

        std::sort(result.begin(), result.end(), [currentUserId](const User& a, const User& b) {
            const bool aMe = a.key().get() == currentUserId;
            const bool bMe = b.key().get() == currentUserId;
            if (aMe != bMe) {
                return aMe;
            }
            return ngoma::toQString(a.fullName).toLower()
                < ngoma::toQString(b.fullName).toLower();
        });

        return result;
    }

    static QVariantList searchMaps(const QString& query, int currentUserId)
    {
        QVariantList list;
        for (auto& user : search(query, currentUserId)) {
            list.append(toMap(user));
        }
        return list;
    }

    static QString nameOf(int id)
    {
        const User user = findById(id);
        if (!isValid(user)) {
            return QStringLiteral("Utilisateur");
        }
        return ngoma::toQString(user.fullName);
    }
};

#endif // USERSERVICE_HPP
