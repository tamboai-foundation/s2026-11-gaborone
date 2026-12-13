#ifndef ACCOUNTBRIDGE_H
#define ACCOUNTBRIDGE_H

#include <QObject>
#include <QString>
#include <QVariant>
#include <QVariantList>
#include <QVariantMap>

#include "userrepository.h"

// Pont QML <-> TModeler pour le module 1 (gestion des utilisateurs).
//
// Il expose les mêmes données que la partie « compte » du MockBridge
// (id, name, bio, joinedAt) mais les lit et les écrit dans la base TModeler.
// Enregistré comme singleton QML sous le nom `Account` (import Ngoma 1.0).
class AccountBridge : public QObject
{
    Q_OBJECT
    Q_PROPERTY(QVariant user READ user NOTIFY userChanged)
    Q_PROPERTY(int me READ me NOTIFY userChanged)
    Q_PROPERTY(QString error READ error NOTIFY errorChanged)
    Q_PROPERTY(int revision READ revision NOTIFY revisionChanged)

public:
    explicit AccountBridge(QObject *parent = nullptr);

    QVariant user() const;
    int me() const;
    QString error() const;
    int revision() const;

    // Session (US-07 : elle survit au redémarrage).
    Q_INVOKABLE QVariant restoreSession();
    Q_INVOKABLE bool login(const QString &identifier, const QString &password);
    Q_INVOKABLE bool signUp(const QString &fullName,
                            const QString &email,
                            const QString &phone,
                            const QString &password);
    Q_INVOKABLE void logout();

    // Profil (US-03, US-06).
    Q_INVOKABLE bool updateProfile(const QString &fullName,
                                   const QString &bio,
                                   const QString &email,
                                   const QString &phone,
                                   const QString &avatarPath);
    Q_INVOKABLE bool deleteAccount();

    // Annuaire (US-04, US-05).
    Q_INVOKABLE QVariantList users(const QString &query);
    Q_INVOKABLE QVariant userById(int id);

    Q_INVOKABLE void clearError();

signals:
    void userChanged();
    void errorChanged();
    void revisionChanged();

private:
    void setUser(const UserDTO &user);
    void setError(const QString &error);
    void touch();
    void persistSession(int id);

    UserRepository m_repository;
    UserDTO m_user;
    QString m_error;
    int m_revision = 0;
};

#endif // ACCOUNTBRIDGE_H
