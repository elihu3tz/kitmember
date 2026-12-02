namespace Kit;

/// <summary>
/// שערי NOT על קבצי קוד.
///   NOT(cpp) = cc − cpp : היחידות של cc שאינן ב-cpp
///   NOT(cc)  = cpp − cc : היחידות של cpp שאינן ב-cc
/// השוואת יחידות לפי קוד מנורמל (בלי הערות ורווחים).
/// </summary>
public static class Not
{
    public static Source Cpp(Source cc, Source cpp) => Minus(cc, cpp, $"NOT({cpp.Name})");
    public static Source Cc (Source cc, Source cpp) => Minus(cpp, cc, $"NOT({cc.Name})");

    /// <summary>הגרסה הווקטורית: החלק החיובי של ההפרש בתדירויות הטוקנים.</summary>
    public static Vec CppVector(Vec cc, Vec cpp) => cc.Minus(cpp);
    public static Vec CcVector (Vec cc, Vec cpp) => cpp.Minus(cc);

    /// <summary>a − b כ-multiset של יחידות, בסדר המקורי של a.</summary>
    static Source Minus(Source a, Source b, string name)
    {
        var remaining = b.Units.GroupBy(u => u.Key).ToDictionary(g => g.Key, g => g.Count());
        var kept = new List<Unit>();
        foreach (var u in a.Units)
        {
            if (remaining.TryGetValue(u.Key, out int n) && n > 0) remaining[u.Key] = n - 1;
            else kept.Add(u);
        }
        return Source.FromUnits(name, kept);
    }
}
