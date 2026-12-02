// FunctionalAssertKit.hpp
#pragma once
#include <utility>
#include <stdexcept>
#include <type_traits>
namespace FunctionalKit::FunctionalAssertKit {
template<typename A, typename B>
constexpr auto Join(A&& a, B&& b)
{
    return std::make_pair(
        std::forward<A>(a),
        std::forward<B>(b)
    );
}
template<typename A, typename B>
constexpr A First(const std::pair<A, B>& p)
{
    return p.first;
}
template<typename A, typename B>
constexpr B Last(const std::pair<A, B>& p)
{
    return p.second;
}
template<typename A, typename B>
constexpr auto Split(const std::pair<A, B>& p)
{
    return p;
}
constexpr bool Invert(bool value)
{
    return !value;
}
template<typename A, typename B>
constexpr void AssertEqual(const A& a, const B& b)
{
    if (!(a == b))
        throw std::logic_error("AssertEqual failed");
}
constexpr void AssertTrue(bool value)
{
    if (!value)
        throw std::logic_error("AssertTrue failed");
}
constexpr void AssertFalse(bool value)
{
    if (value)
        throw std::logic_error("AssertFalse failed");
}
template<typename A, typename B>
constexpr void AssertLaws(A a, B b)
{
    const auto p = Join(a, b);
    AssertEqual(First(p), a);
    AssertEqual(Last(p), b);
    AssertEqual(Split(p), p);
    AssertEqual(Join(First(p), Last(p)), p);
    AssertTrue(Invert(false));
    AssertFalse(Invert(true));
    AssertEqual(Invert(Invert(true)), true);
    AssertEqual(Invert(Invert(false)), false);
}
}
