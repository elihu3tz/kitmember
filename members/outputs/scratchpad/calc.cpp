#include "layout.hpp"

/* ── הצורות — בדיוק כפי שנכתבו ── */
constexpr Layout Ident = "[iiiiiiii]";
constexpr Layout UInt  = "[ooo ccc gg][g aaa nnn r]";
constexpr Layout Unit  = "[jjj kkk r x]";
constexpr Layout Q     = "[qqq]";
constexpr Layout Pair  = "[idididi][fi][dididid]";

using W = std::uint16_t;

/* ∂X/∂C : [ooo ccc gg][g aaa nnn r] → [qqq]   (שאר האותיות נמחקות) */
template<char Y> constexpr W partial(W dX) { return put<Q,'q'>(W{}, get<UInt,Y>(dX)); }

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
