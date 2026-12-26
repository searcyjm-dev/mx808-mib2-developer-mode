#include "transfer.h"
static unsigned calls,zlps,total,previous,partial_mode,failure_mode;
static unsigned char bytes[2048];
static int fake(unsigned ep,void *data,unsigned n,unsigned timeout,void *opaque){
    (void)opaque;
    if(ep!=2||timeout!=1000||n>64)return -1;
    calls++;
    if(failure_mode==1)return -1;
    if(failure_mode==2)return 0;
    if(failure_mode==3)return (int)n+1;
    if(!n){zlps++;return 0;}
    if((unsigned char *)data!=bytes+total)return -1;
    if(partial_mode && calls==1){previous=n;total+=n/2;return (int)(n/2);}
    if(partial_mode && calls==2 && n!=previous/2)return -1;
    total+=n;return (int)n;
}
int mainCRTStartup(void){
    unsigned lengths[]={0,1,63,64,65,127,128,129,512,1000};
    for(unsigned i=0;i<sizeof(lengths)/sizeof(lengths[0]);i++){
        calls=zlps=total=0;unsigned n=lengths[i];
        if(mx_usb_write(fake,0,bytes,n,64)!=(int)n)return 1;
        if(total!=n || zlps!=(unsigned)(n>0&&n%64==0))return 2;
        if(calls!=(n+63)/64+zlps)return 3;
    }
    calls=zlps=total=0;partial_mode=1;
    if(mx_usb_write(fake,0,bytes,128,64)!=128||total!=128||zlps!=1||calls!=4)return 4;
    calls=zlps=total=0;
    if(mx_usb_write(fake,0,bytes,64,64)!=64||total!=64||zlps||calls!=2)return 7;
    partial_mode=0;
    for(failure_mode=1;failure_mode<=3;failure_mode++){
        calls=zlps=total=0;if(mx_usb_write(fake,0,bytes,64,64)!=-1)return 5;
    }
    if(mx_usb_write(fake,0,bytes,8,0)!=-1||mx_usb_write(fake,0,bytes,8,513)!=-1)return 6;
    return 0;
}
