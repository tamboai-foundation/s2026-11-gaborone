// Test de fumée du module 1 (utilisateurs).
//
// Cible optionnelle, absente du build par défaut :
//   cmake -S . -B build -DNGOMA_BUILD_SMOKE_TEST=ON
//   cmake --build build --target userSmokeTest
//   QT_QPA_PLATFORM=offscreen ./build/userSmokeTest

#include <QCoreApplication>
#include <QDebug>
#include <QSettings>
#include <QStandardPaths>

#include "accountbridge.h"
#include "models.h"
#include "passwords.h"
#include "userrepository.h"

#include <string>

namespace {

int failures = 0;

void check(bool condition, const char *label)
{
    if (condition) {
        qInfo().noquote() << "ok  -" << label;
    } else {
        qCritical().noquote() << "FAIL-" << label;
        ++failures;
    }
}

} // namespace

int main(int argc, char *argv[])
{
    QCoreApplication app(argc, argv);
    app.setOrganizationName("TAMBOaiTest");
    app.setApplicationName("NGomaUserSmoke");

    QStandardPaths::setTestModeEnabled(true);

    initTModeler();
    User::tms.all(); // crée la table au premier usage
    User::tms.clear();

    UserRepository repository;

    const QString email = QStringLiteral("test@example.com");
    const QString phone = QStringLiteral("+241000001");
    const QString password = QStringLiteral("secret123");

    const auto registration = repository.signUp(QStringLiteral("Test User"), email, phone, password);
    check(registration.ok(), "inscription acceptée");
    if (!registration.ok())
        return 1;

    const int userId = registration.user.id;
    check(userId > 0, "identifiant attribué");
    check(registration.user.fullName == QStringLiteral("Test User"), "nom conservé");

    const auto duplicate = repository.signUp(QStringLiteral("Bis"), QStringLiteral("TEST@example.com"), {}, password);
    check(!duplicate.ok(), "e-mail en double refusé");

    const auto duplicatePhone = repository.signUp(QStringLiteral("Tél"), QStringLiteral("tel@example.com"), phone, password);
    check(!duplicatePhone.ok(), "téléphone en double refusé");

    const auto noPhone1 = repository.signUp(QStringLiteral("Sans téléphone 1"), QStringLiteral("sanstel1@example.com"), {}, password);
    const auto noPhone2 = repository.signUp(QStringLiteral("Sans téléphone 2"), QStringLiteral("sanstel2@example.com"), {}, password);
    check(noPhone1.ok() && noPhone2.ok(), "plusieurs comptes sans téléphone acceptés");

    bool emptyPhoneReadable = false;
    for (const UserDTO &entry : repository.search(QString())) {
        if (entry.id == noPhone1.user.id)
            emptyPhoneReadable = entry.phone.isEmpty();
    }
    check(emptyPhoneReadable, "annuaire tolère un téléphone vide");

    const auto shortPassword = repository.signUp(QStringLiteral("Court"), QStringLiteral("court@example.com"), {}, QStringLiteral("123"));
    check(!shortPassword.ok(), "mot de passe trop court refusé");

    const auto wrongPassword = repository.login(email, QStringLiteral("mauvais"));
    check(!wrongPassword.ok(), "mauvais mot de passe refusé");

    const auto byEmail = repository.login(email, password);
    check(byEmail.ok(), "connexion par e-mail");

    const auto byPhone = repository.login(phone, password);
    check(byPhone.ok(), "connexion par téléphone");

    {
        // US-07 : la session est conservée dans QSettings. Une nouvelle
        // instance du pont simule un redémarrage de l'application.
        AccountBridge bridge;
        check(bridge.login(email, password), "session ouverte via le pont");
        check(bridge.me() == userId, "session associée au compte");
        check(bridge.user().toMap().value(QStringLiteral("email")).toString() == email,
              "profil exposé au pont");

        AccountBridge restarted;
        check(restarted.me() == userId, "session restaurée après redémarrage");
        check(restarted.user().toMap().value(QStringLiteral("fullName")).toString()
                  == QStringLiteral("Test User"),
              "profil rechargé depuis la session");

        restarted.logout();
        AccountBridge afterLogout;
        check(afterLogout.me() == 0, "déconnexion efface la session");
    }

    User probe;
    auto loaded = User::tms.with(probe)
                            .lazy()
                            .filter(probe.email == ("'" + email.toStdString() + "'"))
                            .build();
    check(!loaded.empty(), "utilisateur relu depuis SQLite");
    if (!loaded.empty()) {
        const QString stored = QString::fromStdString(loaded.first_cp().passwordHash.get());
        check(stored != password, "mot de passe non stocké en clair");
        check(stored.startsWith(QStringLiteral("pbkdf2_sha256$")), "mot de passe salé et haché");
    }

    QString error;
    check(repository.updateProfile(userId, QStringLiteral("Nom Modifié"), QStringLiteral("Nouvelle bio"), &error),
          "profil modifié");
    check(!repository.updateProfile(userId, QStringLiteral("   "), {}, &error), "nom vide refusé");

    const auto refreshed = repository.byId(userId);
    check(refreshed.ok() && refreshed.user.fullName == QStringLiteral("Nom Modifié"), "modification visible");
    check(refreshed.ok() && refreshed.user.bio == QStringLiteral("Nouvelle bio"), "bio enregistrée");

    check(repository.updateProfile(userId,
                                   QStringLiteral("Nom Modifié"),
                                   QStringLiteral("Nouvelle bio"),
                                   QStringLiteral("test@example.com"),
                                   QStringLiteral("+241000002"),
                                   QStringLiteral("/tmp/avatar.png"),
                                   &error),
          "profil complet modifié");
    const auto extended = repository.byId(userId);
    check(extended.ok() && extended.user.phone == QStringLiteral("+241000002"), "téléphone modifié");
    check(extended.ok() && extended.user.avatarPath == QStringLiteral("/tmp/avatar.png"), "avatar modifié");

    const auto other = repository.signUp(QStringLiteral("Autre"), QStringLiteral("autre@example.com"), QStringLiteral("+241000099"), password);
    check(other.ok(), "second compte créé");
    check(!repository.updateProfile(userId,
                                    QStringLiteral("Nom Modifié"),
                                    QStringLiteral("Nouvelle bio"),
                                    QStringLiteral("autre@example.com"),
                                    QStringLiteral("+241000002"),
                                    QStringLiteral("/tmp/avatar.png"),
                                    &error),
          "e-mail déjà pris refusé à la modification");
    check(!repository.updateProfile(userId,
                                    QStringLiteral("Nom Modifié"),
                                    QStringLiteral("Nouvelle bio"),
                                    QStringLiteral("test@example.com"),
                                    QStringLiteral("+241000099"),
                                    QStringLiteral("/tmp/avatar.png"),
                                    &error),
          "téléphone déjà pris refusé à la modification");
    check(!repository.updateProfile(userId,
                                    QStringLiteral("Nom Modifié"),
                                    QStringLiteral("Nouvelle bio"),
                                    QStringLiteral("pas-un-email"),
                                    QStringLiteral("+241000002"),
                                    QStringLiteral("/tmp/avatar.png"),
                                    &error),
          "e-mail invalide refusé à la modification");

    check(repository.updateProfile(userId,
                                   QStringLiteral("Nom Modifié"),
                                   QString(),
                                   QStringLiteral("test@example.com"),
                                   QString(),
                                   QString(),
                                   &error),
          "champs facultatifs vidés");
    const auto cleared = repository.byId(userId);
    check(cleared.ok() && cleared.user.bio.isEmpty(), "bio effacée");
    check(cleared.ok() && cleared.user.phone.isEmpty(), "téléphone effacé");
    check(cleared.ok() && cleared.user.avatarPath.isEmpty(), "avatar effacé");

    check(repository.updateProfile(userId, QStringLiteral("Nom Modifié"), QStringLiteral("Nouvelle bio"), &error),
          "bio restaurée");

    check(!repository.search(QStringLiteral("Modifié")).isEmpty(), "recherche par nom");
    check(!repository.search(QStringLiteral("Nouvelle")).isEmpty(), "recherche par bio");

    check(repository.softDelete(userId, &error), "suppression du compte");

    bool anonymised = false;
    for (const User &user : User::tms.all()) {
        if (user.key().get() != userId)
            continue;
        try {
            anonymised = user.bio.get().empty()
                && user.phone.get().empty()
                && user.avatarPath.get().empty();
        } catch (const std::bad_any_cast &) {
            anonymised = true;
        }
    }
    check(anonymised, "bio, téléphone et avatar anonymisés");

    check(!repository.byId(userId).ok(), "profil supprimé introuvable");
    check(!repository.login(email, password).ok(), "connexion refusée après suppression");
    check(repository.search(QStringLiteral("Modifié")).isEmpty(), "compte supprimé absent de la recherche");

    {
        AccountBridge bridge;
        check(!bridge.login(email, password), "pont refuse un compte supprimé");
        check(!bridge.error().isEmpty(), "message d'erreur du pont");

        // Une session restaurée pointant vers un compte supprimé est purgée.
        {
            QSettings settings;
            settings.setValue(QStringLiteral("session/userId"), userId);
            settings.sync();
        }

        AccountBridge stale;
        check(stale.me() == 0, "session d'un compte supprimé ignorée");

        QSettings verify;
        check(!verify.contains(QStringLiteral("session/userId")), "session périmée effacée");
    }

    const auto passwordHash = passwords::hash(password);
    check(passwords::verify(password, passwordHash), "vérification du hachage");
    check(!passwords::verify(QStringLiteral("autre"), passwordHash), "hachage rejette un autre mot de passe");

    if (failures == 0)
        qInfo("Tous les tests du module utilisateurs sont passés.");

    return failures == 0 ? 0 : 1;
}
