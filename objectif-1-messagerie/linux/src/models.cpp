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

    // La bibliothèque précompilée ignore `dbDir` : elle ouvre `dbName` tel
    // quel. On fournit donc un chemin absolu pour éviter qu'une base soit
    // créée dans le répertoire courant (et dupliquée selon l'endroit d'où
    // l'application est lancée).
    const QString path = dir + "/ngoma-" + QString::number(NGOMA_DB_VERSION) + ".db";

    TModeler::start()
        .init(Tdb::Builder()
                  .type(Tdb::Type::SQLITE)
                  .dbDir(dir.toStdString())
                  .dbName(path.toStdString())
                  .accept("ngoma.models")
                  .get());
}
