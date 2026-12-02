#include "marshal_laws.h"
int main(void){ LawReport r=run_marshal_laws(); for(size_t i=0;i<r.n;i++) printf("%-55s %s checked=%lu violated=%lu %s\n",r.r[i].name,r.r[i].expected?"[law] ":"[know]",r.r[i].checked,r.r[i].violated,r.r[i].note); printf("failures=%lu\n",law_failures(&r)); }
