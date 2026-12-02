using System.Text;
using System.Text.RegularExpressions;

namespace Kit;

/// <summary>יחידה עליונה בקובץ C++: הצהרה, פונקציה, struct, static_assert או שורת preprocessor.</summary>
public sealed record Unit(string Text, string Key);

/// <summary>קובץ מקור: הטקסט המקורי, הקוד בלי הערות, והפירוק ליחידות עליונות.</summary>
public sealed class Source
{
    public string Name { get; }
    public string Text { get; }
    public IReadOnlyList<Unit> Units { get; }

    public Source(string name, string text)
    {
        Name = name;
        Text = text.Replace("\r\n", "\n");
        Units = Split(Text);
    }

    public static Source Load(string path) => new(Path.GetFileName(path), File.ReadAllText(path));

    /// <summary>פרשנות 25%: מחליף #include "x" בתוכן של x (כמו ה-preprocessor).</summary>
    public Source ExpandInclude(Source included)
    {
        var line = $"#include \"{included.Name}\"";
        return new Source(Name, Text.Replace(line, included.Text));
    }

    /// <summary>מבנה מחדש קובץ מתוך רשימת יחידות.</summary>
    public static Source FromUnits(string name, IEnumerable<Unit> units) =>
        new(name, string.Join("\n\n", units.Select(u => u.Text.Trim('\n'))) + "\n");

    /* ─────────── הסרת הערות (מחרוזות ותווים נשמרים) ─────────── */
    public static string StripComments(string s)
    {
        var sb = new StringBuilder(s.Length);
        for (int i = 0; i < s.Length; i++)
        {
            char c = s[i];
            if (c == '"' || c == '\'')
            {
                int j = SkipLiteral(s, i);
                sb.Append(s, i, j - i);
                i = j - 1;
            }
            else if (c == '/' && i + 1 < s.Length && s[i + 1] == '/')
            {
                while (i < s.Length && s[i] != '\n') i++;
                if (i < s.Length) sb.Append('\n');
            }
            else if (c == '/' && i + 1 < s.Length && s[i + 1] == '*')
            {
                int end = s.IndexOf("*/", i + 2, StringComparison.Ordinal);
                i = end < 0 ? s.Length : end + 1;
                sb.Append(' ');
            }
            else sb.Append(c);
        }
        return sb.ToString();
    }

    static int SkipLiteral(string s, int i)
    {
        char q = s[i];
        int j = i + 1;
        while (j < s.Length && s[j] != q && s[j] != '\n')
            j += s[j] == '\\' ? 2 : 1;
        return Math.Min(j + 1, s.Length);
    }

    /* ─────────── פירוק ליחידות עליונות לפי עומק סוגריים ─────────── */
    static IReadOnlyList<Unit> Split(string text)
    {
        var units = new List<Unit>();
        int start = 0, depth = 0, i = 0;
        bool lineStart = true;

        void Emit(int end)
        {
            var raw = text[start..end];
            var key = Normalize(StripComments(raw));
            if (key.Length > 0) units.Add(new Unit(raw, key));
            start = end;
        }

        while (i < text.Length)
        {
            char c = text[i];
            if (c == '"' || c == '\'') { i = SkipLiteral(text, i); lineStart = false; continue; }
            if (c == '/' && i + 1 < text.Length && text[i + 1] == '/')
            { while (i < text.Length && text[i] != '\n') i++; continue; }
            if (c == '/' && i + 1 < text.Length && text[i + 1] == '*')
            { int e = text.IndexOf("*/", i + 2, StringComparison.Ordinal); i = e < 0 ? text.Length : e + 2; continue; }

            if (depth == 0 && lineStart && c == '#')
            {
                int e = text.IndexOf('\n', i);
                e = e < 0 ? text.Length : e + 1;
                Emit(e); i = e; lineStart = true; continue;
            }

            if (c == '\n') { lineStart = true; i++; continue; }
            if (!char.IsWhiteSpace(c)) lineStart = false;

            if (c is '{' or '(' or '[') depth++;
            else if (c is '}' or ')' or ']')
            {
                depth--;
                if (depth == 0 && c == '}')
                {
                    int j = i + 1;
                    while (j < text.Length && text[j] is ' ' or '\t') j++;
                    if (j < text.Length && text[j] == ';') { Emit(j + 1); i = j + 1; continue; }
                    // אחרי '}' בעומק 0: פונקציה נגמרת — אלא אם ממשיך מאתחל (struct … } name;)
                    int k = j; while (k < text.Length && char.IsWhiteSpace(text[k])) k++;
                    if (k >= text.Length || text[k] != ';') { Emit(i + 1); i++; continue; }
                }
            }
            else if (c == ';' && depth == 0) { Emit(i + 1); i++; continue; }
            i++;
        }
        if (start < text.Length) Emit(text.Length);
        return units;
    }

    static string Normalize(string code) => Regex.Replace(code, @"\s+", " ").Trim();
}
