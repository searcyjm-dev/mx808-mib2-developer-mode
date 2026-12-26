#define _GNU_SOURCE
#include <stdlib.h>
#include <sys/stat.h>
#include <stdint.h>
#include <stdio.h>
#include <stdarg.h>
#include <string.h>
#include <unistd.h>
#include <fcntl.h>
#include <errno.h>
#include <time.h>
#include <dlfcn.h>
#include "helper_adapter.h"
#include "uds_fixed.h"
#include "filter_fixed.h"
#include "workflow.h"

typedef int32_t (*PT_OPEN)(void *,uint32_t *);
typedef int32_t (*PT_CLOSE)(uint32_t);
typedef int32_t (*PT_VERSION)(uint32_t,char *,char *,char *);
typedef int32_t (*PT_CONNECT)(uint32_t,uint32_t,uint32_t,uint32_t,uint32_t *);
typedef int32_t (*PT_DISCONNECT)(uint32_t);
typedef int32_t (*PT_MSGS)(uint32_t,PT_MSG *,uint32_t *,uint32_t);
typedef int32_t (*PT_FILTER)(uint32_t,uint32_t,PT_MSG *,PT_MSG *,PT_MSG *,uint32_t *);
typedef int32_t (*PT_STOP)(uint32_t,uint32_t);
typedef int32_t (*PT_LASTERROR)(char *);
typedef struct {PT_OPEN open;PT_CLOSE close;PT_VERSION version;PT_CONNECT connect;PT_DISCONNECT disconnect;PT_MSGS read,write;PT_FILTER filter;PT_STOP stop;PT_LASTERROR last_error;unsigned char date[3];int date_valid;} API;
typedef struct {char text[14500];size_t used;} Report;
static void add(Report *r,const char *fmt,...){
    if(r->used>=sizeof(r->text)-1)return;
    va_list ap;va_start(ap,fmt);int n=vsnprintf(r->text+r->used,sizeof(r->text)-r->used,fmt,ap);va_end(ap);
    if(n>0){size_t left=sizeof(r->text)-r->used;r->used+=(size_t)n>=left?left-1:(size_t)n;}
}
static int64_t now_ms(void){struct timespec t;if(clock_gettime(CLOCK_MONOTONIC,&t))return 0;return (int64_t)t.tv_sec*1000+t.tv_nsec/1000000;}
static void error(API *a,Report *r,const char *step,int32_t code){
    add(r,"%s returned %d (0x%02X)%s.\n",step,(int)code,(unsigned)code,code==10?" ERR_INVALID_MSG":"");
    if(a->last_error){
        char detail[256]={0};int32_t rc=a->last_error(detail);detail[sizeof(detail)-1]=0;
        for(unsigned i=0;i<sizeof(detail)&&detail[i];i++)if((unsigned char)detail[i]<32||(unsigned char)detail[i]>126)detail[i]='?';
        if(!rc&&detail[0])add(r,"Autel error detail: %.240s\n",detail);
        else add(r,"Autel error detail unavailable (return %d).\n",(int)rc);
    }
}
static void ascii(char *out,size_t cap,const unsigned char *data,unsigned n){
    size_t j=0;for(unsigned i=0;i<n&&j+1<cap;i++){unsigned c=data[i];if(c==0||c==255)break;out[j++]=c>=32&&c<127?(char)c:'?';}
    while(j&&out[j-1]==' ')j--;out[j]=0;
}
static int query(API *a,uint32_t channel,unsigned action,unsigned char *value,unsigned *length,Report *r){
    PT_MSG request;int valid=action==MX_DATE_WRITE?(a->date_valid&&mx_date_request(a->date,&request)):mx_request(action,&request);
    if(!valid){add(r,"Fixed request or selected date validation failed.\n");return 0;}
    uint32_t count=1;int32_t rc=a->write(channel,&request,&count,1000);
    if(rc){error(a,r,"Diagnostic send",rc);return 0;}
    if(count!=1){add(r,"Diagnostic send returned an unexpected message count %u. No request replayed.\n",count);return 0;}
    add(r,"Fixed request accepted: service %02X, selector %02X %02X; TX 773.\n",mx_payload[action][0],mx_payload[action][1],mx_lengths[action]>2?mx_payload[action][2]:0);
    /* Requests, including the single adaptation write, are never replayed. */
    int64_t start=now_ms();if(!start)return 0;
    unsigned char nrc=0;unsigned read_calls=0,received=0,partial=0,empty=0,trace_rows=0;
    for(unsigned attempts=0;attempts<80&&now_ms()-start<8000;attempts++){
        PT_MSG incoming[1];count=1;memset(incoming,0,sizeof(incoming));
        rc=a->read(channel,incoming,&count,200);
        read_calls++;
        if(count>1){add(r,"Driver message count %u exceeds the requested one. Stopped.\n",count);return 0;}
        /* J2534 7.2.5: ERR_TIMEOUT may still return valid messages. The old
         * four-message loop discarded these. Never drop its valid count. */
        if(rc&&rc!=9&&rc!=16){error(a,r,"Diagnostic receive",rc);return 0;}
        if(rc==16&&count){add(r,"Driver reported an empty buffer with a nonzero count. Stopped.\n");return 0;}
        if(rc==9&&count)partial++;
        if(!count)empty++;
        received+=count;
        if(trace_rows<12&&(count||read_calls<=2)){
            add(r,"ReadMsgs call %u: return %d, count %u, elapsed %lld ms.\n",read_calls,(int)rc,count,(long long)(now_ms()-start));
        }
        for(unsigned i=0;i<count;i++){
            if(trace_rows++<12){
                PT_MSG *m=&incoming[i];add(r,"RX Protocol %u, status %08X, size %u, extra %u, data:",m->ProtocolID,m->RxStatus,m->DataSize,m->ExtraDataIndex);
                unsigned shown=m->DataSize<24?m->DataSize:24;
                for(unsigned j=0;j<shown;j++)add(r," %02X",m->Data[j]);
                add(r,"%s\n",m->DataSize>shown?" ...":"");
            }
            int state=mx_response(&incoming[i],action,value,length,&nrc);
            if(state==MX_GOOD)return 1;
            if(state==MX_PENDING)continue;
            if(state==MX_MALFORMED){add(r,"A matching response has an unexpected format. Stopped.\n");return 0;}
            if(state==MX_NEGATIVE){
                add(r,"5F rejected service %02X with NRC %02X.\n",mx_payload[action][0],nrc);
                if(nrc==0x31&&(action==MX_TESTER_READ||action==MX_DATE_READ)){
                    *length=0;add(r,"The %s prior value is unavailable in this session (explicit read NRC 31). It will be recorded as null, never fabricated.\n",action==MX_TESTER_READ?"F198 tester":"F199 date");return MX_QUERY_READ_UNAVAILABLE;
                }
                if(nrc==0x33||nrc==0x35||nrc==0x36||nrc==0x37)add(r,"An accepted diagnostic security method is required. This app does not request seeds, calculate keys, or retry access.\n");
                return 0;
            }
        }
        if(!count)usleep(10000);
    }
    add(r,"No matching 5F response: reads %u, returned messages %u, nonempty timeout batches %u, empty reads %u, elapsed %lld ms.\n",read_calls,received,partial,empty,(long long)(now_ms()-start));return 0;
}
static int write_new_verified(const char *path,const char *data,size_t size){
    int fd=open(path,O_WRONLY|O_CREAT|O_EXCL|O_NOFOLLOW,0600);if(fd<0)return 0;
    int ok=1;size_t done=0;
    while(done<size){ssize_t n=write(fd,data+done,size-done);if(n<0&&errno==EINTR)continue;if(n<=0){ok=0;break;}done+=(size_t)n;}
    if(ok&&fsync(fd))ok=0;if(close(fd))ok=0;if(!ok)return 0;
    fd=open(path,O_RDONLY|O_NOFOLLOW);if(fd<0)return 0;
    struct stat st;if(fstat(fd,&st)||st.st_size!=(off_t)size)ok=0;
    char verify[1200];done=0;if(size>sizeof(verify))ok=0;
    while(ok&&done<size){ssize_t n=read(fd,verify+done,size-done);if(n<0&&errno==EINTR)continue;if(n<=0){ok=0;break;}done+=(size_t)n;}
    if(close(fd))ok=0;return ok&&done==size&&!memcmp(verify,data,size);
}
static void hex_value(char *out,const unsigned char *bytes,unsigned n){static const char hex[]="0123456789ABCDEF";for(unsigned i=0;i<n;i++){out[i*2]=hex[bytes[i]>>4];out[i*2+1]=hex[bytes[i]&15];}out[n*2]=0;}
typedef struct {API *api;uint32_t channel;Report *report;const char *backup,*mirror,*date_text;int allow_unavailable;} FlowContext;
static int save_backup(FlowContext *ctx,const MXSnapshot *previous){
    if(!ctx->backup||!ctx->mirror||strlen(ctx->backup)>1000||strlen(ctx->mirror)>1000||!strcmp(ctx->backup,ctx->mirror)||!ctx->date_text||!ctx->api->date_valid){add(ctx->report,"Both backup paths and a valid date are required. No vehicle write sent.\n");return 0;}
    if((!previous->tester_available||!previous->date_available)&&!ctx->allow_unavailable){add(ctx->report,"Unavailable tester/date history was not explicitly accepted. No write sent.\n");return 0;}
    char tester[13],date[7],requested[7];hex_value(tester,previous->tester,6);hex_value(date,previous->date,3);hex_value(requested,ctx->api->date,3);
    char tester_json[15],date_json[9];snprintf(tester_json,sizeof(tester_json),"\"%s\"",tester);snprintf(date_json,sizeof(date_json),"\"%s\"",date);
    char json[1200];int size=snprintf(json,sizeof(json),"{\"schema\":3,\"vehicle\":\"2017 VW Jetta\",\"part\":\"5C0035684B\",\"software\":\"0368\",\"did\":\"243F\",\"previous\":%u,\"requested\":1,\"testerDid\":\"F198\",\"previousTester\":%s,\"testerReadNrc\":%s,\"requestedTester\":\"FFFFFFFFFFFF\",\"dateDid\":\"F199\",\"previousDate\":%s,\"dateReadNrc\":%s,\"requestedDate\":\"%s\",\"diagnosticDate\":\"%s\",\"unavailableHistoryAccepted\":%s,\"unixTime\":%lld}\n",previous->flag,previous->tester_available?tester_json:"null",previous->tester_available?"null":"\"31\"",previous->date_available?date_json:"null",previous->date_available?"null":"\"31\"",requested,ctx->date_text,ctx->allow_unavailable?"true":"false",(long long)time(NULL));
    if(size<=0||(size_t)size>=sizeof(json)||!write_new_verified(ctx->backup,json,(size_t)size)||!write_new_verified(ctx->mirror,json,(size_t)size)){add(ctx->report,"Backup creation or read-back verification failed (errno %d). No vehicle write sent. Existing files retained.\n",errno);return 0;}
    const char *name=strrchr(ctx->backup,'/');add(ctx->report,"Previous flag and available metadata saved and verified privately: %s\nPersistent Download-folder backup: %s\n",name?name+1:ctx->backup,ctx->mirror);
    if(!previous->tester_available||!previous->date_available)add(ctx->report,"Explicitly accepted limitation: unreadable prior tester/date values are null and cannot be restored from this backup.\n");return 1;
}
static int flow_query(void *opaque,unsigned action,unsigned char *data,unsigned *length){
    FlowContext *ctx=(FlowContext *)opaque;return query(ctx->api,ctx->channel,action,data,length,ctx->report);
}
static int flow_backup(void *opaque,const MXSnapshot *previous){return save_backup((FlowContext *)opaque,previous);}
static void flow_received(void *opaque,unsigned action,const unsigned char *data,unsigned n){
    FlowContext *ctx=(FlowContext *)opaque;char text[160];ascii(text,sizeof(text),data,n);
    if(action==MX_PART)add(ctx->report,"Software part number: %s\n",text);
    if(action==MX_SOFTWARE)add(ctx->report,"Software version: %s\n",text);
    if(action==MX_DEVELOPER)add(ctx->report,"Developer Mode: %s (243F=%02X).\n",data[0]?"enabled":"disabled",data[0]);
    if(action==MX_ENABLE)add(ctx->report,"Read-back confirmed 243F=01.\n");
    if(action==MX_TESTER_READ||action==MX_DATE_READ){char hex[13];hex_value(hex,data,n);add(ctx->report,"Existing %s record: %s\n",action==MX_TESTER_READ?"F198 tester":"F199 date",hex);}
}
int main(int argc,char **argv){
    alarm(75);setvbuf(stdout,NULL,_IONBF,0);
    Report r={{0},0};const char *status="STOPPED",*p=NULL,*s=NULL,*b=NULL,*path=NULL,*mirror=NULL;
    if(argc!=10){puts("MX808_RESULT\nSTOPPED\nInvalid helper arguments.");return 2;}
    char *end=NULL;long parsed=strtol(argv[1],&end,10);
    if(!end||*end||parsed<0||parsed>4){puts("MX808_RESULT\nSTOPPED\nInvalid fixed action.");return 2;}
    int mode=(int)parsed;parsed=strtol(argv[2],&end,10);
    if(!end||*end||parsed < -1||parsed>65535){puts("MX808_RESULT\nSTOPPED\nInvalid USB descriptor.");return 2;}
    int usb_fd=(int)parsed;
    p=argv[3];s=argv[4];b=argv[5];path=argv[6][0]?argv[6]:NULL;
    mirror=argv[9][0]?argv[9]:NULL;
    API a={0};void *h=NULL;uint32_t device=0,channel=0,filter=0;
    int opened=0,connected=0,filtered=0;
    char detail[1200],stats[600],text[160];
    if(mode>=3){a.date_valid=mx_date_parse(argv[8],a.date);if(!a.date_valid||!path||!mirror){add(&r,"Valid selected date and two backup destinations are required.\n");goto done;}add(&r,"Selected diagnostic date: %s (BCD %02X %02X %02X).\n",argv[8],a.date[0],a.date[1],a.date[2]);}
    if(!mx_helper_init(argv[7],detail,sizeof(detail))){add(&r,"%s\n",detail);goto done;}
    add(&r,"%s\n",detail);
    if(!dlopen(s,RTLD_NOW|RTLD_GLOBAL)||!dlopen(b,RTLD_NOW|RTLD_GLOBAL)){
        const char *e=dlerror();add(&r,"Dependency load failed: %.300s\n",e?e:"unknown");goto done;
    }
    h=dlopen(p,RTLD_NOW|RTLD_LOCAL);
    if(!h){const char *e=dlerror();add(&r,"Pass-through load failed: %.300s\n",e?e:"unknown");goto done;}
#define RESOLVE(field,name) do{*(void **)(&a.field)=dlsym(h,name);if(!a.field){add(&r,"Missing device API %s.\n",name);goto done;}}while(0)
    RESOLVE(open,"PassThruOpen");RESOLVE(close,"PassThruClose");RESOLVE(version,"PassThruReadVersion");
    *(void **)(&a.last_error)=dlsym(h,"PassThruGetLastError");
    if(mode==0){status="BRIDGE_READY";add(&r,"Three original device APIs resolved. No USB claimed and no pass-through API called.\n");goto done;}
    if(usb_fd<0){add(&r,"Authorized USB connection is unavailable.\n");goto done;}
    if(mode>=2){
        RESOLVE(connect,"PassThruConnect");RESOLVE(disconnect,"PassThruDisconnect");
        RESOLVE(filter,"PassThruStartMsgFilter");RESOLVE(stop,"PassThruStopMsgFilter");
        RESOLVE(read,"PassThruReadMsgs");RESOLVE(write,"PassThruWriteMsgs");
    }
    if(!mx_helper_wire(usb_fd,path,mirror,detail,sizeof(detail))){add(&r,"%s\n",detail);goto done;}
    add(&r,"%s\n",detail);
    int32_t rc=a.open(NULL,&device);
    if(rc){error(&a,&r,"PassThruOpen",rc);goto done;}opened=1;
    add(&r,"DT30 opened through authorized USB.\n");
    char fw[256]={0},dll[256]={0},spec[256]={0};rc=a.version(device,fw,dll,spec);
    if(!rc){
        ascii(text,sizeof(text),(unsigned char *)fw,255);add(&r,"DT30 firmware: %s\n",text);
        ascii(text,sizeof(text),(unsigned char *)dll,255);add(&r,"Library version: %s\n",text);
        ascii(text,sizeof(text),(unsigned char *)spec,255);add(&r,"Pass-through API: %s\n",text);
    }else{error(&a,&r,"PassThruReadVersion",rc);goto done;}
    if(mode==1){status="DT30_READY";add(&r,"No vehicle channel was opened.\n");goto done;}
    rc=a.connect(device,MX_PROTOCOL,0,500000,&channel);
    if(rc){error(&a,&r,"PassThruConnect",rc);goto done;}connected=1;
    add(&r,"PassThruConnect succeeded: ISO15765, 500 kbit/s.\n");
    PT_MSG mask,pattern,flow;mx_flow_filter(&mask,&pattern,&flow);
    add(&r,"Flow-control filter: mask FFFFFFFF, RX 000007DD, TX 00000773; ProtocolID 6, DataSize 4 and TxFlags 00000040 on all three messages.\n");
    rc=a.filter(channel,3,&mask,&pattern,&flow,&filter);
    if(rc){error(&a,&r,"PassThruStartMsgFilter",rc);add(&r,"No 5F diagnostic requests were sent.\n");goto done;}filtered=1;
    add(&r,"5F route: ISO15765 / 500 kbit/s; TX 773, RX 7DD.\n");
    FlowContext ctx={&a,channel,&r,path,mirror,argv[8],mode==4};MXOutcome outcome;
    mx_workflow(&ctx,flow_query,flow_backup,flow_received,mode>=3,mode==4,&outcome);
    if(outcome.stage==MX_STAGE_PART)add(&r,"Part number differs from the authorized target. No session or adaptation changed.\n");
    if(outcome.stage==MX_STAGE_SOFTWARE)add(&r,"Software differs from verified US 0368T. No session or adaptation changed.\n");
    if(outcome.stage==MX_STAGE_VALUE)add(&r,"Developer Mode value has an unexpected format. No adaptation written.\n");
    if(outcome.code==MX_FLOW_STOP&&(outcome.stage==MX_STAGE_TESTER_READ||outcome.stage==MX_STAGE_DATE_READ))add(&r,"Tester/date records could not be read in the expected format. No preparation or flag write was sent; enabling remains locked.\n");
    if(outcome.stage==MX_STAGE_METADATA_APPROVAL)add(&r,"Prior tester/date history is unavailable. No write sent. Read again and explicitly accept that backup limitation before the fixed preparation sequence.\n");
    if(outcome.code==MX_FLOW_OFF_LIMITED){status="5F_READY_OFF_LIMITED";add(&r,"Developer Mode is off. Some prior tester/date values could not be read (NRC 31). No vehicle setting written. Enabling requires the separate unavailable-history confirmation.\n");}
    if(outcome.code==MX_FLOW_OFF||outcome.code==MX_FLOW_ON){status=outcome.code==MX_FLOW_ON?"5F_READY_ON":"5F_READY_OFF";add(&r,"No persistent vehicle setting was written.\n");}
    if(outcome.code==MX_FLOW_ENABLED){status="ENABLE_OK";add(&r,"Hold the radio's power knob to restart it manually, then hold MENU to check the test menu.\n");}
    if(outcome.code==MX_FLOW_ALREADY){status="ENABLE_OK";add(&r,"Already enabled. No adaptation written.\n");}
    if(outcome.code==MX_FLOW_UNCERTAIN){
        if(outcome.flag_attempted)add(&r,"A Developer Mode write was attempted; final state is unconfirmed. Do not retry. Use Read 5F to check the current state.\n");
        else add(&r,"Tester/date preparation was attempted but the Developer Mode write was not sent. Do not retry automatically; review the saved report and backup.\n");
    }
    if(outcome.session){
        if(outcome.default_ok)add(&r,"Returned to the default diagnostic session.\n");
        else add(&r,"Default session could not be confirmed. End the session by disconnecting the tool.\n");
    }
done:
    if(filtered){int32_t rc=a.stop(channel,filter);if(rc)error(&a,&r,"Filter cleanup",rc);}
    if(connected){int32_t rc=a.disconnect(channel);if(rc)error(&a,&r,"Channel cleanup",rc);}
    if(opened){int32_t rc=a.close(device);if(rc)error(&a,&r,"Device cleanup",rc);}
    mx_stats(stats,sizeof(stats));add(&r,"%s\n",stats);
    printf("\nMX808_RESULT\n%s\n%s",status,r.text);
    return 0;
}
