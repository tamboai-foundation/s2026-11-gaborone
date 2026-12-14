#include "userrepository.h"

#include "models.h"
#include "passwords.h"

#include <modeler/TModeler.h>

#include <QDebug>
#include <QRandomGenerator>
#include <QRegularExpression>
#include <QStringList>
#include <QtGlobal>

#include <chrono>
#include <string>

namespace {

constexpr int kMaxName = 120;
constexpr int kMaxBio = 500;
constexpr int kMaxPhone = 32;
constexpr int kMinPassword = 6;
constexpr auto kDemoPassword = "ngoma123";

QString fromStd(const std::string &value)
{
    return QString::fromStdString(value);
}

std::string toStd(const QString &value)
{
    return value.toStdString();
}

// Certains champs texte facultatifs restent « nuls » tant qu'ils n'ont pas
// été affectés : `get()` lève alors std::bad_any_cast. On les lit comme des
// chaînes vides.
std::string textValue(const TextField &field)
{
    try {
        return field.get();
    } catch (const std::bad_any_cast &) {
        return {};
    }
}

std::string textValue(const TimeField &field)
{
    try {
        return field.get();
    } catch (const std::bad_any_cast &) {
        return {};
    }
}

// TModeler encadre déjà les valeurs texte de guillemets dans le SQL, sauf
// lorsqu'elles contiennent « @ » (il les prend alors pour des références).
// On pré-encadre donc uniquement ces valeurs pour obtenir un littéral SQL.
std::string filterText(const std::string &value)
{
    if (value.find('@') == std::string::npos)
        return value;

    std::string escaped;
    escaped.reserve(value.size() + 2);
    for (char c : value) {
        if (c == '\'')
            escaped += "''";
        else
            escaped += c;
    }
    return "'" + escaped + "'";
}

// TModeler omet les chaînes vides du UPDATE : un champ facultatif vidé
// conserverait son ancienne valeur. On remet explicitement ces colonnes à
// zéro après l'enregistrement.
bool clearOptionalFields(int id, bool clearBio, bool clearPhone, bool clearAvatar)
{
    if (!clearBio && !clearPhone && !clearAvatar)
        return true;

    QStringList assignments;
    if (clearBio)
        assignments << QStringLiteral("bio = ''");
    // `phone` est unique : une chaîne vide serait refusée dès le deuxième
    // compte sans téléphone. On écrit NULL, valeur admise plusieurs fois.
    if (clearPhone)
        assignments << QStringLiteral("phone = NULL");
    if (clearAvatar)
        assignments << QStringLiteral("avatarPath = ''");

    const QString table = QString::fromStdString(User::tms.name());
    const QString sql = QStringLiteral("UPDATE %1 SET %2 WHERE _id = %3")
                            .arg(table, assignments.join(QStringLiteral(", ")))
                            .arg(id);

    return TModeler::start().geTdb(User::tms.dbId()).executeSQL(sql.toStdString());
}

qint64 toMilliseconds(const TimeField &field)
{
    if (textValue(field).empty())
        return 0;

    const auto timePoint = field.time();
    return std::chrono::duration_cast<std::chrono::milliseconds>(timePoint.time_since_epoch()).count();
}

UserDTO toDto(const User &user)
{
    UserDTO dto;
    dto.id = user.key().get();
    dto.fullName = fromStd(textValue(user.fullName));
    dto.bio = fromStd(textValue(user.bio));
    dto.email = fromStd(textValue(user.email));
    dto.phone = fromStd(textValue(user.phone));
    dto.avatarPath = fromStd(textValue(user.avatarPath));
    dto.joinedAt = toMilliseconds(user.createdAt);
    return dto;
}

bool isActive(const User &user)
{
    return !user.key().empty() && !user.isDeleted.is();
}

bool emailUsedByOther(const QString &email, int id)
{
    const std::string normalized = filterText(toStd(email.trimmed().toLower()));
    if (normalized.empty())
        return false;

    User probe;
    const Tlist<User> found = User::tms.with(probe)
                                  .lazy()
                                  .filter(probe.email == normalized)
                                  .build();
    for (const User &user : found) {
        if (user.key().get() != id && isActive(user))
            return true;
    }
    return false;
}

bool phoneUsedByOther(const QString &phone, int id)
{
    const QString normalized = phone.trimmed();
    if (normalized.isEmpty())
        return false;

    User probe;
    const Tlist<User> found = User::tms.with(probe)
                                  .lazy()
                                  .filter(probe.phone == filterText(toStd(normalized)))
                                  .build();
    for (const User &user : found) {
        if (user.key().get() != id && isActive(user))
            return true;
    }
    return false;
}

// Retourne un utilisateur actif (non supprimé) ou un objet nul.
User findActiveById(int id)
{
    User probe;
    return User::tms.with(probe)
        .lazy()
        .filter((probe.isDeleted == false) && (probe.key() == id))
        .build()
        .first_cp();
}

bool isValidEmail(const QString &email)
{
    static const QRegularExpression pattern(QStringLiteral("^[^@\\s]+@[^@\\s]+\\.[^@\\s]+$"));
    return pattern.match(email).hasMatch();
}

} // namespace

