#ifndef MX_TRANSFER_H
#define MX_TRANSFER_H
#include <stddef.h>
#include <stdint.h>
typedef int (*mx_bulk_fn)(unsigned endpoint,void *data,unsigned length,unsigned timeout,void *opaque);
// Match the recovered driver's endpoint-sized writes and trailing ZLP.
static int mx_usb_write(mx_bulk_fn bulk,void *opaque,const void *data,size_t length,unsigned packet) {
    if(!packet || packet>512 || length>1048576)return -1;
    const unsigned char *p=(const unsigned char *)data;
    size_t sent=0;unsigned last=0;
    while(sent<length) {
        unsigned n=length-sent>packet?packet:(unsigned)(length-sent);
        unsigned chunk=0;
        while(chunk<n) {
            int done=bulk(0x02,(void *)(p+sent+chunk),n-chunk,1000,opaque);
            if(done<=0 || (unsigned)done>n-chunk)return -1;
            last=(unsigned)done;
            chunk+=(unsigned)done;
        }
        sent+=n;
    }
    if(length && last%packet==0 && bulk(0x02,(void *)data,0,1000,opaque)<0)return -1;
    return (int)sent;
}
#endif
