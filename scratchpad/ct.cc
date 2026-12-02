#include "/home/user/functional/Differential.hpp"
using namespace differential;
constexpr bool ok(){ AssertLaws(hi,lo); AssertLaws(lo,lo); FunctionalKit::FunctionalAssertKit::AssertLaws(10,20); return true; }
static_assert(ok());
int main(){}
