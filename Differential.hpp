// Differential.hpp
#pragma once
#include "FunctionalAssertKit.hpp"
#include <memory>
#include <vector>
#include <utility>
#include <optional>
#include <stdexcept>
#include <tuple>
namespace differential {
using namespace FunctionalKit::FunctionalAssertKit;
enum class Bit {
    Low,
    High
};
inline constexpr Bit hi = Bit::High;
inline constexpr Bit lo = Bit::Low;
constexpr Bit Invert(Bit value)
{
    return value == hi ? lo : hi;
}
constexpr Bit invert(Bit value)
{
    return Invert(value);
}
struct Pair {
    Bit hi;
    Bit lo;
    bool operator==(const Pair&) const = default;
};
constexpr Bit First(const Pair& p)
{
    return p.hi;
}
constexpr Bit Last(const Pair& p)
{
    return p.lo;
}
constexpr Pair Split(const Pair& p)
{
    return p;
}
constexpr Pair Join(Bit hi, Bit lo)
{
    return {hi, lo};
}
constexpr void AssertLaws(Bit a, Bit b)
{
    const auto p = Join(a, b);
    AssertEqual(First(p), a);
    AssertEqual(Last(p), b);
    AssertEqual(Split(p), p);
    AssertEqual(Join(First(p), Last(p)), p);
    AssertEqual(Invert(hi), lo);
    AssertEqual(Invert(lo), hi);
    AssertEqual(Invert(Invert(a)), a);
    AssertEqual(Invert(Invert(b)), b);
}
constexpr Bit msb(const Pair& p)
{
    return First(p);
}
constexpr Bit lsb(const Pair& p)
{
    return Last(p);
}
// Remaining differential implementation.
}
