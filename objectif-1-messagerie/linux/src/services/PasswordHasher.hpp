#ifndef PASSWORDHASHER_HPP
#define PASSWORDHASHER_HPP

#include <cstring>

#include <QByteArray>
#include <QCryptographicHash>
#include <QRandomGenerator>
#include <QString>
#include <QStringList>

// Salted SHA-256 password hashing. The stored value is "saltHex$hashHex".
namespace ngoma {

inline QString hashPassword(const QString& password)
{
    QByteArray salt(16, 0);
    for (int i = 0; i < salt.size(); i += 4) {
        const quint32 value = QRandomGenerator::global()->generate();
        std::memcpy(salt.data() + i, &value, 4);
    }

    const QByteArray hash = QCryptographicHash::hash(
        salt + password.toUtf8(), QCryptographicHash::Sha256);

    return QString::fromLatin1(salt.toHex()) + "$"
        + QString::fromLatin1(hash.toHex());
}

inline bool verifyPassword(const QString& password, const QString& stored)
{
    const QStringList parts = stored.split('$');
    if (parts.size() != 2) {
        return false;
    }

    const QByteArray salt = QByteArray::fromHex(parts.at(0).toLatin1());
    const QByteArray hash = QCryptographicHash::hash(
        salt + password.toUtf8(), QCryptographicHash::Sha256);

    return QString::fromLatin1(hash.toHex()) == parts.at(1);
}

} // namespace ngoma

#endif // PASSWORDHASHER_HPP
