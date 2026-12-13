#ifndef PASSWORDS_H
#define PASSWORDS_H

#include <QString>

// Hachage des mots de passe — règle BR-02 : jamais de mot de passe en clair.
//
// Format stocké : pbkdf2_sha256$<itérations>$<sel base64>$<empreinte base64>
namespace passwords {

QString hash(const QString &plain);

bool verify(const QString &plain, const QString &stored);

} // namespace passwords

#endif // PASSWORDS_H
