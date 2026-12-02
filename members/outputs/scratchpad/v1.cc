#include <cstdint>
#include <vector>
#include <stdexcept>
#include <cstdio>
template<typename T> using Stack = std::vector<T>;
template<typename T> T derivative(Stack<T>& s){ if(s.size()<2) throw std::underflow_error("x"); T c=s.back(); s.pop_back(); T p=s.back(); return (T)(c-p);}
int main(){ Stack<uint8_t> tt={3,2,1,0}; // E3 -> E2 -> E1 -> E0 read as layers
 Stack<uint8_t> up={0,1,2,3};
 printf("down: %d  up: %d\n", derivative(tt), derivative(up)); }
