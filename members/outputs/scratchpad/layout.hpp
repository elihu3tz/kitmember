#pragma once
#include <cstddef>
#include <cstdint>

/* ── המנוע: אות אחת = ביט אחד. זה ה"מספר" היחיד בכל הקוד ── */
template<std::size_t N>
struct Layout {
    char s[N];
    constexpr Layout(const char (&p)[N]) { for (std::size_t k{}; k < N; ++k) s[k] = p[k]; }
};
constexpr bool is_bit(char c) { return c != ' ' && c != '[' && c != ']' && c != '\0'; }

/* ∂ — אוסף את כל הביטים של האות L, גם אם הם מפוזרים או משולבים */
template<Layout P, char L, typename W>
constexpr W get(W w) {
    W out{}, src = 1, dst = 1;
    for (std::size_t k = sizeof(P.s); k--;) {
        if (!is_bit(P.s[k])) continue;
        if (P.s[k] == L) { if (w & src) out |= dst; dst <<= 1; }
        src <<= 1;
    }
    return out;
}

/* ∫ — מפזר ערך לתוך המקומות של האות L */
template<Layout P, char L, typename W>
constexpr W put(W w, W v) {
    W src = 1, dst = 1;
    for (std::size_t k = sizeof(P.s); k--;) {
        if (!is_bit(P.s[k])) continue;
        if (P.s[k] == L) { w = (v & src) ? (w | dst) : (w & ~dst); src <<= 1; }
        dst <<= 1;
    }
    return w;
}

/* כל הביטים של האות L דולקים */
template<Layout P, char L, typename W>
constexpr W mask() { return put<P, L, W>(W{}, static_cast<W>(~W{})); }
