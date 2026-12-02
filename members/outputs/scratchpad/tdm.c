#include <stdio.h>
#include "dm.h"
int main(){
 const char*N="OA\0CD\0GM\0AW\0NV\0MS";
 Identity ids[]={{CATEGORY,OA,0},{CATEGORY,CD,0},{DIFFERENTIAL,OA,0},{PARTIAL_DERIVATIVE,OA,CD},{PARTIAL_DERIVATIVE,CD,OA},{INTEGRAL,OA,CD},{DIFFERENTIAL_OPERATOR,OA,0}};
 for(int i=0;i<7;i++){Identity o;Bytes3 b=marshal_utf8(ids[i]);printf("%04X utf8 %02X%02X%02X rt=%d\n",marshal_unicode(ids[i]),b.data[0],b.data[1],b.data[2],unmarshal_utf8(b,&o));}
 /* compose/decompose roundtrip */
 int ok=1; for(int x=0;x<6;x++){Category C;Differential Dd,D2;PartialDerivative P[5];category(x,&C);differential(C,&Dd);decompose_differential(Dd,P);compose(x,P,&D2);ok&=!memcmp(Dd.payload.data,D2.payload.data,2);}
 printf("S1<->S2 roundtrip all 6: %d\n",ok);
 /* integral flag roundtrip */
 PartialDerivative f={OA,CD,{{6}}},r={CD,OA,{{6}}},o[2];Integral I;
 integrate(f,r,true,&I);printf("I(OA,CD) flag=1 payload=0x%02X decompose ok=%d -> %d,%d (flag lost)\n",I.payload.data[0],decompose_integral(I,o),o[0].payload.data[0],o[1].payload.data[0]);
 integrate(f,r,false,&I);printf("I(OA,CD) flag=0 payload=0x%02X\n",I.payload.data[0]);
 /* MS cases */
 Identity m; printf("E25x (∂MS/∂OA) valid=%d  E205 (∂OA/∂MS) valid=%d  E305 valid=%d\n",unmarshal_unicode(0xE250,&m),unmarshal_unicode(0xE205,&m),unmarshal_unicode(0xE305,&m));
 /* wire roundtrip for partial */
 Component c=component_partial(f);ByteBuffer w=marshal(c);Component c2;printf("wire partial: size=%zu %02X %02X %02X rt=%d\n",w.size,w.data[0],w.data[1],w.data[2],unmarshal(w,&c2));
 /* operator component: unmarshal level */
 Category C0;DifferentialOperator OP;category(OA,&C0);differential_operator(C0,&OP);Component co=component_operator(OP);ByteBuffer wo=marshal(co);Component co2;unmarshal(wo,&co2);
 printf("operator wire %02X%02X %02X%02X level=%d\n",wo.data[0],wo.data[1],wo.data[2],wo.data[3],co2.level);
 /* integral reconstructs I from table? check integrals list count via build_stacks? */
}