QVariantMap UserDTO::toMap() const
{
    QVariantMap map;
    map.insert(QStringLiteral("id"), id);
    map.insert(QStringLiteral("name"), fullName);
    map.insert(QStringLiteral("fullName"), fullName);
    map.insert(QStringLiteral("bio"), bio);
    map.insert(QStringLiteral("email"), email);
    map.insert(QStringLiteral("phone"), phone);
    map.insert(QStringLiteral("avatar"), avatarPath.isEmpty() ? QVariant() : QVariant(avatarPath));
    map.insert(QStringLiteral("joinedAt"), joinedAt);
    return map;
}

UserRepository::Result UserRepository::signUp(const QString &fullName,
                                              const QString &email,
                                              const QString &phone,
                                              const QString &password)
{
    const QString name = fullName.trimmed();
    const QString normalizedEmail = email.trimmed().toLower();
    const QString normalizedPhone = phone.trimmed();

    if (name.isEmpty())
        return {{}, QStringLiteral("Le nom est obligatoire.")};
    if (name.size() > kMaxName)
        return {{}, QStringLiteral("Le nom est trop long (120 caractères maximum).")};
    if (!isValidEmail(normalizedEmail))
        return {{}, QStringLiteral("Une adresse e-mail valide est obligatoire.")};
    if (normalizedPhone.size() > kMaxPhone)
        return {{}, QStringLiteral("Le numéro de téléphone est trop long (32 caractères maximum).")};
    if (password.size() < kMinPassword)
        return {{}, QStringLiteral("Le mot de passe doit contenir au moins 6 caractères.")};
    if (emailExists(normalizedEmail))
        return {{}, QStringLiteral("Cet e-mail est déjà utilisé.")};
    if (phoneUsedByOther(normalizedPhone, 0))
        return {{}, QStringLiteral("Ce numéro de téléphone est déjà utilisé.")};

    User user;
    user.fullName = toStd(name);
    user.email = toStd(normalizedEmail);
    user.phone = toStd(normalizedPhone);
    user.passwordHash = toStd(passwords::hash(password));
    user.createdAt = TimeField::now();
    user.updatedAt = TimeField::now();
    user.isDeleted = false;

    if (user.save() <= 0)
        return {{}, QStringLiteral("Impossible de créer le compte.")};

    return {toDto(user), {}};
}

