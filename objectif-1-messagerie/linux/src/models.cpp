#include "models.h"

#include <QDir>
#include <QStandardPaths>
#include <string>

TM_MANAGER(Note)
TM_MANAGER(User)

void initTModeler()
{
    const QString dir = QStandardPaths::writableLocation(QStandardPaths::AppDataLocation) + "/db";
    QDir().mkpath(dir);

    TModeler::start()
        .init(Tdb::Builder()
                  .type(Tdb::Type::SQLITE)
                  .dbDir(dir.toStdString())
                  .dbName("ngoma-" + std::to_string(NGOMA_DB_VERSION) + ".db")
                  .accept("ngoma.models")
                  .get());

    // Crée la table dès le démarrage, puis l'index non unique du téléphone
    // (la contrainte `indexed` de TModeler est inutilisable ici, cf. models.h).
    User::tms.all();
    TModeler::start()
        .geTdb(User::tms.dbId())
        .executeSQL("CREATE INDEX IF NOT EXISTS ngoma_models_User_phone_idx "
                    "ON ngoma_models_User(phone)");
}
