#ifndef DIFFERENTIAL_MARSHAL_H
#define DIFFERENTIAL_MARSHAL_H
#include <stdint.h>
#include <stddef.h>
#include <stdbool.h>
#include <string.h>
typedef uint8_t  u8;
typedef uint16_t u16;
typedef enum {
    OA, CD, GM, AW, NV, MS,
    CATEGORY_COUNT
} CategoryID;
typedef enum {
    CATEGORY             = 0x0,
    DIFFERENTIAL         = 0x1,
    PARTIAL_DERIVATIVE   = 0x2,
    INTEGRAL             = 0x3,
    DIFFERENTIAL_OPERATOR = 0x4
} ComponentType;
typedef enum { S0 = 0, S1 = 1, S2 = 2, S3 = 3 } StackLevel;
typedef enum {
    UNDEFINED = 0x00, POSITIVE = 0x01, STRONG_POSITIVE = 0x02, MIXED = 0x03,
    RESERVED = 0x04, NEGATIVE = 0x05, STRONG_NEGATIVE = 0x06, UNKNOWN = 0x07
} DerivativeCode;
typedef enum { BINARY, UTF8, UTF16BE, UTF16LE, TRUETYPE } Representation;
typedef struct { u8 data[1]; } Bytes1;
typedef struct { u8 data[2]; } Bytes2;
typedef struct { u8 data[3]; } Bytes3;
typedef struct { u8 data[4]; size_t size; } ByteBuffer;
typedef struct { ComponentType type; CategoryID x; CategoryID y; } Identity;
typedef struct { Identity identity; StackLevel level; u8 payload[2]; size_t payload_size; } Component;
typedef struct { CategoryID id; Bytes2 payload; } Category;
typedef struct { CategoryID x; Bytes2 payload; } Differential;
typedef struct { CategoryID y; Bytes2 mask; u8 shift; } DifferentialOperator;
typedef struct { CategoryID x; CategoryID y; Bytes1 payload; } PartialDerivative;
typedef struct { CategoryID x; CategoryID y; Bytes1 payload; } Integral;
typedef struct { Category data[6]; size_t size; } CategoryStack;
typedef struct { Differential data[6]; size_t size; } DifferentialStack;
typedef struct { DifferentialOperator data[5]; size_t size; } OperatorStack;
typedef struct { PartialDerivative data[30]; size_t size; } PartialDerivativeStack;
typedef struct { Integral data[10]; size_t size; } IntegralStack;
typedef struct {
    CategoryStack S0; DifferentialStack S1; PartialDerivativeStack S2;
    IntegralStack S3; OperatorStack OP;
} TypedStacks;
static const Bytes2 CATEGORY_BYTES[6] = {
    {{0x4F, 0x41}}, {{0x43, 0x44}}, {{0x47, 0x4D}},
    {{0x41, 0x57}}, {{0x4E, 0x56}}, {{0x4D, 0x53}}
};
static const Bytes2 MATRIX[6] = {
    {{0x1B, 0x12}}, {{0xC3, 0x22}}, {{0x64, 0x32}},
    {{0x29, 0x82}}, {{0x45, 0xA0}}, {{0x45, 0xB2}}
};
static inline bool valid_category(CategoryID x) { return (unsigned)x < CATEGORY_COUNT; }
static inline bool valid_operator(CategoryID y) { return (unsigned)y < MS; }
static inline Bytes2 marshal_u16(u16 value) { return (Bytes2){{ (u8)(value >> 8), (u8)value }}; }
static inline u16 unmarshal_u16(Bytes2 bytes) { return ((u16)bytes.data[0] << 8) | (u16)bytes.data[1]; }
static inline u16 marshal_unicode(Identity id)
{
    return (u16)(0xE000 | ((u16)id.type << 8) | ((u16)id.x << 4) | (u16)id.y);
}
static inline bool unmarshal_unicode(u16 unicode, Identity *out)
{
    if (!out || (unicode & 0xF000) != 0xE000) return false;
    Identity id = {
        .type = (ComponentType)((unicode >> 8) & 0x0F),
        .x = (CategoryID)((unicode >> 4) & 0x0F),
        .y = (CategoryID)(unicode & 0x0F)
    };
    if (!valid_category(id.x)) return false;
    switch (id.type) {
        case CATEGORY:
        case DIFFERENTIAL:
            if (id.y != 0) return false;
            break;
        case DIFFERENTIAL_OPERATOR:
            if (!valid_operator(id.x) || id.y != 0) return false;
            break;
        case PARTIAL_DERIVATIVE:
            if (!valid_operator(id.y)) return false;
            break;
        case INTEGRAL:
            if (!valid_operator(id.x) || !valid_operator(id.y) || id.x >= id.y) return false;
            break;
        default:
            return false;
    }
    *out = id;
    return true;
}
static inline Bytes3 marshal_utf8(Identity id)
{
    u16 U = marshal_unicode(id);
    return (Bytes3){{ (u8)(0xE0 | (U >> 12)), (u8)(0x80 | ((U >> 6) & 0x3F)), (u8)(0x80 | (U & 0x3F)) }};
}
static inline Bytes2 marshal_utf16be(Identity id) { return marshal_u16(marshal_unicode(id)); }
static inline Bytes2 marshal_utf16le(Identity id)
{
    u16 U = marshal_unicode(id);
    return (Bytes2){{ (u8)U, (u8)(U >> 8) }};
}
static inline bool unmarshal_utf8(Bytes3 bytes, Identity *out)
{
    if ((bytes.data[0] & 0xF0) != 0xE0 || (bytes.data[1] & 0xC0) != 0x80 || (bytes.data[2] & 0xC0) != 0x80)
        return false;
    u16 U = ((u16)(bytes.data[0] & 0x0F) << 12) | ((u16)(bytes.data[1] & 0x3F) << 6) | (u16)(bytes.data[2] & 0x3F);
    return unmarshal_unicode(U, out);
}
static inline bool unmarshal_utf16be(Bytes2 bytes, Identity *out) { return unmarshal_unicode(unmarshal_u16(bytes), out); }
static inline bool unmarshal_utf16le(Bytes2 bytes, Identity *out)
{
    u16 U = ((u16)bytes.data[1] << 8) | bytes.data[0];
    return unmarshal_unicode(U, out);
}
typedef struct { u16 codepoint; char glyph_name[8]; } TrueTypeGlyph;
static inline TrueTypeGlyph marshal_truetype(Identity id)
{
    static const char HEX[] = "0123456789ABCDEF";
    u16 U = marshal_unicode(id);
    TrueTypeGlyph glyph = { .codepoint = U, .glyph_name = {
        'u','n','i', HEX[(U >> 12) & 0x0F], HEX[(U >> 8) & 0x0F], HEX[(U >> 4) & 0x0F], HEX[U & 0x0F], '\0' } };
    return glyph;
}
static inline bool category(CategoryID x, Category *out)
{
    if (!out || !valid_category(x)) return false;
    *out = (Category){ .id = x, .payload = CATEGORY_BYTES[x] };
    return true;
}
static inline bool differential(Category source, Differential *out)
{
    if (!out || !valid_category(source.id)) return false;
    *out = (Differential){ .x = source.id, .payload = MATRIX[source.id] };
    return true;
}
static inline bool differential_operator(Category source, DifferentialOperator *out)
{
    if (!out || !valid_operator(source.id)) return false;
    u8 shift = (u8)(13 - 3 * source.id);
    *out = (DifferentialOperator){ .y = source.id, .mask = marshal_u16((u16)(0x07 << shift)), .shift = shift };
    return true;
}
static inline bool derive(Differential source, DifferentialOperator op, PartialDerivative *out)
{
    if (!out || !valid_category(source.x) || !valid_operator(op.y)) return false;
    u8 expected_shift = (u8)(13 - 3 * op.y);
    if (op.shift != expected_shift || unmarshal_u16(op.mask) != (u16)(0x07 << expected_shift)) return false;
    u16 value = unmarshal_u16(source.payload);
    u16 mask  = unmarshal_u16(op.mask);
    *out = (PartialDerivative){ .x = source.x, .y = op.y, .payload = {{ (u8)((value & mask) >> op.shift) }} };
    return true;
}
static inline bool compose(CategoryID x, const PartialDerivative derivatives[5], Differential *out)
{
    if (!out || !derivatives || !valid_category(x)) return false;
    u16 value = 0; u8 seen = 0;
    for (size_t i = 0; i < 5; ++i) {
        PartialDerivative J = derivatives[i];
        if (J.x != x || !valid_operator(J.y) || J.payload.data[0] > 7 || (seen & (1u << J.y))) return false;
        seen |= (u8)(1u << J.y);
        value |= (u16)(J.payload.data[0] << (13 - 3 * J.y));
    }
    *out = (Differential){ .x = x, .payload = marshal_u16(value) };
    return true;
}
static inline bool decompose_differential(Differential source, PartialDerivative out[5])
{
    if (!out || !valid_category(source.x)) return false;
    for (u8 y = 0; y < 5; ++y) {
        Category C; DifferentialOperator OP;
        if (!category((CategoryID)y, &C) || !differential_operator(C, &OP) || !derive(source, OP, &out[y])) return false;
    }
    return true;
}
static inline bool integrate(PartialDerivative forward, PartialDerivative reverse, bool flag, Integral *out)
{
    if (!out || !valid_operator(forward.x) || !valid_operator(forward.y) || forward.x != reverse.y ||
        forward.y != reverse.x || forward.x == forward.y || forward.payload.data[0] > 7 || reverse.payload.data[0] > 7)
        return false;
    if (forward.x > forward.y) { PartialDerivative temp = forward; forward = reverse; reverse = temp; }
    *out = (Integral){ .x = forward.x, .y = forward.y,
        .payload = {{ ((u8)flag << 6) | (forward.payload.data[0] << 3) | reverse.payload.data[0] }} };
    return true;
}
static inline bool decompose_integral(Integral source, PartialDerivative out[2])
{
    if (!out || !valid_operator(source.x) || !valid_operator(source.y) || source.x >= source.y ||
        (source.payload.data[0] & 0x80))
        return false;
    u8 value = source.payload.data[0];
    out[0] = (PartialDerivative){ .x = source.x, .y = source.y, .payload = {{(u8)((value >> 3) & 0x07)}} };
    out[1] = (PartialDerivative){ .x = source.y, .y = source.x, .payload = {{(u8)(value & 0x07)}} };
    return true;
}
static inline Component component_category(Category C)
{ return (Component){ .identity = {CATEGORY, C.id, 0}, .level = S0, .payload = { C.payload.data[0], C.payload.data[1] }, .payload_size = 2 }; }
static inline Component component_differential(Differential D)
{ return (Component){ .identity = {DIFFERENTIAL, D.x, 0}, .level = S1, .payload = { D.payload.data[0], D.payload.data[1] }, .payload_size = 2 }; }
static inline Component component_operator(DifferentialOperator O)
{ return (Component){ .identity = {DIFFERENTIAL_OPERATOR, O.y, 0}, .level = S1, .payload = { O.mask.data[0], O.mask.data[1] }, .payload_size = 2 }; }
static inline Component component_partial(PartialDerivative J)
{ return (Component){ .identity = {PARTIAL_DERIVATIVE, J.x, J.y}, .level = S2, .payload = {J.payload.data[0], 0}, .payload_size = 1 }; }
static inline Component component_integral(Integral I)
{ return (Component){ .identity = {INTEGRAL, I.x, I.y}, .level = S3, .payload = {I.payload.data[0], 0}, .payload_size = 1 }; }
static inline ByteBuffer marshal(Component source)
{
    ByteBuffer out = {0};
    Identity validated;
    Bytes2 identity = marshal_utf16be(source.identity);
    if (!unmarshal_utf16be(identity, &validated)) return out;
    size_t expected = (source.identity.type == PARTIAL_DERIVATIVE || source.identity.type == INTEGRAL) ? 1 : 2;
    if (source.payload_size != expected) return out;
    out.data[0] = identity.data[0]; out.data[1] = identity.data[1];
    memcpy(out.data + 2, source.payload, expected);
    out.size = 2 + expected;
    return out;
}
static inline bool unmarshal(ByteBuffer source, Component *out)
{
    if (!out || source.size < 3 || source.size > 4) return false;
    Identity id;
    if (!unmarshal_utf16be((Bytes2){{source.data[0], source.data[1]}}, &id)) return false;
    Component result = { .identity = id };
    switch (id.type) {
        case CATEGORY: result.level = S0; result.payload_size = 2; break;
        case DIFFERENTIAL: case DIFFERENTIAL_OPERATOR: result.level = S1; result.payload_size = 2; break;
        case PARTIAL_DERIVATIVE: result.level = S2; result.payload_size = 1; break;
        case INTEGRAL: result.level = S3; result.payload_size = 1; break;
        default: return false;
    }
    if (source.size != 2 + result.payload_size) return false;
    memcpy(result.payload, source.data + 2, result.payload_size);
    if (id.type == PARTIAL_DERIVATIVE && result.payload[0] > 7) return false;
    if (id.type == INTEGRAL && (result.payload[0] & 0x80)) return false;
    *out = result;
    return true;
}
#endif
