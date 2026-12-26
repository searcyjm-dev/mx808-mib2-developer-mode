#include "filter_fixed.h"
static PT_MSG mask,pattern,flow;
/* Independent subset of the public ISO15765 filter contract. In particular,
 * this rejects the exact mixed-flags setup that failed on the DT30. */
static int contract(const PT_MSG *a,const PT_MSG *b,const PT_MSG *c){
    if(a->ProtocolID!=6||b->ProtocolID!=6||c->ProtocolID!=6)return 0;
    if(a->DataSize!=4||b->DataSize!=a->DataSize||c->DataSize!=a->DataSize)return 0;
    if(a->TxFlags!=b->TxFlags||a->TxFlags!=c->TxFlags)return 0;
    if(a->TxFlags&~0x40u)return 0;
    for(unsigned i=0;i<4;i++)if(a->Data[i]!=0xff)return 0;
    return 1;
}
int mainCRTStartup(void){
    mx_flow_filter(&mask,&pattern,&flow);
    if(!contract(&mask,&pattern,&flow))return 1;
    if(pattern.Data[0]||pattern.Data[1]||pattern.Data[2]!=7||pattern.Data[3]!=0xdd)return 2;
    if(flow.Data[0]||flow.Data[1]||flow.Data[2]!=7||flow.Data[3]!=0x73)return 3;
    /* Regression: v1.6 used 00/00/40, which must fail before transmission. */
    mask.TxFlags=pattern.TxFlags=0;
    if(contract(&mask,&pattern,&flow))return 4;
    mx_flow_filter(&mask,&pattern,&flow);pattern.DataSize=5;
    if(contract(&mask,&pattern,&flow))return 5;
    mx_flow_filter(&mask,&pattern,&flow);flow.ProtocolID=5;
    if(contract(&mask,&pattern,&flow))return 6;
    mx_flow_filter(&mask,&pattern,&flow);mask.Data[0]=0;
    if(contract(&mask,&pattern,&flow))return 7;
    return 0;
}
