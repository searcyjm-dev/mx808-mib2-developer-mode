#ifndef MX_5F_WORKFLOW_H
#define MX_5F_WORKFLOW_H
#include "uds_fixed.h"
typedef int (*MXQuery)(void *,unsigned,unsigned char *,unsigned *);
/* Only the query's exact metadata-read NRC 31 result may be unavailable. */
enum {MX_QUERY_FAILED=0,MX_QUERY_OK=1,MX_QUERY_READ_UNAVAILABLE=2};
typedef struct {unsigned flag;unsigned char tester[6],date[3];unsigned tester_available,date_available;} MXSnapshot;
typedef int (*MXBackup)(void *,const MXSnapshot *);
typedef void (*MXReceived)(void *,unsigned,const unsigned char *,unsigned);
enum {MX_FLOW_STOP,MX_FLOW_OFF,MX_FLOW_ON,MX_FLOW_ENABLED,MX_FLOW_ALREADY,MX_FLOW_UNCERTAIN,MX_FLOW_OFF_LIMITED};
enum {MX_STAGE_QUERY,MX_STAGE_PART,MX_STAGE_SOFTWARE,MX_STAGE_VALUE,MX_STAGE_BACKUP,
      MX_STAGE_TESTER_READ,MX_STAGE_DATE_READ,MX_STAGE_TESTER_WRITE,MX_STAGE_DATE_WRITE,MX_STAGE_FLAG_WRITE,MX_STAGE_METADATA_APPROVAL};
typedef struct {int code,stage,session,default_ok,write_attempted,tester_attempted,date_attempted,flag_attempted;MXSnapshot before;} MXOutcome;
static void mx_workflow(void *ctx,MXQuery query,MXBackup backup,MXReceived received,int enable,int allow_unavailable,MXOutcome *out){
    unsigned char value[128];unsigned n=0;
    *out=(MXOutcome){0};out->stage=MX_STAGE_QUERY;
    if(query(ctx,MX_PART,value,&n)!=MX_QUERY_OK||!n||n>sizeof(value))goto done;
    if(received)received(ctx,MX_PART,value,n);
    if(!mx_identity(value,n,"5C0035684B")){out->stage=MX_STAGE_PART;goto done;}
    if(query(ctx,MX_SOFTWARE,value,&n)!=MX_QUERY_OK||!n||n>sizeof(value))goto done;
    if(received)received(ctx,MX_SOFTWARE,value,n);
    if(!mx_identity(value,n,"0368")){out->stage=MX_STAGE_SOFTWARE;goto done;}
    if(query(ctx,MX_SESSION_DEVELOPMENT,value,&n)!=MX_QUERY_OK)goto done;
    out->session=1;
    if(query(ctx,MX_DEVELOPER,value,&n)!=MX_QUERY_OK)goto done;
    if(n!=1||value[0]>1){out->stage=MX_STAGE_VALUE;goto done;}
    out->before.flag=value[0];if(received)received(ctx,MX_DEVELOPER,value,n);
    if(value[0]){out->code=enable?MX_FLOW_ALREADY:MX_FLOW_ON;goto done;}
    out->stage=MX_STAGE_TESTER_READ;
    int read=query(ctx,MX_TESTER_READ,value,&n);
    if(read==MX_QUERY_OK&&n==6){out->before.tester_available=1;for(unsigned i=0;i<6;i++)out->before.tester[i]=value[i];if(received)received(ctx,MX_TESTER_READ,value,n);}
    else if(read!=MX_QUERY_READ_UNAVAILABLE||n)goto done;
    out->stage=MX_STAGE_DATE_READ;
    read=query(ctx,MX_DATE_READ,value,&n);
    if(read==MX_QUERY_OK&&n==3){out->before.date_available=1;for(unsigned i=0;i<3;i++)out->before.date[i]=value[i];if(received)received(ctx,MX_DATE_READ,value,n);}
    else if(read!=MX_QUERY_READ_UNAVAILABLE||n)goto done;
    int limited=!out->before.tester_available||!out->before.date_available;
    if(!enable){out->code=limited?MX_FLOW_OFF_LIMITED:MX_FLOW_OFF;goto done;}
    if(limited&&!allow_unavailable){out->stage=MX_STAGE_METADATA_APPROVAL;goto done;}
    out->stage=MX_STAGE_BACKUP;
    if(!backup||!backup(ctx,&out->before))goto done;
    /* Match the observed OEM order without interleaving extra reads. */
    out->code=MX_FLOW_UNCERTAIN;out->write_attempted=out->tester_attempted=1;
    out->stage=MX_STAGE_TESTER_WRITE;if(query(ctx,MX_TESTER_WRITE,value,&n)!=MX_QUERY_OK)goto done;
    out->date_attempted=1;out->stage=MX_STAGE_DATE_WRITE;if(query(ctx,MX_DATE_WRITE,value,&n)!=MX_QUERY_OK)goto done;
    out->flag_attempted=1;out->stage=MX_STAGE_FLAG_WRITE;if(query(ctx,MX_ENABLE,value,&n)!=MX_QUERY_OK)goto done;
    if(query(ctx,MX_DEVELOPER,value,&n)!=MX_QUERY_OK||n!=1||value[0]!=1)goto done;
    if(received)received(ctx,MX_ENABLE,value,n);
    out->code=MX_FLOW_ENABLED;
done:
    if(out->session)out->default_ok=query(ctx,MX_SESSION_DEFAULT,value,&n)==MX_QUERY_OK;
}
#endif
