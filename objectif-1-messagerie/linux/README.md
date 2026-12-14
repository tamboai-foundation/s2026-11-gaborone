# NGoma — Linux (Qt 6 / QML + TModeler C++)

Projet de départ Foundation. Module QML / package : `ai.tambo.foundation.ngoma`. Charte rouge (`#E0262D`, `qml/Theme.qml`).

## Prérequis
Qt 6.8+ (Core, Quick, QuickControls2), CMake 3.16+, un compilateur C++20, git (FetchContent).
Au lancement, Qt 6.5+ demande `libxcb-cursor0` (Ubuntu/WSL : `sudo apt install libxcb-cursor0`).

## Construire et lancer
```
cmake -S . -B build -DCMAKE_POLICY_VERSION_MINIMUM=3.5
cmake --build build
./build/appNGoma
```
`-DCMAKE_POLICY_VERSION_MINIMUM=3.5` est nécessaire avec CMake 4 et la
version `v3.11.2` de `nlohmann_json` utilisée par TModeler.

TModeler C++ est récupéré par FetchContent (`https://github.com/TTT-GH/TModeler.git`, branche `main`, sous-dossier `cpp`), comme dans `cpp/tests/qtcreator`. La bibliothèque Linux précompilée ne correspondant pas exactement aux en-têtes publiés, `CMakeLists.txt` applique automatiquement deux correctifs idempotents (`TFilterBuilder::tableFields`, alimentation de `tableFields` dans `Tms.hpp`) ; voir `docs/m1-utilisateurs.md`, section 7.

Comptes de démonstration : `awa.traore@example.com` (ou son téléphone) avec le mot de passe `ngoma123`. `NGOMA_NO_SEED=1` désactive l'amorçage.

Test de fumée du module utilisateurs :
```
cmake -S . -B build -DNGOMA_BUILD_SMOKE_TEST=ON -DCMAKE_POLICY_VERSION_MINIMUM=3.5
cmake --build build --target userSmokeTest
QT_QPA_PLATFORM=offscreen QT_ASSUME_STDERR_HAS_CONSOLE=1 ./build/userSmokeTest
```

## Écrans (de quoi réaliser le Module 1 SI)
Barre d'onglets à gauche : **Messages**, **Vidéos**, **Personnes**, **Profil**.
1. **Gestion des utilisateurs** : inscription / connexion, **Personnes** (liste, recherche, profil d'une personne, écrire un message), **Profil** (modifier son nom et sa description, voir ses vidéos, se déconnecter, supprimer son compte).
2. **Conversations et messages** : liste des conversations (recherche, filtres, épingler, sourdine, archiver), conversation (envoi, réponse, modification, suppression, réactions).
3. **Publications vidéo et interactions**, façon TikTok : **Vidéos** (fil à défilement vertical page par page), publier (photo ou vidéo, facultatives, + légende ; une légende seule est acceptée), modifier la légende, supprimer, j'aime, commentaires et réponses (aimer, modifier, supprimer les siens), publications des autres, onglet « Mes vidéos ». La lecture de la vidéo n'est pas incluse : à ajouter avec Qt Multimedia (`MediaPlayer` / `VideoOutput`) sur `mediaPath`.

## Mocks (niveau ui-bridge-TModeler)
`qml/MockBridge.qml` : singleton QML pour la messagerie et les publications (tout identifiant est accepté). Les écrans conversations, vidéos et commentaires passent encore par lui.

Le compte est désormais réel : `Account` (module QML `Ngoma 1.0`, `src/accountbridge.*`) s'appuie sur le modèle TModeler `User` et `UserRepository`. Voir `docs/m1-utilisateurs.md` pour l'entité, ses attributs, ses relations et la déclaration TModeler.

Pour les modules 2 et 3, fournir de la même façon un pont avec les mêmes propriétés et fonctions que `MockBridge.qml`, adossé aux `TViewModel`.

Les écrans ne changent pas : votre travail est de **concevoir vos modèles TModeler** (utilisateur, conversation, message, publication, commentaire, j'aime) puis de fournir un pont adossé à ces modèles. Les photos et vidéos choisies dans l'interface sont des fichiers : à enregistrer comme médias TModeler.

## TModeler
- Init et modèle d'exemple : `src/models.h` / `src/models.cpp` (`Note`, `initTModeler()`).
- ViewModel QML d'exemple : `src/viewmodels.hpp` (`NoteViewModel`, enregistré dans `main.cpp` : `import models 1.0`).
- `NGOMA_DB_VERSION` : à incrémenter seulement si une colonne existante change de type ou disparaît (une nouvelle table, comme `User`, n'en a pas besoin).
- Test Git : Etienne HAYIMKOUI
