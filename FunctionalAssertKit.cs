using System;
using System.Collections.Generic;
using System.Linq;

namespace FunctionalKit
{
    public static class FunctionalAssertKit
    {
        /* ─────────── הטלה, פיצול, חיבור, היפוך ─────────── */
        public static A First<A, B>((A, B) p)
            => p.Item1;
        public static B Last<A, B>((A, B) p)
            => p.Item2;
        public static (A, B) Split<A, B>((A, B) p)
            => p;
        public static (A, B) Join<A, B>(A a, B b)
            => (a, b);
        public static bool Invert(bool b)
            => !b;

        /* ─────────── השוואה ו-Assert ─────────── */
        public static bool Equal<T>(T a, T b)
            => EqualityComparer<T>.Default.Equals(a, b);
        public static void Assert(bool condition)
        {
            if (!condition)
                throw new InvalidOperationException("Assertion failed");
        }
        public static void AssertEqual<T>(T a, T b)
            => Assert(Equal(a, b));
        public static void AssertNotEqual<T>(T a, T b)
            => Assert(!Equal(a, b));
        public static void AssertTrue(bool b)
            => Assert(b);
        public static void AssertFalse(bool b)
            => Assert(!b);
        public static void AssertLaws<A, B>(A a, B b)
        {
            var p = Join(a, b);
            AssertEqual(First(p), a);
            AssertEqual(Last(p), b);
            AssertEqual(Split(p), p);
            AssertEqual(Join(First(p), Last(p)), p);
        }

        /* ─────────── תלות פונקציונלית: B = f(A) ─────────── */
        public static bool DependsOn<A, B>(A a, B b, Func<A, B> f)
            => Equal(f(a), b);

        /* a₁ = a₂ ⟹ b₁ = b₂ */
        public static bool IsDependent<A, B>(IEnumerable<(A, B)> pairs)
            => pairs
                .GroupBy(p => p.Item1)
                .All(g => g.Select(p => p.Item2)
                           .Distinct()
                           .Count() == 1);

        /* R = π_A(R) × π_B(R) */
        public static bool IsIndependent<A, B>(IEnumerable<(A, B)> pairs)
        {
            var set = pairs.ToHashSet();
            var a = set.Select(p => p.Item1).Distinct();
            var b = set.Select(p => p.Item2).Distinct();
            return a.All(x => b.All(y => set.Contains((x, y))));
        }

        public static void AssertDependent<A, B>(IEnumerable<(A, B)> pairs)
            => Assert(IsDependent(pairs));
        public static void AssertIndependent<A, B>(IEnumerable<(A, B)> pairs)
            => Assert(IsIndependent(pairs));
    }
}
