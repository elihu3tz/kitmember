using System.Globalization;
using System.Text;

namespace Kit;

/// <summary>
/// kit import — קולט את ה-cc וה-cpp, מחשב cosine similarity לשני הכיוונים,
/// בונה NOT(cpp) ו-NOT(cc), ומייצא אותם כקבצי קוד עטופים ב-soft-wrap.
///
///   kit &lt;file.cc&gt; &lt;file.cpp&gt; [--out DIR] [--width N] [--expand-include] [--laws]
/// </summary>
public static class KitImport
{
    public static int Main(string[] args)
    {
        CultureInfo.DefaultThreadCurrentCulture = CultureInfo.InvariantCulture;
        Console.OutputEncoding = Encoding.UTF8;

        var pos = args.Where(a => !a.StartsWith("--")).ToList();
        string Opt(string name, string def)
        {
            int i = Array.IndexOf(args, name);
            return i >= 0 && i + 1 < args.Length ? args[i + 1] : def;
        }
        if (pos.Count < 2 || (pos.Count > 2 && pos[2] != Opt("--out", "") && pos[2] != Opt("--width", "")))
        {
            Console.Error.WriteLine("usage: kit <file.cc> <file.cpp> [--out DIR] [--width N] [--expand-include] [--laws]");
            return 2;
        }

        var cc  = Source.Load(pos[0]);
        var cpp = Source.Load(pos[1]);
        string outDir = Opt("--out", "out");
        int width = int.Parse(Opt("--width", "100"));
        bool expand = args.Contains("--expand-include");

        if (expand) cpp = cpp.ExpandInclude(cc);   // פרשנות 25%: cpp כולל את cc

        var r = Run(cc, cpp, width);

        if (args.Contains("--laws"))
        {
            Console.WriteLine("── laws ──");
            var laws = KitLaws.Run(cc, cpp, width);
            foreach (var (law, ok) in laws) Console.WriteLine($"{(ok ? "✓" : "✗")} {law}");
            if (laws.Any(l => !l.Ok)) return 1;
        }
        Directory.CreateDirectory(outDir);
        foreach (var (file, content) in r.Files)
            File.WriteAllText(Path.Combine(outDir, file), content, new UTF8Encoding(false));

        Console.Write(r.Report);
        return r.RoundTripOk ? 0 : 1;
    }

    public sealed record Result(string Report, IReadOnlyList<(string File, string Content)> Files, bool RoundTripOk);

    public static Result Run(Source cc, Source cpp, int width)
    {
        var vcc = Vec.Of(cc);
        var vcpp = Vec.Of(cpp);

        var notCpp = Not.Cpp(cc, cpp);
        var notCc  = Not.Cc(cc, cpp);

        string ccExt  = Path.GetExtension(cc.Name);
        string cppExt = Path.GetExtension(cpp.Name);
        var files = new List<(string, string)>
        {
            ($"not_cpp{ccExt}",  SoftWrap.Wrap(notCpp.Text, width)),   // NOT(cpp) בנוי מ-cc
            ($"not_cc{cppExt}",  SoftWrap.Wrap(notCc.Text,  width)),   // NOT(cc)  בנוי מ-cpp
        };
        bool rt = SoftWrap.Unwrap(files[0].Item2) == notCpp.Text
               && SoftWrap.Unwrap(files[1].Item2) == notCc.Text;

        var vNotCpp = Vec.Of(notCpp);
        var vNotCc  = Vec.Of(notCc);

        var sb = new StringBuilder();
        sb.AppendLine($"cc  = {cc.Name}   ({cc.Units.Count} units, {vcc.W.Values.Sum()} tokens)");
        sb.AppendLine($"cpp = {cpp.Name}  ({cpp.Units.Count} units, {vcpp.W.Values.Sum()} tokens)");
        sb.AppendLine();
        sb.AppendLine("── cosine similarity ──");
        sb.AppendLine($"cos(cc, cpp)            = {Similarity.Cosine(vcc, vcpp):F4}");
        sb.AppendLine($"cos(cpp, cc)            = {Similarity.Cosine(vcpp, vcc):F4}   (סימטרי)");
        sb.AppendLine($"cos(cc−cpp, cc)         = {Similarity.CosineOfDifference(vcc, vcpp):F4}");
        sb.AppendLine($"cos(cpp−cc, cpp)        = {Similarity.CosineOfDifference(vcpp, vcc):F4}");
        sb.AppendLine($"coverage(cc → cpp)      = {Similarity.Coverage(vcc, vcpp):F4}   (כיווני)");
        sb.AppendLine($"coverage(cpp → cc)      = {Similarity.Coverage(vcpp, vcc):F4}   (כיווני)");
        sb.AppendLine();
        sb.AppendLine("── NOT ──");
        sb.AppendLine($"NOT(cpp) = cc − cpp : {notCpp.Units.Count}/{cc.Units.Count} units of cc");
        sb.AppendLine($"NOT(cc)  = cpp − cc : {notCc.Units.Count}/{cpp.Units.Count} units of cpp");
        sb.AppendLine($"cos(NOT(cpp), cpp)      = {Similarity.Cosine(vNotCpp, vcpp):F4}");
        sb.AppendLine($"cos(NOT(cc),  cc)       = {Similarity.Cosine(vNotCc, vcc):F4}");
        sb.AppendLine();
        sb.AppendLine($"── export (soft-wrap {width}, backslash-newline) ──");
        foreach (var (f, c) in files)
            sb.AppendLine($"{f,-16} {c.Split('\n').Length} lines");
        sb.AppendLine($"unwrap(wrap(x)) == x : {rt}");
        return new Result(sb.ToString(), files, rt);
    }
}