UserRepository::Result UserRepository::login(const QString &identifier, const QString &password)
{
    const QString value = identifier.trimmed();
    if (value.isEmpty())
        return {{}, QStringLiteral("Saisissez votre e-mail ou votre téléphone.")};

    User probe;
    Tlist<User> found;

    if (value.contains(QLatin1Char('@'))) {
        const std::string email = filterText(toStd(value.toLower()));
        found = User::tms.with(probe)
                    .lazy()
                    .filter((probe.isDeleted == false) && (probe.email == email))
                    .build();
    } else {
        const std::string phone = filterText(toStd(value));
        found = User::tms.with(probe)
                    .lazy()
                    .filter((probe.isDeleted == false) && (probe.phone == phone))
                    .build();
    }

    // Message volontairement identique pour un identifiant inconnu et un
    // mauvais mot de passe.
    const QString failure = QStringLiteral("Identifiant ou mot de passe incorrect.");

    if (found.empty())
        return {{}, failure};

    const User user = found.first_cp();
    if (!isActive(user))
        return {{}, failure};

    if (!passwords::verify(password, fromStd(textValue(user.passwordHash))))
        return {{}, failure};

    return {toDto(user), {}};
}

UserRepository::Result UserRepository::byId(int id)
{
    const User user = findActiveById(id);
    if (!isActive(user))
        return {{}, QStringLiteral("Utilisateur introuvable.")};

    return {toDto(user), {}};
}

QList<UserDTO> UserRepository::search(const QString &query)
{
    const QString trimmed = query.trimmed();
    QList<UserDTO> result;

    User probe;
    Tlist<User> users;

    if (trimmed.isEmpty()) {
        users = User::tms.with(probe)
                    .lazy()
                    .filter(probe.isDeleted == false)
                    .order(+probe.fullName)
                    .build();
    } else {
        const std::string pattern = filterText(toStd(QStringLiteral("%") + trimmed + QStringLiteral("%")));
        users = User::tms.with(probe)
                    .lazy()
                    .filter((probe.isDeleted == false)
                            && ((probe.fullName % pattern) || (probe.bio % pattern)))
                    .order(+probe.fullName)
                    .build();
    }

    result.reserve(static_cast<int>(users.size()));
    for (const User &user : users) {
        if (isActive(user))
            result.append(toDto(user));
    }
    return result;
}

bool UserRepository::updateProfile(int id, const QString &fullName, const QString &bio, QString *error)
{
    // Conserve les champs non modifiés par l'appel court (utilisé par les
    // tests et les anciens appelants).
    const auto current = byId(id);
    if (!current.ok()) {
        if (error)
            *error = current.error;
        return false;
    }

    return updateProfile(id, fullName, bio, current.user.email, current.user.phone, current.user.avatarPath, error);
}

bool UserRepository::updateProfile(int id,
                                   const QString &fullName,
                                   const QString &bio,
                                   const QString &email,
                                   const QString &phone,
                                   const QString &avatarPath,
                                   QString *error)
{
    const QString name = fullName.trimmed();
    const QString description = bio.trimmed();
    const QString normalizedEmail = email.trimmed().toLower();
    const QString normalizedPhone = phone.trimmed();
    const QString normalizedAvatar = avatarPath.trimmed();

    if (name.isEmpty()) {
        if (error)
            *error = QStringLiteral("Le nom ne peut pas être vide.");
        return false;
    }
    if (name.size() > kMaxName) {
        if (error)
            *error = QStringLiteral("Le nom est trop long (120 caractères maximum).");
        return false;
    }
    if (description.size() > kMaxBio) {
        if (error)
            *error = QStringLiteral("La description est trop longue (500 caractères maximum).");
        return false;
    }
    if (!isValidEmail(normalizedEmail)) {
        if (error)
            *error = QStringLiteral("Une adresse e-mail valide est obligatoire.");
        return false;
    }
    if (normalizedPhone.size() > kMaxPhone) {
        if (error)
            *error = QStringLiteral("Le numéro de téléphone est trop long (32 caractères maximum).");
        return false;
    }
    if (normalizedAvatar.size() > 500) {
        if (error)
            *error = QStringLiteral("Le chemin de l'avatar est trop long (500 caractères maximum).");
        return false;
    }

    User user = findActiveById(id);
    if (!isActive(user)) {
        if (error)
            *error = QStringLiteral("Utilisateur introuvable.");
        return false;
    }

    if (emailUsedByOther(normalizedEmail, id)) {
        if (error)
            *error = QStringLiteral("Cet e-mail est déjà utilisé.");
        return false;
    }

    if (phoneUsedByOther(normalizedPhone, id)) {
        if (error)
            *error = QStringLiteral("Ce numéro de téléphone est déjà utilisé.");
        return false;
    }

    user.fullName = toStd(name);
    user.bio = toStd(description);
    user.email = toStd(normalizedEmail);
    user.phone = toStd(normalizedPhone);
    user.avatarPath = toStd(normalizedAvatar);
    user.updatedAt = TimeField::now();

    if (user.save() <= 0) {
        if (error)
            *error = QStringLiteral("Impossible d'enregistrer le profil.");
        return false;
    }

    if (!clearOptionalFields(id,
                             description.isEmpty(),
                             normalizedPhone.isEmpty(),
                             normalizedAvatar.isEmpty())) {
        if (error)
            *error = QStringLiteral("Impossible d'effacer les champs facultatifs.");
        return false;
    }

    if (error)
        error->clear();
    return true;
}

