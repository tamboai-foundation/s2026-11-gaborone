# Module 1 — Gestion des utilisateurs

Ce document décrit l'entité `User`, ses attributs, ses relations et sa
déclaration TModeler C++. Il sert de référence pour l'implémentation du
module 1 (inscription, connexion, profil, recherche et suppression de
compte) dans l'application Linux Qt 6 / QML.

## 1. Périmètre

| ID | Besoin | État |
| --- | --- | --- |
| US-01 | Créer un compte avec nom complet, e-mail, téléphone et mot de passe | Fait |
| US-02 | Se connecter avec e-mail **ou** téléphone et mot de passe | Fait |
| US-03 | Consulter et modifier nom, bio, e-mail, téléphone et avatar | Fait |
| US-04 | Rechercher des utilisateurs par nom ou bio | Fait |
| US-05 | Ouvrir le profil public d'un utilisateur | Fait |
| US-06 | Supprimer son compte après confirmation | Fait (suppression douce) |
| US-07 | Conserver la session après redémarrage | Fait (`QSettings`) |

Les conversations, messages et publications restent simulés
(`qml/MockBridge.qml`) : ils appartiennent aux modules 2 et 3.

## 2. Entité `User`

| Attribut | Type | Contraintes | Rôle |
| --- | --- | --- | --- |
| `id` | `INTEGER` | clé primaire auto-incrémentée | Identifiant technique (hérité de `TModel`) |
| `fullName` | `TEXT(120)` | obligatoire | Nom affiché |
| `bio` | `TEXT(500)` | facultatif | Description publique |
| `email` | `TEXT(190)` | unique, requis, minuscules | Identifiant principal |
| `phone` | `TEXT(32)` | unique, facultatif | Identifiant alternatif |
| `passwordHash` | `TEXT(255)` | requis | Hachage salé, jamais en clair |
| `avatarPath` | `TEXT(500)` | facultatif | Chemin relatif du média |
| `createdAt` | `DATETIME` | defaut = maintenant | Date d'inscription |
| `updatedAt` | `DATETIME` | defaut = maintenant | Dernière mise à jour |
| `deletedAt` | `DATETIME` | nullable | Suppression douce |
| `isDeleted` | `BOOLEAN` | defaut = faux | Filtrage rapide |

Remarques :

- `email` est normalisé en minuscules avant stockage et avant comparaison.
- `email` et `phone` sont déclarés `unique` : SQLite crée automatiquement
  un index unique pour chacun.
- Un téléphone vide est stocké comme `NULL`, ce qui autorise plusieurs
  comptes sans téléphone tout en interdisant qu'un numéro renseigné soit
  partagé. Un numéro déjà utilisé est refusé par `UserRepository` avec un
  message explicite.
- La clé primaire TModeler est le champ technique `_id`, accessible par
  `key()` ; le champ public `id` est fourni par `TModel`.
- `passwordHash` contient `pbkdf2_sha256$<itérations>$<sel>$<hash>` (voir
  section 6).
- La suppression est **douce** : le compte est masqué, anonymisé et ne peut
  plus se connecter, mais les messages et publications passés gardent un
  auteur cohérent (BR-18).

## 3. Relations avec les autres entités

`User` est l'entité d'identité partagée par les trois modules. Les autres
modèles la référencent par un `ModelField<User>` ; les clés étrangères ne
sont pas encore créées dans ce module (M2/M3 restent mockés).

| Entité (module) | Champ | Cardinalité | Suppression |
| --- | --- | --- | --- |
| `ConversationMember` (M2) | `user` | N utilisateurs ↔ N conversations | `CASCADE` |
| `Message` (M2) | `sender` | 1 utilisateur → N messages | `CASCADE` |
| `Post` (M3) | `author` | 1 utilisateur → N publications | `CASCADE` |
| `Comment` (M3) | `author` | 1 utilisateur → N commentaires | `CASCADE` |
| `Like` (M3) | `user` | 1 utilisateur → N « j'aime » | `CASCADE` |
| `Conversation` (M2) | `createdBy` | 1 utilisateur → N conversations de groupe | `SET_NULL` |

Exemple de déclaration côté M2/M3 (non compilé dans ce module) :

```cpp
ModelField<User> sender = init<ModelField<User>>().onDelete(TF::CASCADE);
```

La suppression d'un `User` n'étant jamais physique (BR-18/BR-19), ces
cascades servent surtout de garde-fou pour une éventuelle purge
administrative.

