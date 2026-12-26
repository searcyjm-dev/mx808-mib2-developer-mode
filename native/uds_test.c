#include "uds_fixed.h"
static PT_MSG message;
static void response(const unsigned char *b,unsigned n){mx_zero(&message);mx_id(&message,MX_RX);for(unsigned i=0;i<n;i++)message.Data[4+i]=b[i];message.DataSize+=n;}
int mainCRTStartup(void){
    unsigned char out[128],nrc=0;unsigned n=0;
    for(unsigned i=0;i<65536;i++){
        int ok=mx_request(i,&message);if(ok!=(int)(i<MX_ACTION_COUNT&&i!=MX_DATE_WRITE))return 1;
        if(!ok)continue;
        if(message.Data[0]||message.Data[1]||message.Data[2]!=7||message.Data[3]!=0x73)return 2;
        if(message.Data[4]==0x2e){
            if(i==MX_ENABLE){if(message.DataSize!=8||message.Data[5]!=0x24||message.Data[6]!=0x3f||message.Data[7]!=1)return 3;}
            else if(i==MX_TESTER_WRITE){if(message.DataSize!=13||message.Data[5]!=0xf1||message.Data[6]!=0x98)return 22;for(unsigned k=7;k<13;k++)if(message.Data[k]!=255)return 23;}
            else return 24;
        }
        if(message.Data[4]==0x27||message.Data[4]==0x11||message.Data[4]==0x3d||message.Data[4]==0x34)return 4;
    }
    const unsigned char good[]={0x62,0x24,0x3f,0};response(good,4);
    if(mx_response(&message,MX_DEVELOPER,out,&n,&nrc)!=MX_GOOD||n!=1||out[0])return 5;
    message.Data[7]=2;if(mx_response(&message,MX_DEVELOPER,out,&n,&nrc)!=MX_MALFORMED)return 6;
    response(good,3);if(mx_response(&message,MX_DEVELOPER,out,&n,&nrc)!=MX_MALFORMED)return 7;
    const unsigned char negative[]={0x7f,0x2e,0x33};response(negative,3);
    if(mx_response(&message,MX_ENABLE,out,&n,&nrc)!=MX_NEGATIVE||nrc!=0x33)return 8;
    message.Data[6]=0x78;if(mx_response(&message,MX_ENABLE,out,&n,&nrc)!=MX_PENDING)return 9;
    const unsigned char ack[]={0x6e,0x24,0x3f};response(ack,3);
    if(mx_response(&message,MX_ENABLE,out,&n,&nrc)!=MX_GOOD)return 10;
    message.Data[6]=0x40;if(mx_response(&message,MX_ENABLE,out,&n,&nrc)!=MX_MALFORMED)return 11;
    response(good,4);message.ExtraDataIndex=message.DataSize+1;if(mx_response(&message,MX_DEVELOPER,out,&n,&nrc)!=MX_MALFORMED)return 12;
    response(good,4);message.DataSize=5000;if(mx_response(&message,MX_DEVELOPER,out,&n,&nrc)!=MX_MALFORMED)return 13;
    response(good,4);message.Data[3]=0xdc;if(mx_response(&message,MX_DEVELOPER,out,&n,&nrc)!=MX_IDLE)return 14;
    const unsigned char session[]={0x50,0x4f,0,0x32,1,0xf4};response(session,6);
    if(mx_response(&message,MX_SESSION_DEVELOPMENT,out,&n,&nrc)!=MX_GOOD)return 15;
    message.Data[5]=3;if(mx_response(&message,MX_SESSION_DEVELOPMENT,out,&n,&nrc)!=MX_MALFORMED)return 16;
    if(!mx_identity((const unsigned char *)"5C0 035 684 B",sizeof("5C0 035 684 B")-1,"5C0035684B"))return 17;
    if(mx_identity((const unsigned char *)"5C0035684A",10,"5C0035684B"))return 18;
    if(!mx_identity((const unsigned char *)"0368",4,"0368"))return 19;
    if(mx_identity((const unsigned char *)"0478",4,"0368"))return 20;
    const unsigned char extra[]={ '0','3','6','8',0,'9'};
    if(mx_identity(extra,sizeof(extra),"0368"))return 21;
    const unsigned char testerAck[]={0x6e,0xf1,0x98};response(testerAck,3);
    if(mx_response(&message,MX_TESTER_WRITE,out,&n,&nrc)!=MX_GOOD)return 25;
    if(mx_response(&message,MX_DATE_WRITE,out,&n,&nrc)!=MX_MALFORMED)return 26;
    message.Data[6]=0x99;if(mx_response(&message,MX_DATE_WRITE,out,&n,&nrc)!=MX_GOOD)return 27;
    const unsigned char testerRead[]={0x62,0xf1,0x98,1,2,3,4,5,6};response(testerRead,9);
    if(mx_response(&message,MX_TESTER_READ,out,&n,&nrc)!=MX_GOOD||n!=6||out[5]!=6)return 28;
    message.DataSize--;if(mx_response(&message,MX_TESTER_READ,out,&n,&nrc)!=MX_MALFORMED)return 29;
    const unsigned char dateRead[]={0x62,0xf1,0x99,0x24,1,1};response(dateRead,6);
    if(mx_response(&message,MX_DATE_READ,out,&n,&nrc)!=MX_GOOD||n!=3||out[0]!=0x24)return 30;
    message.DataSize++;if(mx_response(&message,MX_DATE_READ,out,&n,&nrc)!=MX_MALFORMED)return 31;
    return 0;
}