bool UserRepository::softDelete(int id, QString *error)
{
    User user = findActiveById(id);
    if (!isActive(user)) {
        if (error)
            *error = QStringLiteral("Utilisateur introuvable.");
        return false;
    }

    // BR-18 : suppression douce. Le compte reste en base pour que les
    // messages et publications passés gardent un auteur cohérent, mais il
    // disparaît de la recherche et ne peut plus se connecter.
    user.fullName = "Utilisateur supprimé";
    user.bio = "";
    user.avatarPath = "";
    user.phone = "";
    user.passwordHash = toStd(passwords::hash(QString::number(QRandomGenerator::global()->generate64())));
    user.email = toStd(QStringLiteral("deleted+%1@ngoma.local").arg(id));
    user.deletedAt = TimeField::now();
    user.updatedAt = TimeField::now();
    user.isDeleted = true;

    if (user.save() <= 0) {
        if (error)
            *error = QStringLiteral("Impossible de supprimer le compte.");
        return false;
    }

    // Anonymisation complète : TModeler omet les chaînes vides du UPDATE.
    if (!clearOptionalFields(id, true, true, true)) {
        if (error)
            *error = QStringLiteral("Impossible d'anonymiser le compte.");
        return false;
    }

    if (error)
        error->clear();
    return true;
}

bool UserRepository::emailExists(const QString &email)
{
    const std::string normalized = filterText(toStd(email.trimmed().toLower()));
    if (normalized.empty())
        return false;

    User probe;
    const Tlist<User> found = User::tms.with(probe)
                                  .lazy()
                                  .filter(probe.email == normalized)
                                  .build();
    return !found.empty();
}

void UserRepository::seedDemoUsers()
{
    if (qEnvironmentVariableIsSet("NGOMA_NO_SEED"))
        return;

    if (!User::tms.all().empty())
        return;

    struct Seed {
        const char *name;
        const char *email;
        const char *phone;
        const char *bio;
    };

    const Seed seeds[] = {
        {"Awa Traoré", "awa.traore@example.com", "+22370000001", "Développeuse mobile, Bamako."},
        {"Kofi Mensah", "kofi.mensah@example.com", "+233240000002", "Design et vidéo, Accra."},
        {"Fatou Diop", "fatou.diop@example.com", "+221770000003", "Étudiante en informatique, Dakar."},
        {"Moussa Keita", "moussa.keita@example.com", "+223760000004", "Cybersécurité."},
        {"Aïcha Bello", "aicha.bello@example.com", "+234810000005", "Passionnée de musique et de code."},
    };

    UserRepository repository;
    for (const Seed &seed : seeds) {
        const auto result = repository.signUp(QString::fromUtf8(seed.name),
                                              QString::fromUtf8(seed.email),
                                              QString::fromUtf8(seed.phone),
                                              QString::fromLatin1(kDemoPassword));
        if (!result.ok())
            qWarning("Seed utilisateur ignoré (%s) : %s",
                     seed.email,
                     qPrintable(result.error));
    }
}
