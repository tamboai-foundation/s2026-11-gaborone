# F1-17 / CY-M01 — Exercice 1 : Protection d'un texte alphabétique

**Auteur :** Koffi Lévis AKALETE (Team Lead, Group 2 — Messagerie)  
**Branche :** `cy-m01/exercice-1` → PR vers `develop`  
**Langage principal :** C# (.NET 8)

---

## 1. Méthode : substitution par alphabet décalé (pas secret)

### Principe
On décale chaque lettre de l'alphabet de `pas` positions (1 à 25). Les espaces, chiffres et ponctuation sont conservés tels quels. La casse (majuscule/minuscule) est préservée.

### Règle d'or (bijection)
- Chaque lettre protégée correspond à **une seule** lettre d'origine.
- Aucune collision : `A` et `B` ne donnent jamais la même lettre protégée.

### Formules
- **Protect** : `lettre_protégée = (lettre + pas) % 26`
- **Unprotect** : `lettre_originale = (lettre_protégée - pas + 26) % 26`

### Exemple (pas = 3)
- Clair   : `ABCDEFGHIJKLMNOPQRSTUVWXYZ`
- Protégé : `DEFGHIJKLMNOPQRSTUVWXYZABC`
- `Protect("ABC", 3)` → `"DEF"`
- `Unprotect("DEF", 3)` → `"ABC"`

---

## 2. Alphabet
`A B C D E F G H I J K L M N O P Q R S T U V W X Y Z`  
(26 lettres, index 0..25)

---

## 3. Comportement
- Lettres non alphabétiques (espaces, chiffres, ponctuation) : **conservées telles quelles**.
- Majuscule/minuscule : **préservée** (la lettre protégée garde la casse de l'originale).
- `pas` doit être entre 1 et 25 (pas = 0 = identité, interdit).

---

## 4. Validation (règle d'or)
Pour toute lettre `x` et `y` différentes : `Protect(x) != Protect(y)`.  
La fonction est **bijective** : chaque lettre protégée correspond à exactement une lettre d'origine.

---

## 5. Structure du dossier
```text
cy-m01/exercice-1/
  README.md
  tests-vectors.md
  csharp/
    TextProtector.cs
    Program.cs
    cy-exercice-1.csproj
```

---

## 6. Compilation et exécution
```bash
cd cy-m01/exercice-1/csharp
dotnet run
```

---

## 7. Explication (Mastery Session)
La méthode est un **décalage (shift) alphabétique** : chaque lettre est déplacée de `pas` positions dans l'alphabet. C'est réversible car on soustrait le même `pas`. La règle d'or est respectée car le décalage est une **bijection** (chaque lettre → une seule autre lettre). Les espaces et la ponctuation ne sont pas touchés, ce qui préserve le format du message.
