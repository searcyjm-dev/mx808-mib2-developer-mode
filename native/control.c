#include <errno.h>
#include <fcntl.h>
#include <poll.h>
#include <string.h>
#include <sys/ioctl.h>
#include <sys/select.h>
#include <unistd.h>
/* Real dynamically bound calls, using an in-memory simulated transport only. */
int mx_control(void){
    int fd=open("/dev/j25340",O_RDWR),rc=0;if(fd<0)return 1;
    if(write(fd,"TEST",4)!=4)rc=2;
    char data[4]={0};if(read(fd,data,4)!=4||memcmp(data,"PASS",4))rc=3;
    if(fcntl(fd,F_GETFL)<0||fcntl(fd,F_SETFL,O_NONBLOCK))rc=4;
    if(!(fcntl(fd,F_GETFL)&O_NONBLOCK))rc=5;
    errno=0;if(ioctl(fd,0,NULL)!=-1||errno!=ENOTTY)rc=6;
    fd_set r;FD_ZERO(&r);FD_SET(fd,&r);struct timeval t={0,0};
    if(select(fd+1,&r,NULL,NULL,&t)!=1||!FD_ISSET(fd,&r))rc=7;
    struct pollfd p={fd,POLLIN,0};if(poll(&p,1,0)!=1||!(p.revents&POLLIN))rc=8;
    if(close(fd))rc=9;
    return rc;
}
