/*
 * marshal_laws.h — חוקים פונקציונליים על ה-marshal
 *
 *   join   = marshal      : Identity × Payload → Wire
 *   split  = unmarshal    : Wire → Identity × Payload
 *   first  = identity     : Wire → Identity      (הבתים של ה-Unicode BE)
 *   last   = payload      : Wire → Payload
 *   invert = HIGH ↔ LOW   : BE ↔ LE, ~HIGH = LOW, NOT(q)
 *
 *   Projection     : first(join(a,b)) = a,  last(join(a,b)) = b
 *   Identity       : split(join(a,b)) = (a,b)
 *   Reconstruction : join(first(p), last(p)) = p
 *   Involution     : invert(invert(b)) = b,  invert(HIGH) = LOW
 *
 * חוקים על קבועים — _Static_assert. חוקים על פונקציות — בזמן ריצה, על כל התחום.
 * אין ליטרלים מספריים: האטומים הם ONE, ZERO, CHAR_BIT, ושמות ה-enum.
 */
#ifndef MARSHAL_LAWS_H
#define MARSHAL_LAWS_H

#include "differential_marshal.h"
#include <limits.h>
#include <stdio.h>

/* ═══════════ אטומים ═══════════ */
#define ONE     (!0)
#define ZERO    (!ONE)
#define ALL16   ((u16)~(u16)ZERO)
#define LOW16   ((u16)(ALL16 >> CHAR_BIT))
#define HIGH16  ((u16)(ALL16 << CHAR_BIT))
#define MSB8    ((u8)((u8)LOW16 ^ ((u8)LOW16 >> ONE)))

/* ═══════════ join / first / last על בתים: HIGH ⋈ LOW ═══════════ */
#define JOIN8(a, b)   ((u16)(((u16)(u8)(a) << CHAR_BIT) | (u16)(u8)(b)))
#define FIRST8(p)     ((u8)((u16)(p) >> CHAR_BIT))
#define LAST8(p)      ((u8)((u16)(p) & LOW16))
#define LAWS8(a, b)   (FIRST8(JOIN8(a, b)) == (u8)(a) && \
                       LAST8(JOIN8(a, b))  == (u8)(b) && \
                       JOIN8(FIRST8(JOIN8(a, b)), LAST8(JOIN8(a, b))) == JOIN8(a, b))

/* ═══════════ invert ═══════════ */
#define INVERT16(m)   ((u16)~(u16)(m))                                   /* HIGH ↔ LOW */
#define SWAP16(v)     JOIN8(LAST8(v), FIRST8(v))                         /* BE ↔ LE   */
#define Q_MASK        ((u8)UNKNOWN)                                      /* [qqq] */
#define NOT_Q(q)      ((u8)((u8)(q) ^ Q_MASK))

/* ═══════════ חוקים בזמן קימפול ═══════════ */
_Static_assert(LAWS8(UNKNOWN, STRONG_NEGATIVE),           "Projection/Reconstruction");
_Static_assert(LAWS8(CATEGORY_COUNT, DIFFERENTIAL_OPERATOR), "Projection/Reconstruction");
_Static_assert(LAWS8(HIGH16, LOW16),                      "Projection/Reconstruction");
_Static_assert(INVERT16(HIGH16) == LOW16,                 "invert(High) == Low");
_Static_assert(INVERT16(LOW16)  == HIGH16,                "invert(Low) == High");
_Static_assert(INVERT16(INVERT16(HIGH16)) == HIGH16,      "Involution");
_Static_assert(SWAP16(HIGH16) == LOW16,                   "swap(High) == Low");
_Static_assert(SWAP16(SWAP16(JOIN8(MS, UNKNOWN))) == JOIN8(MS, UNKNOWN), "Involution: BE↔LE");
_Static_assert(NOT_Q(UNDEFINED)       == UNKNOWN,         "NOT: Undefined ↔ Unknown");
_Static_assert(NOT_Q(MIXED)           == RESERVED,        "NOT: Mixed ↔ Reserved");
_Static_assert(NOT_Q(POSITIVE)        == STRONG_NEGATIVE, "NOT: Positive ↔ StrongNegative");
_Static_assert(NOT_Q(STRONG_POSITIVE) == NEGATIVE,        "NOT: StrongPositive ↔ Negative");
_Static_assert(NOT_Q(NOT_Q(POSITIVE)) == POSITIVE,        "Involution: NOT");

