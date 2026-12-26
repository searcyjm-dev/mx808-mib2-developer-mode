#define _GNU_SOURCE
#include <stdint.h>
#include <stddef.h>
#include <stdio.h>
#include <string.h>
#include <stdlib.h>
#include <unistd.h>
#include <fcntl.h>
#include <errno.h>
#include <stdarg.h>
#include <poll.h>
#include <sys/select.h>
#include <sys/mman.h>
#include <sys/ioctl.h>
#include <linux/usbdevice_fs.h>
#include <time.h>
#include <pthread.h>
#include <dlfcn.h>
#include <elf.h>
#include "helper_adapter.h"
#include "transfer.h"


static int (*real_open)(const char *,int,...);
static ssize_t (*real_read)(int,void *,size_t);
static ssize_t (*real_write)(int,const void *,size_t);
static int (*real_close)(int);
static int (*real_ioctl)(int,int,...);
static int (*real_fcntl)(int,int,...);
static int (*real_select)(int,fd_set *,fd_set *,fd_set *,struct timeval *);
static int (*real_poll)(struct pollfd *,nfds_t,int);
static int simulation;static unsigned seen,denied_device,denied_write;
static const char *allowed_backup,*allowed_mirror;

static int wire_fd=-1,virtual_fd=-1,peer_fd=-1,virtual_flags;
static unsigned tx_bytes,rx_bytes,tx_count,rx_count,zlp_count,errors,open_calls;
static long long deadline;
static pthread_mutex_t tx_lock=PTHREAD_MUTEX_INITIALIZER,rx_lock=PTHREAD_MUTEX_INITIALIZER,fd_lock=PTHREAD_MUTEX_INITIALIZER;
static long long millis(void){struct timespec t;if(clock_gettime(CLOCK_MONOTONIC,&t))return 0;return (long long)t.tv_sec*1000+t.tv_nsec/1000000;}
static int is_virtual(int fd){return fd>=0 && fd==__atomic_load_n(&virtual_fd,__ATOMIC_ACQUIRE);}
static int bulk(unsigned ep,void *data,unsigned size,unsigned timeout,void *opaque){
    (void)opaque;
    if(simulation){
        if(size!=4){errno=EINVAL;return -1;}
        if(ep==0x02)return memcmp(data,"TEST",4)?-1:4;
        if(ep==0x81){memcpy(data,"PASS",4);return 4;}
        errno=EINVAL;return -1;
    }
    if(wire_fd<0 || millis()>deadline){errno=ETIMEDOUT;return -1;}
    struct usbdevfs_bulktransfer transfer={ep,size,timeout,data};
    int n=real_ioctl(wire_fd,USBDEVFS_BULK,&transfer);
    if(n<0){__sync_fetch_and_add(&errors,1);return -1;}
    if(ep==0x02){__sync_fetch_and_add(&tx_bytes,(unsigned)n);__sync_fetch_and_add(&tx_count,1);if(!size)__sync_fetch_and_add(&zlp_count,1);}
    else {__sync_fetch_and_add(&rx_bytes,(unsigned)n);__sync_fetch_and_add(&rx_count,1);}
    return n;
}
static int device_path(const char *path){
    return path && !strncmp(path,"/dev/j2534",10);
}
static int adapter_open(const char *path,int flags,...){
    if(!device_path(path)){
        mode_t mode=0;if(flags&O_CREAT){va_list ap;va_start(ap,flags);mode=(mode_t)va_arg(ap,int);va_end(ap);}
        if(path&&!strncmp(path,"/dev/",5)){denied_device++;errno=ENODEV;return -1;}
        if((flags&O_ACCMODE)!=O_RDONLY||(flags&(O_CREAT|O_TRUNC|O_APPEND))) {
            if(!path||((!allowed_backup||strcmp(path,allowed_backup))&&(!allowed_mirror||strcmp(path,allowed_mirror)))){denied_write++;errno=EROFS;return -1;}
        }
        if(!real_open){errno=ENOSYS;return -1;}
        return real_open(path,flags,mode);
    }
    if(strcmp(path,"/dev/j25340")||(!simulation&&wire_fd<0)){denied_device++;errno=ENODEV;return -1;}
    pthread_mutex_lock(&fd_lock);
    if(virtual_fd>=0){pthread_mutex_unlock(&fd_lock);errno=EBUSY;return -1;}
    int p[2];if(pipe(p)){pthread_mutex_unlock(&fd_lock);return -1;}
    if(p[0]>=FD_SETSIZE){real_close(p[0]);real_close(p[1]);pthread_mutex_unlock(&fd_lock);errno=EMFILE;return -1;}
    real_fcntl(p[0],F_SETFD,FD_CLOEXEC);real_fcntl(p[1],F_SETFD,FD_CLOEXEC);
    peer_fd=p[1];virtual_flags=flags;__atomic_store_n(&virtual_fd,p[0],__ATOMIC_RELEASE);
    __sync_fetch_and_add(&open_calls,1);pthread_mutex_unlock(&fd_lock);return p[0];
}
static int adapter_close(int fd){
    if(!is_virtual(fd))return real_close(fd);
    pthread_mutex_lock(&fd_lock);
    if(is_virtual(fd)){__atomic_store_n(&virtual_fd,-1,__ATOMIC_RELEASE);real_close(fd);if(peer_fd>=0)real_close(peer_fd);peer_fd=-1;}
    pthread_mutex_unlock(&fd_lock);return 0;
}
static ssize_t adapter_read(int fd,void *data,size_t n){
    if(!is_virtual(fd))return real_read(fd,data,n);
    if(!n)return 0;
    if(!data){errno=EFAULT;return -1;}
    pthread_mutex_lock(&rx_lock);
    int result;
    do{
        result=bulk(0x81,data,n>64?64:(unsigned)n,500,NULL);
        if(result>=0)break;
        if(errno!=ETIMEDOUT)break;
        if(virtual_flags&O_NONBLOCK){errno=EAGAIN;break;}
    }while(is_virtual(fd) && millis()<deadline);
    pthread_mutex_unlock(&rx_lock);return result;
}
static ssize_t adapter_write(int fd,const void *data,size_t n){
    if(!is_virtual(fd))return real_write(fd,data,n);
    if(n && !data){errno=EFAULT;return -1;}
    pthread_mutex_lock(&tx_lock);int result=mx_usb_write(bulk,NULL,data,n,64);pthread_mutex_unlock(&tx_lock);
    if(result<0 && !errno)errno=EIO;
    return result;
}
static int adapter_ioctl(int fd,unsigned long request,...){
    if(is_virtual(fd)){errno=ENOTTY;return -1;}
    va_list ap;va_start(ap,request);void *arg=va_arg(ap,void *);va_end(ap);return real_ioctl(fd,request,arg);
}
static int fcntl_needs_argument(int cmd){
    return cmd!=F_GETFD && cmd!=F_GETFL && cmd!=F_GETOWN;
}
static int adapter_fcntl(int fd,int cmd,...){
    long arg=0;if(fcntl_needs_argument(cmd)){va_list ap;va_start(ap,cmd);arg=va_arg(ap,long);va_end(ap);}
    if(!is_virtual(fd))return real_fcntl(fd,cmd,arg);
    switch(cmd){
        case F_GETFL:return virtual_flags;
        case F_SETFL:virtual_flags=(virtual_flags&~O_NONBLOCK)|((int)arg&O_NONBLOCK);return 0;
        case F_GETFD:return real_fcntl(fd,cmd);
        case F_SETFD:return real_fcntl(fd,cmd,arg);
        default:errno=EOPNOTSUPP;return -1;
    }
}
static int adapter_select(int n,fd_set *reads,fd_set *writes,fd_set *excepts,struct timeval *timeout){
    int fd=__atomic_load_n(&virtual_fd,__ATOMIC_ACQUIRE);
    if(fd<0 || fd>=n)return real_select(n,reads,writes,excepts,timeout);
    int r=reads&&FD_ISSET(fd,reads),w=writes&&FD_ISSET(fd,writes),e=excepts&&FD_ISSET(fd,excepts);
    if(!r&&!w&&!e)return real_select(n,reads,writes,excepts,timeout);
    if(r)FD_CLR(fd,reads);if(w)FD_CLR(fd,writes);if(e)FD_CLR(fd,excepts);
    struct timeval zero={0,0};int result=real_select(n,reads,writes,excepts,(r||w)?&zero:timeout);
    if(result<0)return result;
    if(r)FD_SET(fd,reads);if(w)FD_SET(fd,writes);
    return result+r+w;
}
static int adapter_poll(struct pollfd *fds,nfds_t count,int timeout){
    int found=0;
    for(nfds_t i=0;i<count;i++)if(is_virtual(fds[i].fd)){found=1;break;}
    int result=real_poll(fds,count,found?0:timeout);if(result<0)return result;
    int ready=0;
    for(nfds_t i=0;i<count;i++){
        if(is_virtual(fds[i].fd))fds[i].revents=fds[i].events&(POLLIN|POLLOUT|POLLRDNORM|POLLWRNORM);
        if(fds[i].revents)ready++;
    }
    return ready;
}


