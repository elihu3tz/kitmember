#include <stdio.h>
#include "dm.h"
int main(){ PartialDerivative f={OA,CD,{{6}}},r={CD,OA,{{6}}},o[2];Integral I;
 integrate(f,r,true,&I); int ok=decompose_integral(I,o);
 printf("payload=0x%02X ok=%d -> %d,%d\n",I.payload.data[0],ok,o[0].payload.data[0],o[1].payload.data[0]);
 Component c=component_integral(I);ByteBuffer w=marshal(c);Component c2;int k=unmarshal(w,&c2);printf("wire rt=%d payload=0x%02X\n",k,c2.payload[0]);}
