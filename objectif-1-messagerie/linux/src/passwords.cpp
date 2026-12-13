#include "passwords.h"

#include <QByteArray>
#include <QCryptographicHash>
#include <QRandomGenerator>
#include <QStringList>

#include <cstring>

namespace {

constexpr int kIterations = 120000;
constexpr int kSaltBytes = 16;
constexpr int kKeyBytes = 32;
constexpr int kBlockBytes = 32; // SHA-256

QByteArray hmacSha256(const QByteArray &key, const QByteArray &message)
{
    constexpr int blockSize = 64;

    QByteArray k = key;
    if (k.size() > blockSize)
        k = QCryptographicHash::hash(k, QCryptographicHash::Sha256);
    if (k.size() < blockSize)
        k.append(QByteArray(blockSize - k.size(), '\0'));

    QByteArray innerPad(blockSize, '\0');
    QByteArray outerPad(blockSize, '\0');
    for (int i = 0; i < blockSize; ++i) {
        innerPad[i] = static_cast<char>(k[i] ^ 0x36);
        outerPad[i] = static_cast<char>(k[i] ^ 0x5c);
    }

    const QByteArray inner = QCryptographicHash::hash(innerPad + message, QCryptographicHash::Sha256);
    return QCryptographicHash::hash(outerPad + inner, QCryptographicHash::Sha256);
}

// PBKDF2-HMAC-SHA256 (RFC 8018), une seule longueur de sortie de 32 octets.
QByteArray deriveKey(const QByteArray &password, const QByteArray &salt, int iterations)
{
    QByteArray blockIndex(4, '\0');
    blockIndex[0] = static_cast<char>((1u >> 24) & 0xff);
    blockIndex[1] = static_cast<char>((1u >> 16) & 0xff);
    blockIndex[2] = static_cast<char>((1u >> 8) & 0xff);
    blockIndex[3] = static_cast<char>(1u & 0xff);

    QByteArray u = hmacSha256(password, salt + blockIndex);
    QByteArray result = u;
    for (int i = 1; i < iterations; ++i) {
        u = hmacSha256(password, u);
        for (int j = 0; j < result.size(); ++j)
            result[j] = static_cast<char>(result[j] ^ u[j]);
    }
    return result.left(kKeyBytes);
}

bool constantTimeEquals(const QByteArray &a, const QByteArray &b)
{
    if (a.size() != b.size())
        return false;

    unsigned char diff = 0;
    for (int i = 0; i < a.size(); ++i)
        diff |= static_cast<unsigned char>(a[i] ^ b[i]);
    return diff == 0;
}

QByteArray randomSalt()
{
    QByteArray salt(kSaltBytes, '\0');
    for (int i = 0; i < kSaltBytes; ++i)
        salt[i] = static_cast<char>(QRandomGenerator::system()->bounded(256));
    return salt;
}

} // namespace

namespace passwords {

QString hash(const QString &plain)
{
    const QByteArray salt = randomSalt();
    const QByteArray key = deriveKey(plain.toUtf8(), salt, kIterations);

    return QStringLiteral("pbkdf2_sha256$%1$%2$%3")
        .arg(kIterations)
        .arg(QString::fromLatin1(salt.toBase64()))
        .arg(QString::fromLatin1(key.toBase64()));
}

bool verify(const QString &plain, const QString &stored)
{
    const QStringList parts = stored.split(QLatin1Char('$'));
    if (parts.size() != 4 || parts[0] != QStringLiteral("pbkdf2_sha256"))
        return false;

    bool ok = false;
    const int iterations = parts[1].toInt(&ok);
    if (!ok || iterations <= 0)
        return false;

    const QByteArray salt = QByteArray::fromBase64(parts[2].toLatin1());
    const QByteArray expected = QByteArray::fromBase64(parts[3].toLatin1());
    if (salt.isEmpty() || expected.isEmpty())
        return false;

    const QByteArray actual = deriveKey(plain.toUtf8(), salt, iterations);
    return constantTimeEquals(actual, expected);
}

} // namespace passwords
