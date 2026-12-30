using System;
using System.Text;

namespace CyExercice1;

/// <summary>
/// Protection alphabétique par décalage (shift).
/// Règle d'or : bijection (chaque lettre protégée → une seule lettre d'origine).
/// </summary>
public static class TextProtector
{
    private const string Alphabet = "ABCDEFGHIJKLMNOPQRSTUVWXYZ";

    /// <summary>
    /// Protège un texte en décalant chaque lettre de <paramref name="shift"/> positions.
    /// Les espaces, chiffres et ponctuation sont conservés. La casse est préservée.
    /// </summary>
    public static string Protect(string text, int shift)
    {
        ValidateShift(shift);
        var sb = new StringBuilder();
        foreach (char c in text)
        {
            char upper = char.ToUpperInvariant(c);
            int idx = Alphabet.IndexOf(upper);
            if (idx >= 0)
            {
                char protectedChar = Alphabet[(idx + shift) % Alphabet.Length];
                sb.Append(char.IsLower(c) ? char.ToLowerInvariant(protectedChar) : protectedChar);
            }
            else
            {
                sb.Append(c);
            }
        }
        return sb.ToString();
    }

    /// <summary>
    /// Déprotège un texte en inversant le décalage de <paramref name="shift"/> positions.
    /// </summary>
    public static string Unprotect(string text, int shift)
    {
        ValidateShift(shift);
        var sb = new StringBuilder();
        foreach (char c in text)
        {
            char upper = char.ToUpperInvariant(c);
            int idx = Alphabet.IndexOf(upper);
            if (idx >= 0)
            {
                char original = Alphabet[(idx - shift + Alphabet.Length) % Alphabet.Length];
                sb.Append(char.IsLower(c) ? char.ToLowerInvariant(original) : original);
            }
            else
            {
                sb.Append(c);
            }
        }
        return sb.ToString();
    }

    /// <summary>
    /// Vérifie la règle d'or : toutes les lettres protégées sont distinctes (bijection).
    /// </summary>
    public static bool IsBijective(int shift)
    {
        ValidateShift(shift);
        var seen = new HashSet<char>();
        foreach (char c in Alphabet)
        {
            char p = Alphabet[(Alphabet.IndexOf(c) + shift) % Alphabet.Length];
            if (!seen.Add(p)) return false;
        }
        return seen.Count == Alphabet.Length;
    }

    private static void ValidateShift(int shift)
    {
        if (shift < 1 || shift > 25)
            throw new ArgumentOutOfRangeException(nameof(shift), "shift doit être entre 1 et 25.");
    }
}
