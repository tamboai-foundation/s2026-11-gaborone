#include "accountbridge.h"

#include <QSettings>

namespace {
const char *kSessionKey = "session/userId";
}

AccountBridge::AccountBridge(QObject *parent)
    : QObject(parent)
{
    // La session est rechargée dès la construction pour que `user` soit déjà
    // disponible si un écran est créé avant l'appel à restoreSession().
    restoreSession();
}

QVariant AccountBridge::user() const
{
    return m_user.isValid() ? QVariant(m_user.toMap()) : QVariant();
}

int AccountBridge::me() const
{
    return m_user.id;
}

QString AccountBridge::error() const
{
    return m_error;
}

int AccountBridge::revision() const
{
    return m_revision;
}

QVariant AccountBridge::restoreSession()
{
    QSettings settings;
    const int id = settings.value(QLatin1String(kSessionKey), 0).toInt();

    if (id <= 0) {
        if (m_user.isValid()) {
            m_user = {};
            emit userChanged();
        }
        return {};
    }

    const auto result = m_repository.byId(id);
    if (!result.ok()) {
        settings.remove(QLatin1String(kSessionKey));
        if (m_user.isValid()) {
            m_user = {};
            emit userChanged();
        }
        return {};
    }

    setUser(result.user);
    touch();
    return m_user.toMap();
}

bool AccountBridge::login(const QString &identifier, const QString &password)
{
    setError({});
    const auto result = m_repository.login(identifier, password);
    if (!result.ok()) {
        setError(result.error);
        return false;
    }

    setUser(result.user);
    persistSession(result.user.id);
    touch();
    return true;
}

bool AccountBridge::signUp(const QString &fullName,
                           const QString &email,
                           const QString &phone,
                           const QString &password)
{
    setError({});
    const auto result = m_repository.signUp(fullName, email, phone, password);
    if (!result.ok()) {
        setError(result.error);
        return false;
    }

    setUser(result.user);
    persistSession(result.user.id);
    touch();
    return true;
}

void AccountBridge::logout()
{
    QSettings settings;
    settings.remove(QLatin1String(kSessionKey));

    if (m_user.isValid()) {
        m_user = {};
        emit userChanged();
    }
    setError({});
    touch();
}

bool AccountBridge::updateProfile(const QString &fullName,
                                  const QString &bio,
                                  const QString &email,
                                  const QString &phone,
                                  const QString &avatarPath)
{
    setError({});
    if (!m_user.isValid()) {
        setError(QStringLiteral("Vous devez être connecté."));
        return false;
    }

    QString error;
    if (!m_repository.updateProfile(m_user.id, fullName, bio, email, phone, avatarPath, &error)) {
        setError(error);
        return false;
    }

    const auto refreshed = m_repository.byId(m_user.id);
    if (refreshed.ok())
        setUser(refreshed.user);
    touch();
    return true;
}

bool AccountBridge::deleteAccount()
{
    setError({});
    if (!m_user.isValid()) {
        setError(QStringLiteral("Vous devez être connecté."));
        return false;
    }

    QString error;
    if (!m_repository.softDelete(m_user.id, &error)) {
        setError(error);
        return false;
    }

    logout();
    return true;
}

QVariantList AccountBridge::users(const QString &query)
{
    QVariantList list;
    const auto users = m_repository.search(query);
    list.reserve(users.size());
    for (const UserDTO &user : users)
        list.append(user.toMap());
    return list;
}

QVariant AccountBridge::userById(int id)
{
    const auto result = m_repository.byId(id);
    return result.ok() ? QVariant(result.user.toMap()) : QVariant();
}

void AccountBridge::clearError()
{
    setError({});
}

void AccountBridge::setUser(const UserDTO &user)
{
    const bool changed = user.id != m_user.id
        || user.fullName != m_user.fullName
        || user.bio != m_user.bio
        || user.email != m_user.email
        || user.phone != m_user.phone
        || user.avatarPath != m_user.avatarPath;

    m_user = user;
    if (changed)
        emit userChanged();
}

void AccountBridge::setError(const QString &error)
{
    if (m_error == error)
        return;
    m_error = error;
    emit errorChanged();
}

void AccountBridge::touch()
{
    ++m_revision;
    emit revisionChanged();
}

void AccountBridge::persistSession(int id)
{
    QSettings settings;
    settings.setValue(QLatin1String(kSessionKey), id);
}
