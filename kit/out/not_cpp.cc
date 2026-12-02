// calculus.cc — חשבון דיפרנציאלי על צורות ביטים
// האטומים היחידים: lsb msb lo hi LOW HIGH. אין ליטרלים מספריים.
// קימפול: g++ -std=c++20 -c calculus.cc

#include <cstddef>

#include <cstdint>

using W = std::uint16_t;

/* ═══════════ אטומים ═══════════ */
template<typename W> constexpr W ALL = static_cast<W>(~W{});

template<typename W> constexpr W ONE = !W{};

                       // e⁰

template<typename W> constexpr W lsb(W m) { return m & static_cast<W>(~m + \
ONE<W>); }

template<typename W> constexpr W msb(W m) { W t{}; for (W r = m; r; r ^= \
lsb(r)) t = lsb(r); return t; }

/* lo/hi — חצאים של מסכה כלשהי, גם אם היא מפוצלת או משולבת */
template<typename W> constexpr W lo(W m) {
    W out{}, rest = m;
    while (lsb(rest) != msb(rest)) { out |= lsb(rest); rest ^= lsb(rest) | \
msb(rest); }
    return out;
}

template<typename W> constexpr W hi(W m) { return m ^ lo(m); }

template<typename W> constexpr W LOW  = lo(ALL<W>);

                 // של המילה כולה
template<typename W> constexpr W HIGH = hi(ALL<W>);

/* ═══════════ צורה ═══════════ */
template<std::size_t N>
struct Layout {
    char s[N];
    constexpr Layout(const char (&p)[N]) { for (std::size_t k{}; k < N; ++k) \
s[k] = p[k]; }
};

constexpr bool is_bit(char c) { return c != ' ' && c != '[' && c != ']' && c \
!= '\0'; }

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

/* ═══════════ ∂ ו-∫ על מסכה ═══════════ */
template<typename W> constexpr W gather(W w, W m) {                 \
// ∂ : מילה → שדה
    W out{}, dst = ONE<W>;
    for (W rest = m; rest; rest ^= lsb(rest), dst <<= ONE<W>)
        if (w & lsb(rest)) out |= dst;
    return out;
}

template<typename W> constexpr W scatter(W w, W v, W m) {           \
// ∫ : שדה → מילה
    W src = ONE<W>;
    for (W rest = m; rest; rest ^= lsb(rest), src <<= ONE<W>)
        w = (v & src) ? (w | lsb(rest)) : (w & ~lsb(rest));
    return w;
}

/* get/put — לפי אות בצורה */
template<Layout P, char L, typename W> constexpr W get(W w)      { return \
gather (w,    mask<P,L,W>()); }

template<Layout P, char L, typename W> constexpr W put(W w, W v) { return \
scatter(w, v, mask<P,L,W>()); }

/* ═══════════ e^ ו-log ═══════════ */
template<typename W> constexpr W exp(W n) { W b = ONE<W>; while (n--) b <<= \
ONE<W>; return b; }

template<typename W> constexpr W log(W v) {
    if (!v) return ALL<W>;                                           \
// log(0) = Undefined
    W n{}; for (W b = msb(v); b != ONE<W>; b >>= ONE<W>) ++n; return n;
}

/* ═══════════ ∂ חלקי — לפי אות, לפי חצי, או לפי קצה ═══════════ */
template<Layout P, char L, typename W> constexpr W d    (W w) { return \
gather(w,      mask<P,L,W>());  }

template<Layout P, char L, typename W> constexpr W d_hi (W w) { return \
gather(w, hi (mask<P,L,W>())); }

template<Layout P, char L, typename W> constexpr W d_lo (W w) { return \
gather(w, lo (mask<P,L,W>())); }

template<Layout P, char L, typename W> constexpr W d_msb(W w) { return \
gather(w, msb(mask<P,L,W>())); }

template<Layout P, char L, typename W> constexpr W d_lsb(W w) { return \
gather(w, lsb(mask<P,L,W>())); }

