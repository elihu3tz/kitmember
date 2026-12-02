#pragma once
#include <cstddef>
#include <cstdint>

/* ═══════════ האטומים היחידים: lsb msb lo hi LOW HIGH ═══════════ */
template<typename W> constexpr W ALL = static_cast<W>(~W{});
template<typename W> constexpr W ONE = !W{};                 /* e⁰ — הביט הימני של המילה */

template<typename W> constexpr W lsb(W m) { return m & static_cast<W>(~m + ONE<W>); }
template<typename W> constexpr W msb(W m) {
    W top{};
    for (W rest = m; rest; rest ^= lsb(rest)) top = lsb(rest);
    return top;
}
/* lo/hi — חצי תחתון/עליון של כל מסכה, גם מפוצלת או משולבת. האמצעי הולך ל-hi */
template<typename W> constexpr W lo(W m) {
    W out{}, rest = m;
    while (lsb(rest) != msb(rest)) { out |= lsb(rest); rest ^= lsb(rest) | msb(rest); }
    return out;
}
template<typename W> constexpr W hi(W m) { return m ^ lo(m); }
template<typename W> constexpr W LOW  = lo(ALL<W>);          /* חצי המילה — מלא */
template<typename W> constexpr W HIGH = hi(ALL<W>);

/* ═══════════ צורות ═══════════ */
template<std::size_t N>
struct Layout {
    char s[N];
    constexpr Layout(const char (&p)[N]) { for (std::size_t k{}; k < N; ++k) s[k] = p[k]; }
};
constexpr bool is_bit(char c) { return c != ' ' && c != '[' && c != ']' && c != '\0'; }

template<Layout P, char L, typename W>
constexpr W mask() {
    W m{}, at = ONE<W>;
    for (std::size_t k = sizeof(P.s); k--;) {
        if (!is_bit(P.s[k])) continue;
        if (P.s[k] == L) m |= at;
        at <<= ONE<W>;
    }
    return m;
}

/* ═══════════ ∂ ו-∫ על מסכה כלשהי ═══════════ */
template<typename W> constexpr W gather(W w, W m) {          /* ∂ : מילה → שדה */
    W out{}, dst = ONE<W>;
    for (W rest = m; rest; rest ^= lsb(rest), dst <<= ONE<W>)
        if (w & lsb(rest)) out |= dst;
    return out;
}
template<typename W> constexpr W scatter(W w, W v, W m) {    /* ∫ : שדה → מילה */
    W src = ONE<W>;
    for (W rest = m; rest; rest ^= lsb(rest), src <<= ONE<W>)
        w = (v & src) ? (w | lsb(rest)) : (w & ~lsb(rest));
    return w;
}

/* ═══════════ e^ ו-log ═══════════ */
template<typename W> constexpr W exp(W n) {                  /* מעריך → ביט בודד */
    W b = ONE<W>;
    while (n--) b <<= ONE<W>;
    return b;
}
template<typename W> constexpr W log(W v) {                  /* ביט עליון → מעריך */
    if (!v) return ALL<W>;                                   /* log(0) — Undefined */
    W n{};
    for (W b = msb(v); b != ONE<W>; b >>= ONE<W>) ++n;
    return n;
}

/* ═══════════ נגזרות חלקיות ═══════════ */
template<Layout P, char L, typename W> constexpr W d   (W w) { return gather(w,      mask<P,L,W>());  }
template<Layout P, char L, typename W> constexpr W d_lo(W w) { return gather(w, lo (mask<P,L,W>())); }
template<Layout P, char L, typename W> constexpr W d_hi(W w) { return gather(w, hi (mask<P,L,W>())); }
template<Layout P, char L, typename W> constexpr W d_msb(W w){ return gather(w, msb(mask<P,L,W>())); }
template<Layout P, char L, typename W> constexpr W d_lsb(W w){ return gather(w, lsb(mask<P,L,W>())); }
template<Layout P, char L, typename W> constexpr W d_below_msb(W w){ return gather<W>(w, mask<P,L,W>() ^ msb(mask<P,L,W>())); }

/* e^ חלקי: מעריך → ביט בודד בתוך השדה L */
template<Layout P, char L, typename W> constexpr W e(W n) { return scatter(W{}, exp(n), mask<P,L,W>()); }

/* ∂/∂(e^L) = log — חלקי: הנגזרת לפי הקואורדינטה המעריכית של L מחזירה את המעריך */
template<Layout P, char L, typename W> constexpr W d_de(W w) { return log(d<P,L,W>(w)); }

/* ═══════════ כלל השרשרת ═══════════
 *   ∂X/∂Z = ∂Y/∂Z ∘ ∂X/∂Y     — הרכבה משמאל לימין, לפי סדר הגזירה  */
template<auto... D, typename W> constexpr W chain(W w) { ((w = D(w)), ...); return w; }
