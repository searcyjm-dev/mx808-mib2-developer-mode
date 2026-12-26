#ifndef MX_5F_FIXED_UDS_H
#define MX_5F_FIXED_UDS_H
#include <stdint.h>
#include <stddef.h>
#include "date_fixed.h"
typedef struct {
    uint32_t ProtocolID,RxStatus,TxFlags,Timestamp,DataSize,ExtraDataIndex;
    unsigned char Data[4128];
} PT_MSG;
_Static_assert(sizeof(PT_MSG)==4152,"J2534 04.04 message layout");
enum {MX_PART,MX_SOFTWARE,MX_HARDWARE,MX_SYSTEM,MX_DEVELOPER,
      MX_SESSION_DEVELOPMENT,MX_SESSION_DEFAULT,MX_ENABLE,
      MX_TESTER_READ,MX_DATE_READ,MX_TESTER_WRITE,MX_DATE_WRITE,MX_ACTION_COUNT};
enum {MX_IDLE=0,MX_GOOD=1,MX_NEGATIVE=2,MX_PENDING=3,MX_MALFORMED=-1};
#define MX_PROTOCOL 6u
#define MX_FRAME_PAD 0x40u
#define MX_TX 0x773u
#define MX_RX 0x7ddu
static const unsigned char mx_payload[MX_ACTION_COUNT][9]={
    {0x22,0xf1,0x87,0},{0x22,0xf1,0x89,0},{0x22,0xf1,0x91,0},{0x22,0xf1,0x97,0},
    {0x22,0x24,0x3f,0},{0x10,0x4f,0,0},{0x10,0x01,0,0},{0x2e,0x24,0x3f,0x01},
    {0x22,0xf1,0x98},{0x22,0xf1,0x99},
    {0x2e,0xf1,0x98,0xff,0xff,0xff,0xff,0xff,0xff},{0x2e,0xf1,0x99}
};
static const unsigned char mx_lengths[MX_ACTION_COUNT]={3,3,3,3,3,2,2,4,3,3,9,6};
static void mx_zero(PT_MSG *m){unsigned char *p=(unsigned char *)m;for(unsigned i=0;i<sizeof(*m);i++)p[i]=0;m->ProtocolID=MX_PROTOCOL;}
static void mx_id(PT_MSG *m,uint32_t id){m->DataSize=4;for(unsigned i=0;i<4;i++)m->Data[i]=(unsigned char)(id>>(24-8*i));}
static int mx_request(unsigned action,PT_MSG *m){
    if(action>=MX_ACTION_COUNT||action==MX_DATE_WRITE)return 0;
    mx_zero(m);mx_id(m,MX_TX);m->TxFlags=MX_FRAME_PAD;
    for(unsigned i=0;i<mx_lengths[action];i++)m->Data[4+i]=mx_payload[action][i];
    m->DataSize=4+mx_lengths[action];return 1;
}
static int mx_date_request(const unsigned char date[3],PT_MSG *m){
    if(!mx_date_bcd_valid(date))return 0;
    mx_zero(m);mx_id(m,MX_TX);m->TxFlags=MX_FRAME_PAD;
    for(unsigned i=0;i<3;i++){m->Data[4+i]=mx_payload[MX_DATE_WRITE][i];m->Data[7+i]=date[i];}
    m->DataSize=10;return 1;
}
static int mx_response(const PT_MSG *m,unsigned action,unsigned char *value,unsigned *length,unsigned char *nrc){
    if(action>=MX_ACTION_COUNT||m->ProtocolID!=MX_PROTOCOL)return MX_MALFORMED;
    if(m->RxStatus&3)return MX_IDLE; /* transmission notifications / first-frame indications */
    if(m->DataSize>sizeof(m->Data)||m->DataSize<4)return MX_MALFORMED;
    uint32_t id=0;for(unsigned i=0;i<4;i++)id=(id<<8)|m->Data[i];
    if(id!=MX_RX)return MX_IDLE;
    unsigned end=m->ExtraDataIndex?m->ExtraDataIndex:m->DataSize;
    if(end>m->DataSize||end<5)return MX_MALFORMED;
    const unsigned char *p=m->Data+4;unsigned n=end-4,sid=mx_payload[action][0];
    if(p[0]==0x7f){
        if(n!=3)return MX_MALFORMED;
        if(p[1]!=sid)return MX_IDLE;
        *nrc=p[2];return p[2]==0x78?MX_PENDING:MX_NEGATIVE;
    }
    if(p[0]!=(unsigned char)(sid+0x40))return MX_IDLE;
    if(sid==0x22){
        if(n<4)return MX_MALFORMED;
        if(p[1]!=mx_payload[action][1]||p[2]!=mx_payload[action][2])return MX_IDLE;
        if(action==MX_DEVELOPER && (n!=4||p[3]>1))return MX_MALFORMED;
        if(action==MX_TESTER_READ&&n!=9)return MX_MALFORMED;
        if(action==MX_DATE_READ&&n!=6)return MX_MALFORMED;
        if(n-3>128)return MX_MALFORMED;
        *length=n-3;for(unsigned i=0;i<*length;i++)value[i]=p[3+i];return MX_GOOD;
    }
    if(sid==0x10){
        if((n!=2&&n!=6)||p[1]!=mx_payload[action][1])return MX_MALFORMED;
        *length=0;return MX_GOOD;
    }
    if(sid==0x2e){
        if(n!=3||p[1]!=mx_payload[action][1]||p[2]!=mx_payload[action][2])return MX_MALFORMED;
        *length=0;return MX_GOOD;
    }
    return MX_MALFORMED;
}
static int mx_identity(const unsigned char *data,unsigned length,const char *expected){
    unsigned pos=0,ended=0;
    for(unsigned i=0;i<length;i++){
        unsigned c=data[i];
        if(c==0||c==255){ended=1;continue;}
        if(c==' ')continue;
        if(ended||!expected[pos])return 0;
        if(c>='a'&&c<='z')c-=32;
        if(c!=(unsigned char)expected[pos++])return 0;
    }
    return expected[pos]==0;
}
#endif