template<Layout P, char L, typename W> constexpr W d_below_msb(W w) {
    return gather<W>(w, mask<P,L,W>() ^ msb(mask<P,L,W>()));
}

/* e^ חלקי — מעריך → ביט בודד בתוך השדה L */
template<Layout P, char L, typename W> constexpr W e(W n) { return \
scatter(W{}, exp(n), mask<P,L,W>()); }

/* ∂/∂(e^L) = log — חלקי */
template<Layout P, char L, typename W> constexpr W d_de(W w) { return \
log(d<P,L,W>(w)); }

/* כלל השרשרת: ∂X/∂Z = ∂Y/∂Z ∘ ∂X/∂Y */
template<auto... D, typename W> constexpr W chain(W w) { ((w = D(w)), ...); \
return w; }

/* ═══════════ הצורות ═══════════ */
constexpr Layout Ident = "[iiiiiiii]";

constexpr Layout UInt  = "[ooo ccc gg][g aaa nnn r]";

constexpr Layout Unit  = "[jjj kkk r x]";

constexpr Layout Q     = "[qqq]";

constexpr Layout Pair  = "[idididi][fi][dididid]";

/* ∂X/∂Y : [ooo ccc gg][g aaa nnn r] → [qqq]   (כל שאר האותיות נמחקות) */
template<char Y> constexpr W partial(W dX) { return put<Q,'q'>(W{}, \
get<UInt,Y>(dX)); }

template<char Y> constexpr W partial_log(W dX) { return chain<partial<Y>, \
d_de<Q,'q',W>>(dX); }

        // ∂X/∂(e^Y)
template<char Y> constexpr W sign       (W dX) { return chain<partial<Y>, \
d_msb<Q,'q',W>>(dX); }

template<char Y> constexpr W magnitude  (W dX) { return chain<partial<Y>, \
d_below_msb<Q,'q',W>>(dX); }

/* NOT : [qqq] → [q̄q̄q̄] */
constexpr W NOT(W q) { return q ^ mask<Q,'q',W>(); }

/* I(X,Y) : [qqq] × [qqq] → [jjj kkk r x] */
constexpr W integral(W dXdY, W dYdX, W r, W x) {
    W u{};
    u = put<Unit,'j'>(u, get<Q,'q'>(dXdY));
    u = put<Unit,'k'>(u, get<Q,'q'>(dYdX));
    u = put<Unit,'r'>(u, r);
    u = put<Unit,'x'>(u, x);
    return u;
}

/* Pair : [iiiiiiii] ⋈ [ddddddd] ⋈ [f] → [idididi][fi][dididid] */
constexpr W pair(W ident, W delta, W f) {
    W p{};
    p = put<Pair,'i'>(p, get<Ident,'i'>(ident));
    p = put<Pair,'d'>(p, delta);
    p = put<Pair,'f'>(p, f);
    return p;
}

/* ═══════════ אינווריאנטים — נבדקים בזמן קימפול, בלי מספרים ═══════════ */
static_assert(HIGH<W> == static_cast<W>(~LOW<W>));

static_assert(msb(ALL<W>) == msb(HIGH<W>) && lsb(ALL<W>) == lsb(LOW<W>));

static_assert(lsb(ALL<W>) == ONE<W>);

static_assert(log(exp(ONE<W>)) == ONE<W>);

                                          // log ∘ e^ = id
static_assert(d_de<UInt,'g',W>(e<UInt,'g',W>(ONE<W>)) == ONE<W>);

                   // גם ב-g המפוצל
static_assert(NOT(NOT(mask<Q,'q',W>())) == mask<Q,'q',W>());

                        // NOT ∘ NOT = id
static_assert(chain<partial<'c'>, d_msb<Q,'q',W>>(ALL<W>)                      \
     // כלל השרשרת
              == gather(ALL<W>, msb(mask<UInt,'c',W>())));

static_assert(get<Pair,'i'>(pair(ALL<W>, W{}, W{})) == get<Ident,'i'>(ALL<W>));