## 4. Déclaration C++ TModeler

```cpp
class User : public TModel<User> {
    TM_SCHEMA(User, "ngoma.models",
              TF(fullName), TF(bio), TF(email), TF(phone),
              TF(passwordHash), TF(avatarPath),
              TF(createdAt), TF(updatedAt), TF(deletedAt), TF(isDeleted))

public:
    TextField fullName = init<TextField>().defaults("").len(120).notNull();
    TextField bio = init<TextField>().defaults("").len(500);
    TextField email = init<TextField>().defaults("").len(190).unique().notNull();
    TextField phone = init<TextField>().defaults("").len(32).unique();
    TextField passwordHash = init<TextField>().defaults("").len(255).notNull();
    TextField avatarPath = init<TextField>().defaults("").len(500);
    TimeField createdAt = init<TimeField>().defaults(TimeField::now());
    TimeField updatedAt = init<TimeField>().defaults(TimeField::now());
    TimeField deletedAt;                                   // nullable
    BoolField isDeleted = init<BoolField>().defaults(false);

    int userId() const { return key().get(); }
};
```

La déclaration complète se trouve dans `src/models.h`, l'enregistrement du
gestionnaire `TM_MANAGER(User)` et l'initialisation de la base dans
`src/models.cpp`. `NGOMA_DB_VERSION` reste à `1` : ajouter une nouvelle
table ne nécessite pas de reset (document de conception, §6.3) ; il faut
l'incrémenter uniquement si une colonne existante change de type ou
disparaît.

> **Note (bibliothèque TModeler précompilée).** La contrainte `indexed()`
> produit un `INDEX` en ligne dans le `CREATE TABLE`, que SQLite refuse.
> L'unicité de `email` et de `phone` passe donc par `unique()`, qui génère
> un index unique valide ; aucun index supplémentaire n'est créé à la main.

## 5. Règles de gestion

| Règle | Application dans le code |
| --- | --- |
| BR-01 : un e-mail et un téléphone = au plus un compte actif, e-mail stocké en minuscules | `UserRepository::signUp` et `updateProfile` valident, normalisent et vérifient l'unicité des deux identifiants |
| BR-02 : mot de passe haché et salé, jamais en clair | `src/passwords.cpp` (PBKDF2-HMAC-SHA256, 120 000 itérations) |
| BR-03 : seul le propriétaire modifie son profil, nom non vide | `AccountBridge::updateProfile` travaille sur `m_user.id`, `UserRepository` valide |
| BR-18 : suppression douce avec anonymisation | `UserRepository::softDelete` |
| BR-20 : horodatages cohérents convertis à la frontière | `TimeField` stocké en ISO-8601 UTC, conversion en millisecondes dans `UserDTO` |

Critères d'acceptation couverts par le test de fumée :

- inscription avec e-mail déjà utilisé → message d'erreur explicite ;
- inscription avec téléphone déjà utilisé → message d'erreur explicite ;
- plusieurs comptes sans téléphone restent possibles ;
- mauvais mot de passe → pas de session ;
- modification du profil visible immédiatement après rechargement ;
- compte supprimé : connexion refusée et absent de la recherche ;
- mot de passe stocké sous forme `pbkdf2_sha256$...`, différent du clair ;
- session restaurée par une nouvelle instance du pont (redémarrage simulé),
  effacée à la déconnexion, et purgée si le compte a été supprimé.

## 6. Implémentation

| Fichier | Contenu |
| --- | --- |
| `src/models.h` / `src/models.cpp` | Entité `User` et enregistrement du gestionnaire |
| `src/passwords.h` / `src/passwords.cpp` | Hachage et vérification PBKDF2 |
| `src/userrepository.h` / `src/userrepository.cpp` | Règles métier, recherche, suppression douce, jeu de démonstration |
| `src/accountbridge.h` / `src/accountbridge.cpp` | Singleton QML `Account` (session, profil, annuaire) |
| `src/main.cpp` | Initialisation de la base, amorçage, enregistrement de `Account` |
| `src/smoke_user.cpp` | Test de fumée optionnel du module |

### Hachage

Format stocké :

```
pbkdf2_sha256$<itérations>$<sel base64>$<hash base64>
```

Le sel est généré aléatoirement pour chaque compte. La vérification
recalcule le hash avec le même sel et compare en temps constant.

### Session

