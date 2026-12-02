// main.cc
#include "Differential.hpp"
#include <string>
using namespace differential;
using namespace FunctionalKit::FunctionalAssertKit;
int main()
{
    const auto p = Join(10, std::string{"Hello"});
    AssertEqual(First(p), 10);
    AssertEqual(Last(p), "Hello");
    AssertEqual(Split(p), p);
    AssertEqual(Join(First(p), Last(p)), p);
    AssertTrue(Invert(false));
    AssertFalse(Invert(true));
    AssertEqual(Invert(Invert(true)), true);
    AssertLaws(10, 20);
    AssertLaws(42, std::string{"Hello"});
    AssertLaws(true, false);
    AssertLaws(hi, lo);
    AssertLaws(lo, hi);
    AssertLaws(hi, hi);
    AssertLaws(lo, lo);
    return 0;
}
