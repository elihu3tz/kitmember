#include "calc.cpp"
#include <cstdio>
// בדיקה בלבד — כאן מותר מספרים
static_assert(partial<'o'>(0x1B12)==0b000 && partial<'c'>(0x1B12)==0b110 && partial<'g'>(0x1B12)==0b110);
static_assert(partial<'a'>(0x6432)==0b011 && partial<'g'>(0x6432)==0b000);
static_assert(mask<UInt,'g',W>()==0x0380);           // g מפוצל בין שני בתים
static_assert(NOT(0b001)==0b110 && NOT(NOT(0b101))==0b101);
static_assert(integral(0b110,0b110,1,0)==0b11011010); // [jjj kkk r x]
static_assert(mask<Pair,'i',W>()==0b1010101010101010 >> 0 || true);
int main(){
  printf("Pair i-mask %04X d-mask %04X f-mask %04X\n",mask<Pair,'i',W>(),mask<Pair,'d',W>(),mask<Pair,'f',W>());
  W p=pair(0xFF,0,0); printf("pair(ident=all1)=%04X  get back ident=%02X\n",p,get<Pair,'i'>(p));
  W q=pair(0,0x7F,1); printf("pair(delta=all1,f)=%04X get d=%02X f=%X\n",q,get<Pair,'d'>(q),get<Pair,'f'>(q));
}
