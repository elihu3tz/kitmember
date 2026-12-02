using System.Text.RegularExpressions;

namespace Kit;

/// <summary>וקטור תדירויות של טוקנים (בלי הערות).</summary>
public sealed class Vec
{
    public IReadOnlyDictionary<string, double> W { get; }
    public Vec(IReadOnlyDictionary<string, double> w) => W = w;

    static readonly Regex Token = new(@"[\p{L}\p{N}_]+|<<|>>|::|->|\+\+|--|==|!=|<=|>=|&&|\|\||\S",
                                      RegexOptions.Compiled);

    public static Vec Of(Source s) => Of(Source.StripComments(s.Text));

    public static Vec Of(string code)
    {
        var d = new Dictionary<string, double>();
        foreach (Match m in Token.Matches(code))
            d[m.Value] = d.GetValueOrDefault(m.Value) + 1;
        return new Vec(d);
    }

    public double Dot(Vec o) => W.Sum(kv => kv.Value * o.W.GetValueOrDefault(kv.Key));
    public double Norm => Math.Sqrt(W.Values.Sum(v => v * v));

    /// <summary>a − b, החלק החיובי בלבד: מה שיש ב-a יותר מאשר ב-b.</summary>
    public Vec Minus(Vec o) => new(W
        .Select(kv => (kv.Key, V: kv.Value - o.W.GetValueOrDefault(kv.Key)))
        .Where(t => t.V > 0)
        .ToDictionary(t => t.Key, t => t.V));
}

public static class Similarity
{
    /// <summary>cos(a,b) — סימטרי: cos(cc,cpp) = cos(cpp,cc).</summary>
    public static double Cosine(Vec a, Vec b)
    {
        double n = a.Norm * b.Norm;
        return n == 0 ? 0 : a.Dot(b) / n;
    }

    /// <summary>כיווני (פרשנות 25%): כמה מ-a מכוסה ב-b. Σmin(aₜ,bₜ) / Σaₜ.</summary>
    public static double Coverage(Vec a, Vec b)
    {
        double total = a.W.Values.Sum();
        return total == 0 ? 0 : a.W.Sum(kv => Math.Min(kv.Value, b.W.GetValueOrDefault(kv.Key))) / total;
    }

    /// <summary>cosine לפי a−b: עד כמה ההפרש a−b עדיין דומה ל-a.</summary>
    public static double CosineOfDifference(Vec a, Vec b) => Cosine(a.Minus(b), a);
}
