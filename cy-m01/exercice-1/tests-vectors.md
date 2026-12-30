# Vecteurs de test — Protection alphabétique (CY-M01 Exercice 1)

Méthode : décalage alphabétique (pas secret).  
Règle d'or : bijection (chaque lettre protégée → une seule lettre d'origine).

## Cas de base

| # | Message | Pas | Protégé | Déprotégé |
|---|---|---|---|---|
| 1 | `""` | 5 | `""` | `""` |
| 2 | `ABC` | 3 | `DEF` | `ABC` |
| 3 | `XYZ` | 3 | `ABC` | `XYZ` |
| 4 | `A` | 1 | `B` | `A` |
| 5 | `Z` | 1 | `A` | `Z` |

## Casse

| # | Message | Pas | Protégé | Déprotégé |
|---|---|---|---|---|
| 6 | `Abc` | 3 | `Def` | `Abc` |
| 7 | `HELLO` | 5 | `MJQQT` | `HELLO` |
| 8 | `hello` | 5 | `mjqqq` | `hello` |

## Espaces et ponctuation

| # | Message | Pas | Protégé | Déprotégé |
|---|---|---|---|---|
| 9 | `A B` | 3 | `D E` | `A B` |
| 10 | `A, B!` | 3 | `D, E!` | `A, B!` |
| 11 | `Hi, World!` | 5 | `Mn, Btwqi!` | `Hi, World!` |
| 12 | `123` | 4 | `123` | `123` |

## Réversibilité (round-trip)

| # | Message | Pas | Vérification |
|---|---|---|---|
| 13 | `The quick brown fox jumps over the lazy dog` | 7 | `Unprotect(Protect(msg)) == msg` |
| 14 | `NGOMA` | 13 | `Unprotect(Protect(msg)) == msg` |
| 15 | `AaBbCc` | 10 | `Unprotect(Protect(msg)) == msg` |

## Règle d'or (bijection)

| # | Vérification |
|---|---|
| 16 | `Protect("A", pas)` != `Protect("B", pas)` pour tout pas 1..25 |
| 17 | Les 26 lettres protégées sont toutes distinctes pour un pas donné |
| 18 | `Protect` et `Unprotect` sont inverses l'une de l'autre |

## Cas d'erreur

| # | Cas | Résultat attendu |
|---|---|---|
| 19 | `pas = 0` | Exception (pas doit être 1..25) |
| 20 | `pas = 26` | Exception (pas doit être 1..25) |
| 21 | `pas = -1` | Exception (pas doit être 1..25) |
