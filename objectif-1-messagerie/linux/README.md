# NGoma — Linux (Qt 6 / QML + TModeler C++)

Projet de départ Foundation. Module QML / package : `ai.tambo.foundation.ngoma`. Charte rouge (`#E0262D`, `qml/Theme.qml`).

## Prérequis
Qt 6.8+ (Core, Quick, QuickControls2), CMake 3.16+, un compilateur C++20, git (FetchContent).
Au lancement, Qt 6.5+ demande `libxcb-cursor0` (Ubuntu/WSL : `sudo apt install libxcb-cursor0`).

## Construire et lancer
```
cmake -S . -B build -DCMAKE_PREFIX_PATH=<chemin Qt>
cmake --build build
./build/appNGoma
```
TModeler C++ est récupéré par FetchContent (`https://github.com/TTT-GH/TModeler.git`, branche `main`, sous-dossier `cpp`), comme dans `cpp/tests/qtcreator`.

## Écrans (de quoi réaliser le Module 1 SI)
Barre d'onglets à gauche : **Messages**, **Vidéos**, **Personnes**, **Profil**.
1. **Gestion des utilisateurs** : inscription / connexion, **Personnes** (liste, recherche, profil d'une personne, écrire un message), **Profil** (modifier son nom et sa description, voir ses vidéos, se déconnecter, supprimer son compte).
2. **Conversations et messages** : liste des conversations (recherche, filtres, épingler, sourdine, archiver), conversation (envoi, réponse, modification, suppression, réactions).
3. **Publications vidéo et interactions**, façon TikTok : **Vidéos** (fil à défilement vertical page par page), publier (photo ou vidéo, facultatives, + légende ; une légende seule est acceptée), modifier la légende, supprimer, j'aime, commentaires et réponses (aimer, modifier, supprimer les siens), publications des autres, onglet « Mes vidéos ». La lecture de la vidéo n'est pas incluse : à ajouter avec Qt Multimedia (`MediaPlayer` / `VideoOutput`) sur `mediaPath`.

## Architecture (interface ↔ modèles TModeler)
L'interface QML ne parle qu'au singleton `Bridge` (`src/NgomaBridge.h` / `src/NgomaBridge.cpp`, `QML_NAMED_ELEMENT(Bridge)` + `QML_SINGLETON`). Il expose les mêmes propriétés et fonctions que l'ancien mock (`qml/MockBridge.qml`, conservé comme référence mais hors build) et s'appuie sur des services header-only de `src/services/` :

- `AuthService` : inscription / connexion (mot de passe salé + SHA-256), session dans `QSettings`, modification du profil, suppression douce du compte.
- `UserService`, `ConversationService`, `MessageService`, `PostService`, `CommentService`, `LikeService` : lectures et écritures sur les modèles de `src/models.h` (les compteurs de non-lus viennent de `ConversationMember.lastReadAt`, les j'aime ciblent une publication ou un commentaire).
- `SeedService` : comptes de démonstration, publications et conversations d'accueil créés sur une base vide.
- `TimeUtils` / `PasswordHasher` : horodatage en millisecondes pour QML et hachage des mots de passe.

Les propriétés (`user`, `me`, `conversations`, `messages`, `posts`, `comments`) sont calculées à la demande ; chaque écriture émet les signaux de changement correspondants.

## Comptes de démonstration
Mot de passe commun : `demo1234`.
`awa@ngoma.app`, `kofi@ngoma.app`, `fatou@ngoma.app`, `moussa@ngoma.app`, `aicha@ngoma.app`.

## Tests
```
ctest --test-dir build --output-on-failure
```
`tests/tests.cpp` vérifie sans fenêtre, sur une base temporaire, les services et le contrat du pont : inscription/connexion, conversations (non-lus, épinglage, sourdine), messages (réponse, édition, réaction, suppression), publications, commentaires, j'aime et suppression de compte.

## TModeler
- Init et modèle d'exemple : `src/models.h` / `src/models.cpp` (`Note`, `initTModeler()`).
- ViewModel QML d'exemple : `src/viewmodels.hpp` (`NoteViewModel`, enregistré dans `main.cpp` : `import models 1.0`).
- `NGOMA_DB_VERSION` : l'incrémenter repart d'une base vide.
- Test Git : Etienne HAYIMKOUI
