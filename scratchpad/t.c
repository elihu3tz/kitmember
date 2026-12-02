#include <string.h>
#include <stdio.h>
#include "uni.h"
int main(){
 const char*n[]={"OA","CD","GM","AW","NV","MS"};
 for(int i=0;i<6;i++){printf("%s:",n[i]);for(int j=0;j<5;j++)printf(" %d",partial(i,j));printf("\n");}
 printf("I(OA,CD)=0x%02X\n",integral(OA,CD));
 for(unsigned k=0;k<6;k++){Glyph g=glyph(table_utf8[k].unicode);
  printf("%-12s %04X %02X%02X%02X ok8=%d ok16=%d\n",table_utf8[k].component,g.unicode,g.utf8[0],g.utf8[1],g.utf8[2],
  !memcmp(g.utf8,table_utf8[k].utf8,3), !memcmp(g.utf16be,table_utf16[k].utf16be,2)&&!memcmp(g.utf16le,table_utf16[k].utf16le,2));}
 printf("formula: %04X %04X %04X %04X %04X %04X\n",unicode_category(OA),unicode_category(CD),unicode_differential(OA),unicode_partial(OA,CD),unicode_partial(CD,OA),unicode_integral(OA,CD));
}
