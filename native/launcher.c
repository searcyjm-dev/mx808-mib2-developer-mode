#define _GNU_SOURCE
#include <jni.h>
#include <errno.h>
#include <fcntl.h>
#include <poll.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/prctl.h>
#include <sys/wait.h>
#include <time.h>
#include <unistd.h>

static long long millis(void){struct timespec t;if(clock_gettime(CLOCK_MONOTONIC,&t))return 0;return (long long)t.tv_sec*1000+t.tv_nsec/1000000;}
JNIEXPORT jstring JNICALL Java_local_mx808_inspector_v17_NativeBridge_run
 (JNIEnv *env,jclass cls,jint mode,jint usb,jstring pass,jstring stl,jstring bt,jstring backup,jstring helper,jstring fixture,jstring date,jstring mirror){
    (void)cls;
    const char *p=NULL,*s=NULL,*b=NULL,*save=NULL,*exe=NULL,*control=NULL,*date_text=NULL,*mirror_path=NULL;
    char response[62000]={0};const char *result="STOPPED\nHelper was not started.";
    int output[2]={-1,-1},fd=-1,status=0;pid_t child=-1;size_t used=0;
    if(mode<0||mode>4||!pass||!stl||!bt||!helper||!fixture)goto done;
#define GET(dst,src) do{dst=(*env)->GetStringUTFChars(env,src,NULL);if(!dst)goto done;}while(0)
    GET(p,pass);GET(s,stl);GET(b,bt);GET(exe,helper);GET(control,fixture);
    if(backup)GET(save,backup);
    if(date)GET(date_text,date);if(mirror)GET(mirror_path,mirror);
    if(mode&&usb<0){result="STOPPED\nAuthorized USB descriptor unavailable.";goto done;}
    if(mode){fd=fcntl(usb,F_DUPFD_CLOEXEC,64);if(fd<0){result="STOPPED\nUSB descriptor could not be duplicated.";goto done;}}
    if(pipe(output)){result="STOPPED\nHelper output pipe failed.";goto done;}
    fcntl(output[0],F_SETFD,FD_CLOEXEC);fcntl(output[1],F_SETFD,FD_CLOEXEC);
    char mode_text[16],fd_text[16];snprintf(mode_text,sizeof(mode_text),"%d",mode);snprintf(fd_text,sizeof(fd_text),"%d",fd);
    char *argv[]={(char *)exe,mode_text,fd_text,(char *)p,(char *)s,(char *)b,(char *)(save?save:""),(char *)control,(char *)(date_text?date_text:""),(char *)(mirror_path?mirror_path:""),NULL};
    char *envp[]={"PATH=/system/bin",NULL};pid_t parent=getpid();
    child=fork();
    if(child<0){result="STOPPED\nSeparate helper could not start.";goto done;}
    if(child==0){
        if(prctl(PR_SET_PDEATHSIG,SIGKILL)||getppid()!=parent)_exit(120);
        if(setpgid(0,0))_exit(121);
        if(dup2(output[1],STDOUT_FILENO)<0||dup2(output[1],STDERR_FILENO)<0)_exit(122);
        close(output[0]);close(output[1]);
        if(fd>=0&&fcntl(fd,F_SETFD,0))_exit(123);
        execve(exe,argv,envp);_exit(124);
    }
    close(output[1]);output[1]=-1;
    if(fd>=0){close(fd);fd=-1;}
    if(fcntl(output[0],F_SETFL,O_NONBLOCK)){result="STOPPED\nCannot monitor helper output.";goto stop;}
    long long start=millis();int exited=0,eof=0,timeout=0;
    while(!exited||!eof){
        if(!start||millis()-start>80000){timeout=1;break;}
        struct pollfd watch={output[0],POLLIN,0};int ready=poll(&watch,1,100);
        if(ready<0&&errno!=EINTR){timeout=1;break;}
        for(;;){
            char chunk[2048];ssize_t n=read(output[0],chunk,sizeof(chunk));
            if(n>0){size_t retain=(size_t)n;if(retain>sizeof(response)-used-1)retain=sizeof(response)-used-1;memcpy(response+used,chunk,retain);used+=retain;response[used]=0;continue;}
            if(n==0)eof=1;
            if(n<0&&errno==EINTR)continue;
            break;
        }
        if(!exited){pid_t waited=waitpid(child,&status,WNOHANG);if(waited==child)exited=1;else if(waited<0&&errno!=EINTR){timeout=1;break;}}
    }
    if(timeout){result="STOPPED\nHelper timed out and was stopped. If enabling was underway, its result is unknown. Read the current state before any retry.";goto stop;}
    child=-1;
    if(!WIFEXITED(status)||WEXITSTATUS(status)!=0){
        size_t at=used<sizeof(response)-200?used:sizeof(response)-200;
        snprintf(response+at,sizeof(response)-at,"\nHelper exited abnormally (status %d). No success is assumed.\n",status);
        result=response;goto done;
    }
    const char marker[]="MX808_RESULT\n";char *cursor=response,*last=NULL;
    while((cursor=strstr(cursor,marker))!=NULL){last=cursor+sizeof(marker)-1;cursor=last;}
    result=last?last:"STOPPED\nHelper did not return a complete result.";
    goto done;
stop:
    if(child>0){kill(-child,SIGKILL);kill(child,SIGKILL);while(waitpid(child,&status,0)<0&&errno==EINTR){}child=-1;}
done:
    if(output[0]>=0)close(output[0]);if(output[1]>=0)close(output[1]);if(fd>=0)close(fd);
#define RELEASE(dst,src) do{if(dst)(*env)->ReleaseStringUTFChars(env,src,dst);}while(0)
    RELEASE(p,pass);RELEASE(s,stl);RELEASE(b,bt);RELEASE(save,backup);RELEASE(exe,helper);RELEASE(control,fixture);
    RELEASE(date_text,date);RELEASE(mirror_path,mirror);
    return (*env)->NewStringUTF(env,result);
}
