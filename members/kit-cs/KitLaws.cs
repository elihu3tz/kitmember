using static FunctionalKit.FunctionalAssertKit;

namespace Kit;

/// <summary>
/// החוקים הפונקציונליים: הדוגמה המקורית (Program.cs), ואותם חוקים על ה-kit עצמו.
///   join   = Wrap       split = Unwrap        (soft-wrap)
///   join   = NOT ∪ ∩    first = NOT(cpp)       (שחזור cc מ-NOT)
///   invert = NOT(q)     על [qqq]
/// </summary>
public static class KitLaws
{
    public static IReadOnlyList<(string Law, bool Ok)> Run(Source cc, Source cpp, int width)
    {
        var results = new List<(string, bool)>();
        void Check(string law, Action body)
        {
            try { body(); results.Add((law, true)); }
            catch (InvalidOperationException) { results.Add((law, false)); }
        }

        /* ── הדוגמה המקורית ── */
        Check("sample: Join/First/Last/Split", () =>
        {
            var p = Join(10, "Hello");
            AssertEqual(First(p), 10);
            AssertEqual(Last(p), "Hello");
            AssertEqual(Split(p), p);
            AssertEqual(Join(First(p), Last(p)), p);
        });
        Check("sample: Invert", () =>
        {
            AssertTrue(Invert(false));
            AssertFalse(Invert(true));
            AssertEqual(Invert(Invert(true)), true);
        });
        Check("sample: AssertLaws", () =>
        {
            AssertLaws(10, 20);
            AssertLaws(42, "Hello");
            AssertLaws(true, false);
        });
        Check("sample: DependsOn", () =>
        {
            AssertTrue(DependsOn(5, 25, x => x * x));
            AssertFalse(DependsOn(5, 30, x => x * x));
        });
        Check("sample: bits — B = NOT(A) תלוי, A × B עצמאי", () =>
        {
            AssertDependent(new[] { (false, true), (true, false) });
            AssertIndependent(new[] { (false, false), (false, true), (true, false), (true, true) });
            AssertFalse(IsIndependent(new[] { (false, true), (true, false) }));
        });

        /* ── על ה-kit ── */
        Check("Identity: Unwrap(Wrap(x)) == x  (cc, cpp)", () =>
        {
            AssertEqual(SoftWrap.Unwrap(SoftWrap.Wrap(cc.Text, width)), cc.Text);
            AssertEqual(SoftWrap.Unwrap(SoftWrap.Wrap(cpp.Text, width)), cpp.Text);
        });
        Check("Symmetry: cos(cc,cpp) == cos(cpp,cc)", () =>
        {
            var a = Vec.Of(cc); var b = Vec.Of(cpp);
            AssertTrue(Math.Abs(Similarity.Cosine(a, b) - Similarity.Cosine(b, a)) < double.Epsilon * 16);
        });
        Check("Reconstruction: NOT(cpp) ⊎ (cc ∩ cpp) == cc", () =>
        {
            var notCpp = Not.Cpp(cc, cpp).Units.Select(u => u.Key);
            var inter  = Not.Cpp(cc, Not.Cpp(cc, cpp)).Units.Select(u => u.Key);   // cc − (cc − cpp) = cc ∩ cpp
            AssertEqual(string.Join("\n", notCpp.Concat(inter).OrderBy(k => k, StringComparer.Ordinal)),
                        string.Join("\n", cc.Units.Select(u => u.Key).OrderBy(k => k, StringComparer.Ordinal)));
        });
        Check("Reconstruction: NOT(cc) ⊎ (cpp ∩ cc) == cpp", () =>
        {
            var notCc = Not.Cc(cc, cpp).Units.Select(u => u.Key);
            var inter = Not.Cc(Not.Cc(cc, cpp), cpp).Units.Select(u => u.Key);
            AssertEqual(string.Join("\n", notCc.Concat(inter).OrderBy(k => k, StringComparer.Ordinal)),
                        string.Join("\n", cpp.Units.Select(u => u.Key).OrderBy(k => k, StringComparer.Ordinal)));
        });
        Check("Dependent: NOT(q) = f(q), q = f(NOT(q))", () =>
        {
            var q = Enumerable.Range(0, 8).Select(v => (v, v ^ 7)).ToArray();
            AssertDependent(q);
            AssertDependent(q.Select(p => (p.Item2, p.Item1)));
            AssertFalse(IsIndependent(q));
        });
        Check("Independent: j × k ב-[jjj kkk r x]", () =>
        {
            var jk = from j in Enumerable.Range(0, 8) from k in Enumerable.Range(0, 8) select (j, k);
            AssertIndependent(jk);
            AssertFalse(IsDependent(jk));
        });
        return results;
    }
}
