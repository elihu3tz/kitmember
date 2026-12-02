using System.Text;

namespace Kit;

/// <summary>
/// Soft-wrap לקוד C/C++ באמצעות backslash-newline.
/// הקומפיילר מאחה "\\\n" בשלב התרגום השני, לפני הטוקניזציה — לכן הקוד העטוף
/// שקול לחלוטין למקור. Unwrap מחזיר את הטקסט המקורי בדיוק.
/// לא שוברים בתוך הערת // (זה היה מפעיל -Wcomment); מותר לשבור לפניה.
/// </summary>
public static class SoftWrap
{
    public const string Joint = "\\\n";

    public static string Wrap(string text, int width)
    {
        if (text.Contains(Joint)) throw new InvalidOperationException("המקור כבר מכיל backslash-newline");
        var sb = new StringBuilder();
        var lines = text.Split('\n');
        for (int li = 0; li < lines.Length; li++)
        {
            sb.Append(WrapLine(lines[li], width));
            if (li < lines.Length - 1) sb.Append('\n');
        }
        return sb.ToString();
    }

    public static string Unwrap(string text) => text.Replace(Joint, "");

    static string WrapLine(string line, int width)
    {
        var sb = new StringBuilder();
        int commentAt = LineCommentStart(line);
        int pos = 0;
        // כל עוד השארית ארוכה מהרוחב: חותכים אחרי רווח אחרון לפני הרוחב, ואם אין — ברוחב עצמו
        while (line.Length - pos > width)
        {
            int limit = pos + width - 1;                          // מקום ל-'\'
            if (commentAt >= 0 && limit > commentAt) limit = commentAt;
            if (limit <= pos) break;                              // בתוך הערה: לא נוגעים

            int cut = line.LastIndexOf(' ', limit - 1, limit - pos);
            cut = cut > pos ? cut + 1 : limit;                    // שוברים אחרי הרווח
            if (char.IsHighSurrogate(line[cut - 1])) cut--;       // לא חוצים זוג UTF-16

            sb.Append(line, pos, cut - pos).Append(Joint);
            pos = cut;
        }
        sb.Append(line, pos, line.Length - pos);
        return sb.ToString();
    }

    /// <summary>מיקום תחילת הערת // בשורה, מחוץ למחרוזות; ‎-1 אם אין.</summary>
    static int LineCommentStart(string line)
    {
        for (int i = 0; i + 1 < line.Length; i++)
        {
            char c = line[i];
            if (c == '"' || c == '\'')
            {
                int j = i + 1;
                while (j < line.Length && line[j] != c) j += line[j] == '\\' ? 2 : 1;
                i = j;
            }
            else if (c == '/' && line[i + 1] == '/') return i;
        }
        return -1;
    }
}