/* Main-executable exports are selected by Android's normal symbol lookup.
 * Calls for other descriptors go straight to the original libc handle. */
int open(const char *path,int flags,...) {
    __sync_fetch_and_or(&seen,1);mode_t mode=0;if(flags&O_CREAT){va_list ap;va_start(ap,flags);mode=(mode_t)va_arg(ap,int);va_end(ap);}
    return adapter_open(path,flags,mode);
}
ssize_t read(int fd,void *p,size_t n){__sync_fetch_and_or(&seen,2);return real_read?adapter_read(fd,p,n):(errno=ENOSYS,-1);}
ssize_t write(int fd,const void *p,size_t n){__sync_fetch_and_or(&seen,4);return real_write?adapter_write(fd,p,n):(errno=ENOSYS,-1);}
int close(int fd){__sync_fetch_and_or(&seen,8);return real_close?adapter_close(fd):(errno=ENOSYS,-1);}
int ioctl(int fd,int request,...) {
    __sync_fetch_and_or(&seen,16);va_list ap;va_start(ap,request);void *arg=va_arg(ap,void *);va_end(ap);
    return real_ioctl?adapter_ioctl(fd,request,arg):(errno=ENOSYS,-1);
}
int fcntl(int fd,int cmd,...) {
    __sync_fetch_and_or(&seen,32);long arg=0;if(fcntl_needs_argument(cmd)){va_list ap;va_start(ap,cmd);arg=va_arg(ap,long);va_end(ap);}
    return real_fcntl?adapter_fcntl(fd,cmd,arg):(errno=ENOSYS,-1);
}
int select(int n,fd_set *r,fd_set *w,fd_set *e,struct timeval *t){__sync_fetch_and_or(&seen,64);return real_select?adapter_select(n,r,w,e,t):(errno=ENOSYS,-1);}
int poll(struct pollfd *p,nfds_t n,int t){__sync_fetch_and_or(&seen,128);return real_poll?adapter_poll(p,n,t):(errno=ENOSYS,-1);}