/* ═══════════ join / first / last / split על ה-wire ═══════════ */
static inline size_t law_payload_size(ComponentType t)
{
    return (t == PARTIAL_DERIVATIVE || t == INTEGRAL) ? sizeof(Bytes1) : sizeof(Bytes2);
}

static inline StackLevel law_level(ComponentType t)
{
    switch (t) {
        case CATEGORY:           return S0;
        case PARTIAL_DERIVATIVE: return S2;
        case INTEGRAL:           return S3;
        default:                 return S1;
    }
}

static inline ByteBuffer wire_join(Identity a, const u8 *b)
{
    Component c = { .identity = a, .level = law_level(a.type),
                    .payload_size = law_payload_size(a.type) };
    memcpy(c.payload, b, c.payload_size);
    return marshal(c);
}

static inline bool wire_first(ByteBuffer p, Identity *out)
{
    return p.size > sizeof(Bytes2) &&
           unmarshal_utf16be((Bytes2){{ p.data[ZERO], p.data[ONE] }}, out);
}

static inline size_t wire_last(ByteBuffer p, u8 *out)
{
    size_t n = p.size - sizeof(Bytes2);
    memcpy(out, p.data + sizeof(Bytes2), n);
    return n;
}

static inline bool wire_split(ByteBuffer p, Component *out) { return unmarshal(p, out); }

static inline bool identity_eq(Identity a, Identity b)
{
    return a.type == b.type && a.x == b.x && a.y == b.y;
}

static inline bool buffer_eq(ByteBuffer a, ByteBuffer b)
{
    return a.size == b.size && memcmp(a.data, b.data, a.size) == ZERO;
}

static inline Bytes2 invert_bytes(Bytes2 b) { return (Bytes2){{ b.data[ONE], b.data[ZERO] }}; }

/* ═══════════ תלות ועצמאות — על זוגות (a,b) ═══════════ */
typedef struct { u16 a, b; } LawPair;

/* B תלוי פונקציונלית ב-A: a₁ = a₂ ⟹ b₁ = b₂ */
static inline bool is_dependent(const LawPair *p, size_t n)
{
    for (size_t i = ZERO; i < n; ++i)
        for (size_t j = i + ONE; j < n; ++j)
            if (p[i].a == p[j].a && p[i].b != p[j].b) return false;
    return true;
}

static inline bool pair_in(const LawPair *p, size_t n, u16 a, u16 b)
{
    for (size_t i = ZERO; i < n; ++i) if (p[i].a == a && p[i].b == b) return true;
    return false;
}

/* A ו-B עצמאיים לוגית: R = π_A(R) × π_B(R) */
static inline bool is_independent(const LawPair *p, size_t n)
{
    for (size_t i = ZERO; i < n; ++i)
        for (size_t j = ZERO; j < n; ++j)
            if (!pair_in(p, n, p[i].a, p[j].b)) return false;
    return true;
}

static inline void flip_pairs(LawPair *p, size_t n)
{
    for (size_t i = ZERO; i < n; ++i) { u16 t = p[i].a; p[i].a = p[i].b; p[i].b = t; }
}

/* ═══════════ תוצאות ═══════════ */
typedef struct {
    const char *name;
    unsigned long checked;
    unsigned long violated;
    bool expected;          /* true = חוק שאמור להתקיים */
    const char *note;
} LawResult;

typedef struct {
    LawResult r[24];
    size_t n;
} LawReport;

static inline LawResult *law(LawReport *rep, const char *name, bool expected, const char *note)
{
    LawResult *x = &rep->r[rep->n++];
    *x = (LawResult){ name, ZERO, ZERO, expected, note };
    return x;
}

static inline void law_check(LawResult *x, bool ok) { x->checked++; if (!ok) x->violated++; }

/* כל ה-Identity התקינים: כל ה-codepoints ש-unmarshal_unicode מקבל */
static inline size_t valid_identities(Identity *out)
{
    size_t n = ZERO;
    for (unsigned long u = ZERO; u <= ALL16; ++u) {
        Identity id;
        if (unmarshal_unicode((u16)u, &id)) out[n++] = id;
    }
    return n;
}