`AccountBridge` conserve l'identifiant connecté dans `QSettings` sous la clé
`session/userId`. `restoreSession()` recharge le profil au démarrage ; si le
compte a été supprimé entre-temps, la session est effacée.

### Pont QML

Le pont expose :

```qml
property var user          // indéfini (falsy) si déconnecté, sinon { id, name, fullName, bio, email, phone, avatar, joinedAt }
property int me            // identifiant connecté, 0 sinon
property string error      // dernier message d'erreur
property int revision      // incrémenté après chaque écriture

restoreSession(), login(identifier, password),
signUp(fullName, email, phone, password), logout(),
updateProfile(fullName, bio, email, phone, avatarPath),
deleteAccount(), users(query), userById(id), clearError()
```

Les écrans `AuthScreen`, `ProfileScreen`, `PeopleScreen`, `HomeScreen` et
`Main` importent `Ngoma 1.0` et utilisent `Account` pour tout ce qui concerne
le compte. `MockBridge` reste utilisé pour les vidéos, conversations et
messages.

## 7. Compatibilité avec la bibliothèque TModeler

La bibliothèque Linux précompilée de TModeler ne correspond pas exactement
aux en-têtes publiés sur la branche `main`. Deux correctifs sont appliqués
automatiquement par `CMakeLists.txt` après `FetchContent`, et trois limites
sont contournées dans le code applicatif :

1. **`TFilterBuilder`** : ajout du membre `tableFields`, attendu par la
   bibliothèque (sinon la classe fait 40 octets au lieu de 64 et les requêtes
   corrompent la mémoire).
2. **`Tms.hpp`** : alimentation de `tableFields` avec les types réels des
   champs, utilisé par le callback de lecture et pour citer les valeurs
   texte du `WHERE`.
3. **Filtres contenant `@`** : TModeler omet les guillemets autour d'une
   valeur contenant `@`. `UserRepository` pré-encode donc ces valeurs en
   littéral SQL (`'...'`), sans toucher aux autres.
4. **Champs facultatifs vidés** : TModeler omet les chaînes vides du
   `UPDATE`, ce qui empêcherait d'effacer une bio, un téléphone ou un avatar.
   `UserRepository` remet ces colonnes à zéro avec une requête SQL ciblée
   après l'enregistrement (et lors de l'anonymisation d'une suppression).
   Comme `phone` est unique, la remise à zéro écrit `NULL` (et non `''`) :
   plusieurs comptes peuvent ainsi rester sans téléphone.
5. **Chemin de la base** : la bibliothèque ignore `dbDir` et ouvre `dbName`
   tel quel, ce qui créait une base dans le répertoire courant (et donc des
   copies selon l'endroit de lancement). `initTModeler()` passe désormais un
   chemin absolu sous `AppDataLocation`.

Les correctifs 1 et 2 sont idempotents : une nouvelle configuration les
réapplique si nécessaire, sans dupliquer le code.

## 8. Construire et tester

```bash
cmake -S . -B build -DCMAKE_POLICY_VERSION_MINIMUM=3.5
cmake --build build
./build/appNGoma
```

Test de fumée (optionnel) :

```bash
cmake -S . -B build -DNGOMA_BUILD_SMOKE_TEST=ON -DCMAKE_POLICY_VERSION_MINIMUM=3.5
cmake --build build --target userSmokeTest
QT_QPA_PLATFORM=offscreen QT_ASSUME_STDERR_HAS_CONSOLE=1 ./build/userSmokeTest
```

`QT_ASSUME_STDERR_HAS_CONSOLE=1` est nécessaire lorsque la sortie standard
n'est pas un terminal (Qt 6.12 n'affiche sinon ni `qInfo` ni `qCritical`).

Jeu de démonstration : cinq comptes `@example.com`, mot de passe `ngoma123`
(par exemple `awa.traore@example.com`). Les identifiants sont uniques :
e-mail et téléphone. Le définir à `NGOMA_NO_SEED=1` pour désactiver
l'amorçage.

## 9. Limites et suites

- L'avatar est stocké sous forme de chemin texte ; aucun sélecteur de
  fichier ni redimensionnement n'est encore branché.
- La suppression physique n'est pas exposée : seule la suppression douce
  (BR-18) est disponible.
- Les relations vers `Conversation`, `Message`, `Post`, `Comment` et `Like`
  sont documentées mais seront matérialisées par les modules 2 et 3.
- La recherche porte sur le nom et la bio ; elle pourra être étendue à
  l'e-mail si le besoin produit le confirme.
