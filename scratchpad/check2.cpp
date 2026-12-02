#include "system.cpp"
#include <cstdio>
int main(){
  int bad=0;
  printf("LOW=%04X HIGH=%04X msb(ALL)=%04X lsb(ALL)=%04X\n",LOW<W>,HIGH<W>,msb(ALL<W>),lsb(ALL<W>));
  printf("q: lo=%X hi=%X msb=%X | g mask=%04X lo(g)=%04X hi(g)=%04X | Pair i lo=%04X hi=%04X\n",
    lo(mask<Q,'q',W>()),hi(mask<Q,'q',W>()),msb(mask<Q,'q',W>()),mask<UInt,'g',W>(),lo(mask<UInt,'g',W>()),hi(mask<UInt,'g',W>()),
    lo(mask<Pair,'i',W>()),hi(mask<Pair,'i',W>()));
  /* chain rule: composition == direct partial on the composed mask, exhaustive */
  for(unsigned v=0;v<=0xFFFF;v++){W w=v;
    if(chain<partial<'c'>, d_msb<Q,'q',W>>(w)!=gather(w,msb(mask<UInt,'c',W>()))) bad++;
    if(chain<partial<'g'>, d_hi<Q,'q',W>>(w)!=gather(w,hi(mask<UInt,'g',W>()))) bad++;
    if(chain<d<Pair,'i',W>, d_lo<Ident,'i',W>>(w)!=gather(w,lo(mask<Pair,'i',W>()))) bad++;
    if(gather(scatter(W{},w,mask<Pair,'d',W>()),mask<Pair,'d',W>())!=(w & 0x7F)) bad++;
  }
  /* d/d(e^x) = log : log(e^n) == n inside each field */
  for(W n=0;n<3;n++){ if(d_de<Q,'q',W>(e<Q,'q',W>(n))!=n) bad++; if(d_de<UInt,'g',W>(e<UInt,'g',W>(n))!=n) bad++; }
  for(W n=0;n<8;n++) if(d_de<Ident,'i',W>(e<Ident,'i',W>(n))!=n) bad++;
  printf("e<UInt,'g'>(0..2) = %04X %04X %04X\n",e<UInt,'g',W>(0),e<UInt,'g',W>(1),e<UInt,'g',W>(2));
  printf("OA row: c:%X sign:%X mag:%X log:%X | GM row a:%X log:%X | log(0)=%X\n",
    partial<'c'>(0x1B12),sign<'c'>(0x1B12),magnitude<'c'>(0x1B12),partial_log<'c'>(0x1B12),
    partial<'a'>(0x6432),partial_log<'a'>(0x6432),partial_log<'o'>(0x1B12));
  printf("failures=%d\n",bad);
}