int mx_helper_init(const char *fixture,char *detail,size_t cap){
    void *libc=dlopen("/system/lib/libc.so",RTLD_NOW);
    if(!libc){snprintf(detail,cap,"Original libc unavailable.");return 0;}
#define LIBC(name) do {*(void **)(&real_##name)=dlsym(libc,#name);if(!real_##name||(void *)real_##name==(void *)(__typeof__(real_##name))name){snprintf(detail,cap,"Original libc %s unavailable.",#name);return 0;}}while(0)
    LIBC(open);LIBC(read);LIBC(write);LIBC(close);LIBC(ioctl);LIBC(fcntl);LIBC(select);LIBC(poll);
    void *h=dlopen(fixture,RTLD_NOW|RTLD_LOCAL);
    int (*check)(void)=h?(int (*)(void))dlsym(h,"mx_control"):NULL;
    if(!check){snprintf(detail,cap,"I/O control library unavailable: %.160s",dlerror());return 0;}
    seen=0;simulation=1;int rc=check();simulation=0;unsigned used=seen;
    if(rc||used!=255||virtual_fd>=0){snprintf(detail,cap,"I/O control failed: result %d, callbacks %02x.",rc,used);return 0;}
    open_calls=tx_bytes=rx_bytes=tx_count=rx_count=zlp_count=errors=0;seen=0;
    snprintf(detail,cap,"Separate helper I/O control passed: all eight callbacks, simulated read/write, and cleanup. No USB access.");
    return 1;
}
int mx_helper_wire(int fd,const char *backup,const char *mirror,char *detail,size_t cap){
    if(fd<0||virtual_fd>=0){snprintf(detail,cap,"Authorized USB descriptor unavailable.");return 0;}
    wire_fd=fd;deadline=millis()+60000;allowed_backup=backup;allowed_mirror=mirror;
    snprintf(detail,cap,"Separate helper uses the authorized Android USB descriptor. No import tables are changed.");return 1;
}
void mx_stats(char *out,size_t cap){snprintf(out,cap,"Virtual driver opens %u. USB OUT %u bytes / %u transfers; IN %u bytes / %u transfers. ZLP %u; USB errors %u. Blocked other device opens %u; blocked other file writes %u.",open_calls,tx_bytes,tx_count,rx_bytes,rx_count,zlp_count,errors,denied_device,denied_write);}