static inline bool payload_valid(ComponentType t, const u8 *b)
{
    if (t == PARTIAL_DERIVATIVE) return b[ZERO] <= Q_MASK;
    if (t == INTEGRAL)           return !(b[ZERO] & MSB8);
    return true;
}

/* ═══════════ הרצת כל החוקים ═══════════ */
static inline LawReport run_marshal_laws(void)
{
    LawReport rep = { .n = ZERO };
    Identity ids[CATEGORY_COUNT * CATEGORY_COUNT * (DIFFERENTIAL_OPERATOR + ONE)];
    size_t nid = valid_identities(ids);

    LawResult *L_first = law(&rep, "Projection: first(join(a,b)) == a", true, "wire, כל התחום");
    LawResult *L_last  = law(&rep, "Projection: last(join(a,b)) == b",  true, "wire, כל התחום");
    LawResult *L_split = law(&rep, "Identity: split(join(a,b)) == (a,b)", true, "unmarshal ∘ marshal");
    LawResult *L_join  = law(&rep, "Reconstruction: join(first(p),last(p)) == p", true, "marshal ∘ unmarshal");
    LawResult *L_inv   = law(&rep, "Involution: invert(invert(b)) == b", true, "BE ↔ LE");
    LawResult *L_le    = law(&rep, "utf16le == invert(utf16be)", true, "LE תלוי ב-BE דרך invert");
    LawResult *L_u8    = law(&rep, "Identity: split(join) on UTF-8", true, "unmarshal_utf8 ∘ marshal_utf8");

    for (size_t k = ZERO; k < nid; ++k) {
        Identity a = ids[k];
        size_t sz = law_payload_size(a.type);
        unsigned long top = sz == sizeof(Bytes1) ? (unsigned long)LOW16 : (unsigned long)ALL16;
        for (unsigned long v = ZERO; v <= top; ++v) {
            u8 b[sizeof(Bytes2)];
            if (sz == sizeof(Bytes1)) b[ZERO] = (u8)v;
            else { b[ZERO] = FIRST8(v); b[ONE] = LAST8(v); }
            if (!payload_valid(a.type, b)) continue;

            ByteBuffer p = wire_join(a, b);
            Identity f; u8 l[sizeof(Bytes2)]; Component s;
            law_check(L_first, wire_first(p, &f) && identity_eq(f, a));
            law_check(L_last,  wire_last(p, l) == sz && memcmp(l, b, sz) == ZERO);
            law_check(L_split, wire_split(p, &s) && identity_eq(s.identity, a) &&
                               s.payload_size == sz && memcmp(s.payload, b, sz) == ZERO);
            law_check(L_join,  wire_first(p, &f) && wire_last(p, l) == sz &&
                               buffer_eq(wire_join(f, l), p));
        }
        Bytes2 be = marshal_utf16be(a), le = marshal_utf16le(a);
        Bytes2 back = invert_bytes(invert_bytes(be)), inv = invert_bytes(be);
        law_check(L_inv, memcmp(back.data, be.data, sizeof(Bytes2)) == ZERO);
        law_check(L_le,  memcmp(inv.data,  le.data, sizeof(Bytes2)) == ZERO);
        Identity u;
        law_check(L_u8, unmarshal_utf8(marshal_utf8(a), &u) && identity_eq(u, a));
    }

    /* ── אנכי: S1 ↔ S2 ו-S2 ↔ S3 ── */
    LawResult *L_s1 = law(&rep, "Reconstruction S1: compose(decompose(D)) == D", true, "שורות MATRIX");
    LawResult *L_r  = law(&rep, "Reconstruction S1 על כל 16 הביטים", false, "ביט r נמחק ב-compose");
    LawResult *L_s3 = law(&rep, "Reconstruction S3: integrate(decompose(I)) == I, flag=0", true, "");
    LawResult *L_f  = law(&rep, "Reconstruction S3 עם flag", false, "decompose_integral מאבד את flag");

    for (CategoryID x = OA; x < CATEGORY_COUNT; ++x)
        for (unsigned long v = ZERO; v <= ALL16; ++v) {
            Differential d = { .x = x, .payload = marshal_u16((u16)v) }, back;
            PartialDerivative J[MS];
            bool ok = decompose_differential(d, J) && compose(x, J, &back) &&
                      unmarshal_u16(back.payload) == (u16)v;
            if (unmarshal_u16(d.payload) == unmarshal_u16(MATRIX[x])) law_check(L_s1, ok);
            law_check(L_r, ok);
        }

    for (CategoryID x = OA; x < MS; ++x)
        for (CategoryID y = x + ONE; y < MS; ++y)
            for (unsigned long v = ZERO; v <= LOW16; ++v) {
                if (v & MSB8) continue;
                Integral I = { .x = x, .y = y, .payload = {{ (u8)v }} }, back;
                PartialDerivative P[sizeof(Bytes2)];
                bool flag = (v & (MSB8 >> ONE)) != ZERO;
                bool ok = decompose_integral(I, P) && integrate(P[ZERO], P[ONE], flag, &back) &&
                          back.payload.data[ZERO] == I.payload.data[ZERO];
                bool ok0 = decompose_integral(I, P) && integrate(P[ZERO], P[ONE], false, &back) &&
                           back.payload.data[ZERO] == I.payload.data[ZERO];
                if (!flag) law_check(L_s3, ok0);
                law_check(L_f, ok0);
                (void)ok;
            }

    /* ── תלות ועצמאות ── */
    LawPair q[Q_MASK + ONE], jk[(Q_MASK + ONE) * (Q_MASK + ONE)], bele[sizeof ids / sizeof *ids];
    LawPair dxdy[CATEGORY_COUNT * MS];
    size_t nq = ZERO, njk = ZERO, nb = ZERO, nd = ZERO;

    for (unsigned v = UNDEFINED; v <= UNKNOWN; ++v) q[nq++] = (LawPair){ (u16)v, NOT_Q(v) };
    for (unsigned j = UNDEFINED; j <= UNKNOWN; ++j)
        for (unsigned k = UNDEFINED; k <= UNKNOWN; ++k) jk[njk++] = (LawPair){ (u16)j, (u16)k };
    for (size_t k = ZERO; k < nid; ++k)
        bele[nb++] = (LawPair){ unmarshal_u16(marshal_utf16be(ids[k])),
                                unmarshal_u16(marshal_utf16le(ids[k])) };
    TypedStacks st;
    if (build_stacks(&st))
        for (size_t k = ZERO; k < st.S2.size; ++k) {
            PartialDerivative J = st.S2.data[k];
            Identity id = { PARTIAL_DERIVATIVE, J.x, J.y };
            dxdy[nd++] = (LawPair){ marshal_unicode(id), J.payload.data[ZERO] };
        }

    LawResult *D1 = law(&rep, "Dependent: NOT(q) = f(q)", true, "");
    law_check(D1, is_dependent(q, nq));
    flip_pairs(q, nq);
    LawResult *D2 = law(&rep, "Dependent: q = f(NOT(q))", true, "NOT הפיך");
    law_check(D2, is_dependent(q, nq));
    LawResult *D3 = law(&rep, "Dependent: LE = f(BE) ו-BE = f(LE)", true, "");
    law_check(D3, is_dependent(bele, nb));
    flip_pairs(bele, nb);
    law_check(D3, is_dependent(bele, nb));
    LawResult *D4 = law(&rep, "Dependent: ∂X/∂Y = f(Identity)", true, "MATRIX הוא פונקציה");
    law_check(D4, is_dependent(dxdy, nd));
    LawResult *I1 = law(&rep, "Independent: j × k ב-[jjj kkk r x]", true, "");
    law_check(I1, is_independent(jk, njk));
    LawResult *I2 = law(&rep, "Independent ≠ !Dependent: NOT(q) ו-q", false, "תלויים, ולכן לא עצמאיים");
    law_check(I2, is_independent(q, nq));

    return rep;
}

/* מספר ההפרות בחוקים שאמורים להתקיים */
static inline unsigned long law_failures(const LawReport *rep)
{
    unsigned long f = ZERO;
    for (size_t i = ZERO; i < rep->n; ++i) if (rep->r[i].expected) f += rep->r[i].violated;
    return f;
}

#endif /* MARSHAL_LAWS_H */
