// calculus_extras.cpp — מה שתוקן ומה שלא נכלל ב-calculus.cc
// קימפול והרצה: g++ -std=c++20 -Wall -Wextra calculus_extras.cpp -o extras && ./extras
//
// חלק א–ד: בלי ליטרלים מספריים.
// חלק ה: בדיקות — המקום היחיד עם מספרים.

#include "calculus.cc"

#include <cstdio>

/* ═══════════════════════════════════════════════════════════════
 * א. מה שלא נכלל: הגרסה השנייה של partial (הייתה כפולה)
 *    ∂X/∂Y ישירות דרך d, בלי מעבר ב-Q. התוצאה זהה ל-partial.
 * ═══════════════════════════════════════════════════════════════ */
template<char Y> constexpr W partial_d(W dX) { return d<UInt, Y, W>(dX); }

/* ═══════════════════════════════════════════════════════════════
 * ב. מה שלא נכלל: Delta
 *    HIGH/LOW — חלקי של המילה; hi/lo — חלקי בתוך השדה
 * ═══════════════════════════════════════════════════════════════ */
constexpr Layout Delta = "[dd dd dd dd]";

constexpr W delta_HIGH(W w) { return gather<W>(w, HIGH<W> & \
mask<Delta,'d',W>()); }

constexpr W delta_LOW (W w) { return gather<W>(w, LOW<W>  & \
mask<Delta,'d',W>()); }

constexpr W delta_hi  (W w) { return d_hi<Delta,'d',W>(w); }

constexpr W delta_lo  (W w) { return d_lo<Delta,'d',W>(w); }

/* ═══════════════════════════════════════════════════════════════
 * ג. ענפי ה-25% — הפרשנויות ההפוכות
 * ═══════════════════════════════════════════════════════════════ */

/* NOT על ביט הסימן בלבד: [s mm] → [s̄ mm]
 * Positive↔Negative, StrongPositive↔StrongNegative, Mixed↔Unknown, \
Undefined↔Reserved */
constexpr W NOT_sign(W q) { return q ^ msb(mask<Q,'q',W>()); }

/* lo/hi כשהביט האמצעי הולך ל-lo (במקום ל-hi) */
template<typename W> constexpr W middle(W m) {
    W rest = m;
    while (lsb(rest) != msb(rest)) rest ^= lsb(rest) | msb(rest);
    return rest;                                   /* ביט בודד, או W{} \
כשהספירה זוגית */
}

template<typename W> constexpr W lo_mid(W m) { return lo(m) | middle(m); }

template<typename W> constexpr W hi_mid(W m) { return m ^ lo_mid(m); }

/* ═══════════════════════════════════════════════════════════════
 * ד. מה שתוקן: הסטייה ב-header של C (DIFFERENTIAL_MARSHAL_H)
 *
 *    ה-header כתב:  flag<<… | fwd<<… | rev   →   [z f jjj kkk]
 *    הצורה שהוגדרה:                            →   [jjj kkk r x]
 *    ו-decompose_integral איבד את f.
 *
 *    הנחה (75%): f של ה-header הוא r של Unit. z הוא ביט השמירה.
 * ═══════════════════════════════════════════════════════════════ */
constexpr Layout UnitC = "[z f jjj kkk]";

/* מקידוד ה-header לצורה */
constexpr W from_header(W c) {
    W u{};
    u = put<Unit,'j'>(u, get<UnitC,'j'>(c));
    u = put<Unit,'k'>(u, get<UnitC,'k'>(c));
    u = put<Unit,'r'>(u, get<UnitC,'f'>(c));
    return u;
}

/* מהצורה לקידוד ה-header (x אין לו מקום שם — הולך לאיבוד) */
constexpr W to_header(W u) {
    W c{};
    c = put<UnitC,'j'>(c, get<Unit,'j'>(u));
    c = put<UnitC,'k'>(c, get<Unit,'k'>(u));
    c = put<UnitC,'f'>(c, get<Unit,'r'>(u));
    return c;
}

/* ∫⁻¹ מלא: [jjj kkk r x] → [qqq] × [qqq] × r × x — שום דבר לא הולך לאיבוד */
struct Parts { W dXdY, dYdX, r, x; };

constexpr Parts disintegrate(W u) {
    return {
        put<Q,'q'>(W{}, get<Unit,'j'>(u)),
        put<Q,'q'>(W{}, get<Unit,'k'>(u)),
        get<Unit,'r'>(u),
        get<Unit,'x'>(u)
    };
}

