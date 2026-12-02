#include "calculus.hpp"

using W = std::uint16_t;

constexpr Layout Ident = "[iiiiiiii]";
constexpr Layout UInt  = "[ooo ccc gg][g aaa nnn r]";
constexpr Layout Unit  = "[jjj kkk r x]";
constexpr Layout Q     = "[qqq]";
constexpr Layout Delta = "[dd dd dd dd]";
constexpr Layout Pair  = "[idididi][fi][dididid]";

/* ∂X/∂Y : UInt → Q */
template<char Y> constexpr W partial(W dX) { return d<UInt, Y, W>(dX); }

/* כלל השרשרת — ∂X/∂(e^Y) = ∂/∂(e^q) ∘ ∂X/∂Y */
template<char Y> constexpr W partial_log(W dX) { return chain<partial<Y>, d_de<Q,'q',W>>(dX); }

/* כלל השרשרת — סימן הנגזרת: ∂X/∂Y ואז ∂/∂(msb q) */
template<char Y> constexpr W sign(W dX)      { return chain<partial<Y>, d_msb<Q,'q',W>>(dX); }
template<char Y> constexpr W magnitude(W dX) { return chain<partial<Y>, d_below_msb<Q,'q',W>>(dX); }

/* NOT : [qqq] → [q̄q̄q̄] */
constexpr W NOT(W q) { return q ^ mask<Q,'q',W>(); }

/* ∫ : I(X,Y) = [∂X/∂Y]ʲ ⊎ [∂Y/∂X]ᵏ ⊎ rʳ ⊎ xˣ */
constexpr W integral(W dXdY, W dYdX, W r, W x) {
    W u{};
    u = scatter(u, d<Q,'q',W>(dXdY), mask<Unit,'j',W>());
    u = scatter(u, d<Q,'q',W>(dYdX), mask<Unit,'k',W>());
    u = scatter(u, r,                mask<Unit,'r',W>());
    u = scatter(u, x,                mask<Unit,'x',W>());
    return u;
}

/* Pair : Ident ⋈ Delta ⋈ f */
constexpr W pair(W ident, W delta, W f) {
    W p{};
    p = scatter(p, d<Ident,'i',W>(ident), mask<Pair,'i',W>());
    p = scatter(p, delta,                 mask<Pair,'d',W>());
    p = scatter(p, f,                     mask<Pair,'f',W>());
    return p;
}

/* Delta — חלקי HIGH/LOW של המילה, ו-hi/lo בתוך השדה */
constexpr W delta_HIGH(W w) { return gather<W>(w, HIGH<W> & mask<Delta,'d',W>()); }
constexpr W delta_hi  (W w) { return d_hi<Delta,'d',W>(w); }
