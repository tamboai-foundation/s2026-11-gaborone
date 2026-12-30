using System;
using System.Linq;

namespace CyExercice1;

class Program
{
    static int passed = 0;
    static int failed = 0;

    static void Assert(bool condition, string name)
    {
        if (condition) { passed++; Console.WriteLine($"  ✅ {name}"); }
        else { failed++; Console.WriteLine($"  ❌ {name}"); }
    }

    static void Main(string[] args)
    {
        Console.WriteLine("=== Tests CY-M01 Exercice 1 — Protection alphabétique ===\n");

        // Cas de base
        Console.WriteLine("--- Cas de base ---");
        Assert(TextProtector.Unprotect(TextProtector.Protect("", 5), 5) == "", "Vide");
        Assert(TextProtector.Protect("ABC", 3) == "DEF", "Protect ABC pas3");
        Assert(TextProtector.Unprotect("DEF", 3) == "ABC", "Unprotect DEF pas3");
        Assert(TextProtector.Protect("XYZ", 3) == "ABC", "Wrap XYZ pas3");
        Assert(TextProtector.Unprotect("ABC", 3) == "XYZ", "Unwrap ABC pas3");
        Assert(TextProtector.Protect("A", 1) == "B", "A pas1");
        Assert(TextProtector.Unprotect("B", 1) == "A", "B pas1");
        Assert(TextProtector.Protect("Z", 1) == "A", "Z pas1");
        Assert(TextProtector.Unprotect("A", 1) == "Z", "A pas1");

        // Casse
        Console.WriteLine("\n--- Casse ---");
        Assert(TextProtector.Protect("Abc", 3) == "Def", "Maj/min Protect");
        Assert(TextProtector.Unprotect("Def", 3) == "Abc", "Maj/min Unprotect");
        Assert(TextProtector.Protect("HELLO", 5) == "MJQQT", "HELLO pas5");
        Assert(TextProtector.Unprotect("MJQQT", 5) == "HELLO", "MJQQT pas5");
        Assert(TextProtector.Protect("hello", 5) == "mjqqt", "hello pas5");
        Assert(TextProtector.Unprotect("mjqqt", 5) == "hello", "mjqqt pas5");

        // Espaces et ponctuation
        Console.WriteLine("\n--- Espaces et ponctuation ---");
        Assert(TextProtector.Protect("A B", 3) == "D E", "Espace Protect");
        Assert(TextProtector.Unprotect("D E", 3) == "A B", "Espace Unprotect");
        Assert(TextProtector.Protect("A, B!", 3) == "D, E!", "Ponctuation Protect");
        Assert(TextProtector.Unprotect("D, E!", 3) == "A, B!", "Ponctuation Unprotect");
        Assert(TextProtector.Protect("Hi, World!", 5) == "Mn, Btwqi!", "Hi World Protect");
        Assert(TextProtector.Unprotect("Mn, Btwqi!", 5) == "Hi, World!", "Hi World Unprotect");
        Assert(TextProtector.Protect("123", 4) == "123", "Chiffres inchangés");

        // Round-trip (réversibilité exacte)
        Console.WriteLine("\n--- Réversibilité (round-trip) ---");
        string[] messages = {
            "The quick brown fox jumps over the lazy dog",
            "NGOMA",
            "AaBbCc",
            "Hello World 123! Test.",
            "Z"
        };
        foreach (var msg in messages)
        {
            foreach (int shift in new[] { 1, 7, 13, 25 })
            {
                string p = TextProtector.Protect(msg, shift);
                string u = TextProtector.Unprotect(p, shift);
                Assert(u == msg, $"Round-trip \"{msg}\" pas={shift}");
            }
        }

        // Règle d'or (bijection)
        Console.WriteLine("\n--- Règle d'or (bijection) ---");
        for (int shift = 1; shift <= 25; shift++)
        {
            Assert(TextProtector.IsBijective(shift), $"Bijection pas={shift}");
        }

        // Cas d'erreur
        Console.WriteLine("\n--- Cas d'erreur ---");
        foreach (int bad in new[] { 0, 26, -1, 100 })
        {
            try { TextProtector.Protect("A", bad); Assert(false, $"Pas {bad} doit lever"); }
            catch (ArgumentOutOfRangeException) { Assert(true, $"Pas {bad} lève exception"); }
        }

        // Résumé
        Console.WriteLine($"\n=== Résultat : {passed} passés, {failed} échoués ===");
        if (failed > 0) Environment.Exit(1);
    }
}