/* אינווריאנטים בלי מספרים */
static_assert(NOT_sign(NOT_sign(mask<Q,'q',W>())) == mask<Q,'q',W>());

static_assert((lo_mid(mask<Q,'q',W>()) | hi_mid(mask<Q,'q',W>())) == \
mask<Q,'q',W>());

static_assert(from_header(to_header(mask<Unit,'j',W>())) == mask<Unit,'j',W>());

static_assert(disintegrate(integral(ALL<W>, W{}, ONE<W>, W{})).dXdY == \
mask<Q,'q',W>());

/* ═══════════════════════════════════════════════════════════════
 * ה. בדיקות — כאן בלבד מותרים מספרים
 * ═══════════════════════════════════════════════════════════════ */
int main() {
    int bad = 0;
    const W MATRIX[6] = {0x1B12, 0xC322, 0x6432, 0x2982, 0x45A0, 0x45B2};
    const char *NAME[6] = {"OA", "CD", "GM", "AW", "NV", "MS"};

    /* כלל השרשרת, Pair, partial = partial_d — על כל המילים */
    for (unsigned v = 0; v <= 0xFFFF; ++v) {
        W w = static_cast<W>(v);
        if (chain<partial<'c'>, d_msb<Q,'q',W>>(w) != gather(w, \
msb(mask<UInt,'c',W>()))) ++bad;
        if (chain<partial<'g'>, d_hi <Q,'q',W>>(w) != gather(w, hi \
(mask<UInt,'g',W>()))) ++bad;
        if (chain<d<Pair,'i',W>, d_lo<Ident,'i',W>>(w) != gather(w, \
lo(mask<Pair,'i',W>()))) ++bad;
        if (get<Pair,'i'>(pair(w, W{}, W{})) != (w & 0xFF)) ++bad;
        if (partial<'a'>(w) != partial_d<'a'>(w)) ++bad;
    }

    /* log ∘ e^ = id */
    for (W n = 0; n < 3; ++n) {
        if (d_de<Q,'q',W>(e<Q,'q',W>(n)) != n) ++bad;
        if (d_de<UInt,'g',W>(e<UInt,'g',W>(n)) != n) ++bad;
    }
    for (W n = 0; n < 8; ++n)
        if (d_de<Ident,'i',W>(e<Ident,'i',W>(n)) != n) ++bad;

    /* ∫ ו-∫⁻¹ ללא איבוד, וגשר ל-header */
    for (W j = 0; j < 8; ++j) for (W k = 0; k < 8; ++k)
    for (W r = 0; r < 2; ++r) for (W x = 0; x < 2; ++x) {
        Parts p = disintegrate(integral(j, k, r, x));
        if (p.dXdY != j || p.dYdX != k || p.r != r || p.x != x) ++bad;
        W header = static_cast<W>((r << 6) | (j << 3) | k);       /* כפי \
שה-header של C כתב */
        if (to_header(integral(j, k, r, W{})) != header) ++bad;
        if (from_header(header) != integral(j, k, r, W{})) ++bad;
    }

    /* המטריצה */
    printf("        OA CD GM AW NV\n");
    for (int x = 0; x < 6; ++x) {
        W dX = MATRIX[x];
        printf("%s:   %3X%3X%3X%3X%3X\n", NAME[x],
               partial<'o'>(dX), partial<'c'>(dX), partial<'g'>(dX),
               partial<'a'>(dX), partial<'n'>(dX));
    }

    printf("NOT     : 001→%X  010→%X  011→%X  000→%X\n", NOT(1), NOT(2), \
NOT(3), NOT(0));
    printf("NOT_sign: 001→%X  010→%X  011→%X  000→%X\n", NOT_sign(1), \
NOT_sign(2), NOT_sign(3), NOT_sign(0));
    printf("q: lo=%X hi=%X | lo_mid=%X hi_mid=%X\n",
           lo(mask<Q,'q',W>()), hi(mask<Q,'q',W>()),
           lo_mid(mask<Q,'q',W>()), hi_mid(mask<Q,'q',W>()));
    printf("Delta: HIGH(FFFF)=%X LOW(FFFF)=%X hi=%X lo=%X\n",
           delta_HIGH(0xFFFF), delta_LOW(0xFFFF), delta_hi(0x00F0), \
delta_lo(0x000F));
    printf("failures=%d\n", bad);
    return bad != 0;
}
