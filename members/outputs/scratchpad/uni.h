#include <stdint.h>
/* Core types */
typedef uint16_t Category;
typedef uint16_t Differential;
typedef uint16_t DifferentialOperator;
typedef uint8_t  PartialDerivative;
typedef uint8_t  Integral;
typedef uint16_t Unicode;
typedef uint8_t UTF8[3];
typedef uint8_t UTF16BE[2];
typedef uint8_t UTF16LE[2];
/* Category indices */
typedef enum {
    OA = 0,
    CD = 1,
    GM = 2,
    AW = 3,
    NV = 4,
    MS = 5
} Type;
/* Partial derivative codes */
typedef enum {
    Undefined       = 0b000,
    Positive        = 0b001,
    StrongPositive  = 0b010,
    Mixed           = 0b011,
    Reserved        = 0b100,
    Negative        = 0b101,
    StrongNegative  = 0b110,
    Unknown         = 0b111
} DerivativeCode;
/* ∂(XX) */
static const Differential D[6] = {
    [OA] = 0x1B12,
    [CD] = 0xC322,
    [GM] = 0x6432,
    [AW] = 0x2982,
    [NV] = 0x45A0,
    [MS] = 0x45B2
};
/* ∂/∂(YY) */
static const DifferentialOperator O[5] = {
    [OA] = 0xE000,
    [CD] = 0x1C00,
    [GM] = 0x0380,
    [AW] = 0x0070,
    [NV] = 0x000E
};
static const uint8_t S[5] = {
    [OA] = 13,
    [CD] = 10,
    [GM] = 7,
    [AW] = 4,
    [NV] = 1
};
/* ∂(XX)/∂(YY) */
PartialDerivative partial(Type XX, Type YY)
{
    if ((unsigned)XX >= 6 || (unsigned)YY >= 5)
        return Unknown;
    return (D[XX] & O[YY]) >> S[YY];
}
/* I(XX,YY) = ∂XX/∂YY ⊕ ∂YY/∂XX */
Integral integral(Type XX, Type YY)
{
    return (partial(XX, YY) << 3)
          | partial(YY, XX);
}
/* Unicode column */
Unicode unicode_category(Type XX)
{
    return 0xE000 | (XX << 4);
}
Unicode unicode_differential(Type XX)
{
    return 0xE100 | (XX << 4);
}
Unicode unicode_partial(Type XX, Type YY)
{
    return 0xE200 | (XX << 4) | YY;
}
Unicode unicode_integral(Type XX, Type YY)
{
    return 0xE300 | (XX << 4) | YY;
}
Unicode unicode_operator(Type XX)
{
    return 0xE400 | (XX << 4);
}
/* UTF-8 column — U+E000..U+EFFF */
void utf8(Unicode U, UTF8 out)
{
    out[0] = 0xE0 | ((U >> 12) & 0x0F);
    out[1] = 0x80 | ((U >> 6)  & 0x3F);
    out[2] = 0x80 | (U & 0x3F);
}
/* UTF-16BE column */
void utf16be(Unicode U, UTF16BE out)
{
    out[0] = (U >> 8) & 0xFF;
    out[1] = U & 0xFF;
}
/* UTF-16LE column */
void utf16le(Unicode U, UTF16LE out)
{
    out[0] = U & 0xFF;
    out[1] = (U >> 8) & 0xFF;
}
/* Combined representation */
typedef struct {
    Unicode unicode;
    UTF8 utf8;
    UTF16BE utf16be;
    UTF16LE utf16le;
} Glyph;
Glyph glyph(Unicode U)
{
    Glyph G;
    G.unicode = U;
    utf8(U, G.utf8);
    utf16be(U, G.utf16be);
    utf16le(U, G.utf16le);
    return G;
}
/* Typed partial derivative glyph functions */
Glyph d(Type XX)
{
    return glyph(unicode_differential(XX));
}
Glyph dd(Type XX, Type YY)
{
    return glyph(unicode_partial(XX, YY));
}
Glyph op(Type XX)
{
    return glyph(unicode_operator(XX));
}
Glyph I(Type XX, Type YY)
{
    return glyph(unicode_integral(XX, YY));
}
/* Table 1: Unicode + UTF-8 */
typedef struct {
    const char *component;
    Unicode unicode;
    UTF8 utf8;
} UTF8Row;
static const UTF8Row table_utf8[] = {
    {"OA",           0xE000, {0xEE, 0x80, 0x80}},
    {"CD",           0xE010, {0xEE, 0x80, 0x90}},
    {"d(OA)",        0xE100, {0xEE, 0x84, 0x80}},
    {"d(OA)/d(CD)",  0xE201, {0xEE, 0x88, 0x81}},
    {"d(CD)/d(OA)",  0xE210, {0xEE, 0x88, 0x90}},
    {"I(OA,CD)",     0xE301, {0xEE, 0x8C, 0x81}}
};
/* Table 2: Unicode + UTF-16BE + UTF-16LE */
typedef struct {
    const char *component;
    Unicode unicode;
    UTF16BE utf16be;
    UTF16LE utf16le;
} UTF16Row;
static const UTF16Row table_utf16[] = {
    {"OA",          0xE000, {0xE0,0x00}, {0x00,0xE0}},
    {"CD",          0xE010, {0xE0,0x10}, {0x10,0xE0}},
    {"d(OA)",       0xE100, {0xE1,0x00}, {0x00,0xE1}},
    {"d(OA)/d(CD)", 0xE201, {0xE2,0x01}, {0x01,0xE2}},
    {"d(CD)/d(OA)", 0xE210, {0xE2,0x10}, {0x10,0xE2}},
    {"I(OA,CD)",    0xE301, {0xE3,0x01}, {0x01,0xE3}}
};
