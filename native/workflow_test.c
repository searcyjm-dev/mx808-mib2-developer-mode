#include "workflow.h"
static unsigned scenario,calls[MX_ACTION_COUNT],backups,order[32],order_count;
enum {OK,PART_BAD,SW_BAD,SESSION_FAIL,FLAG_BAD,TESTER_FAIL,TESTER_SHORT,DATE_FAIL,DATE_LONG,BACKUP_FAIL,TESTER_WRITE_FAIL,DATE_WRITE_FAIL,FLAG_WRITE_FAIL,READBACK_OFF,READBACK_FAIL,DEFAULT_FAIL,ALREADY,TESTER_UNAVAILABLE,DATE_UNAVAILABLE,BOTH_UNAVAILABLE,UNAVAILABLE_WITH_DATA};
static int fake_query(void *ctx,unsigned action,unsigned char *data,unsigned *n){
    (void)ctx;calls[action]++;order[order_count++]=action;*n=0;
    if((scenario==SESSION_FAIL&&action==MX_SESSION_DEVELOPMENT)||(scenario==TESTER_FAIL&&action==MX_TESTER_READ)||(scenario==DATE_FAIL&&action==MX_DATE_READ)||(scenario==TESTER_WRITE_FAIL&&action==MX_TESTER_WRITE)||(scenario==DATE_WRITE_FAIL&&action==MX_DATE_WRITE)||(scenario==FLAG_WRITE_FAIL&&action==MX_ENABLE)||(scenario==DEFAULT_FAIL&&action==MX_SESSION_DEFAULT)||(scenario==READBACK_FAIL&&action==MX_DEVELOPER&&calls[action]>1))return 0;
    if(action==MX_TESTER_READ&&(scenario==TESTER_UNAVAILABLE||scenario==BOTH_UNAVAILABLE||scenario==UNAVAILABLE_WITH_DATA)){if(scenario==UNAVAILABLE_WITH_DATA)*n=6;return MX_QUERY_READ_UNAVAILABLE;}
    if(action==MX_DATE_READ&&(scenario==DATE_UNAVAILABLE||scenario==BOTH_UNAVAILABLE))return MX_QUERY_READ_UNAVAILABLE;
    if(action==MX_PART){const char *p=scenario==PART_BAD?"5C0035684A":"5C0035684B";while(*p)data[(*n)++]=(unsigned char)*p++;}
    if(action==MX_SOFTWARE){const char *p=scenario==SW_BAD?"0478":"0368";while(*p)data[(*n)++]=(unsigned char)*p++;}
    if(action==MX_DEVELOPER){*n=1;data[0]=scenario==ALREADY?1:(calls[MX_ENABLE]&&scenario!=READBACK_OFF?1:0);if(scenario==FLAG_BAD)data[0]=2;}
    if(action==MX_TESTER_READ){*n=scenario==TESTER_SHORT?5:6;for(unsigned i=0;i<*n;i++)data[i]=(unsigned char)(i+1);}
    if(action==MX_DATE_READ){*n=scenario==DATE_LONG?4:3;data[0]=0x24;data[1]=1;data[2]=1;}
    return 1;
}
static int fake_backup(void *ctx,const MXSnapshot *before){
    (void)ctx;backups++;order[order_count++]=100;
    if(before->flag||calls[MX_TESTER_WRITE]||calls[MX_DATE_WRITE]||calls[MX_ENABLE])return 0;
    if(before->date_available&&(before->date[0]!=0x24||before->date[1]!=1||before->date[2]!=1))return 0;
    if(before->tester_available)for(unsigned i=0;i<6;i++)if(before->tester[i]!=i+1)return 0;
    return scenario!=BACKUP_FAIL;
}
static void reset(unsigned test){scenario=test;backups=order_count=0;for(unsigned i=0;i<MX_ACTION_COUNT;i++)calls[i]=0;}
static int no_writes(void){return !calls[MX_TESTER_WRITE]&&!calls[MX_DATE_WRITE]&&!calls[MX_ENABLE];}
int mainCRTStartup(void){
    MXOutcome out;
    reset(OK);mx_workflow(0,fake_query,fake_backup,0,0,0,&out);
    if(out.code!=MX_FLOW_OFF||!no_writes()||backups||!out.default_ok)return 1;
    reset(OK);mx_workflow(0,fake_query,fake_backup,0,1,0,&out);
    const unsigned expected[]={MX_PART,MX_SOFTWARE,MX_SESSION_DEVELOPMENT,MX_DEVELOPER,MX_TESTER_READ,MX_DATE_READ,100,MX_TESTER_WRITE,MX_DATE_WRITE,MX_ENABLE,MX_DEVELOPER,MX_SESSION_DEFAULT};
    if(out.code!=MX_FLOW_ENABLED||backups!=1||!out.default_ok||order_count!=sizeof(expected)/sizeof(*expected))return 2;
    for(unsigned i=0;i<order_count;i++)if(order[i]!=expected[i])return 3;
    for(unsigned test=PART_BAD;test<=BACKUP_FAIL;test++){
        reset(test);mx_workflow(0,fake_query,fake_backup,0,1,0,&out);
        if(out.code!=MX_FLOW_STOP||!no_writes()||out.write_attempted)return 10+(int)test;
        if(test==PART_BAD&&(order_count!=1||out.stage!=MX_STAGE_PART))return 30;
        if(test==SW_BAD&&(order_count!=2||out.stage!=MX_STAGE_SOFTWARE))return 31;
        if(test<=SESSION_FAIL&&calls[MX_SESSION_DEFAULT])return 32;
        if(test>=FLAG_BAD&&!calls[MX_SESSION_DEFAULT])return 33;
        if(test<BACKUP_FAIL&&backups)return 34;
    }
    for(unsigned test=TESTER_WRITE_FAIL;test<=READBACK_FAIL;test++){
        reset(test);mx_workflow(0,fake_query,fake_backup,0,1,0,&out);
        if(out.code!=MX_FLOW_UNCERTAIN||!out.write_attempted||backups!=1||!calls[MX_SESSION_DEFAULT])return 40+(int)test;
        if(calls[MX_TESTER_WRITE]!=1||calls[MX_DATE_WRITE]>1||calls[MX_ENABLE]>1)return 60;
        if(test==TESTER_WRITE_FAIL&&(out.date_attempted||out.flag_attempted||calls[MX_DATE_WRITE]||calls[MX_ENABLE]))return 61;
        if(test==DATE_WRITE_FAIL&&(out.flag_attempted||calls[MX_ENABLE]))return 62;
        if(test>=FLAG_WRITE_FAIL&&(!out.flag_attempted||calls[MX_ENABLE]!=1))return 63;
    }
    reset(DEFAULT_FAIL);mx_workflow(0,fake_query,fake_backup,0,1,0,&out);
    if(out.code!=MX_FLOW_ENABLED||out.default_ok||calls[MX_ENABLE]!=1)return 70;
    reset(ALREADY);mx_workflow(0,fake_query,fake_backup,0,1,0,&out);
    if(out.code!=MX_FLOW_ALREADY||!no_writes()||backups||calls[MX_TESTER_READ]||calls[MX_DATE_READ])return 71;
    reset(ALREADY);mx_workflow(0,fake_query,fake_backup,0,0,0,&out);
    if(out.code!=MX_FLOW_ON||!no_writes())return 72;
    for(unsigned test=TESTER_UNAVAILABLE;test<=BOTH_UNAVAILABLE;test++){
        reset(test);mx_workflow(0,fake_query,fake_backup,0,0,0,&out);
        if(out.code!=MX_FLOW_OFF_LIMITED||!no_writes()||backups||!out.default_ok)return 80;
        if(out.before.tester_available!=(test==DATE_UNAVAILABLE)||out.before.date_available!=(test==TESTER_UNAVAILABLE))return 81;
        reset(test);mx_workflow(0,fake_query,fake_backup,0,1,0,&out);
        if(out.code!=MX_FLOW_STOP||out.stage!=MX_STAGE_METADATA_APPROVAL||!no_writes()||backups)return 82;
        reset(test);mx_workflow(0,fake_query,fake_backup,0,1,1,&out);
        if(out.code!=MX_FLOW_ENABLED||backups!=1||calls[MX_TESTER_WRITE]!=1||calls[MX_DATE_WRITE]!=1||calls[MX_ENABLE]!=1)return 83;
    }
    reset(UNAVAILABLE_WITH_DATA);mx_workflow(0,fake_query,fake_backup,0,1,1,&out);
    if(out.code!=MX_FLOW_STOP||!no_writes()||backups)return 84;
    reset(TESTER_FAIL);mx_workflow(0,fake_query,fake_backup,0,1,1,&out);
    if(out.code!=MX_FLOW_STOP||!no_writes()||backups)return 85;
    reset(TESTER_SHORT);mx_workflow(0,fake_query,fake_backup,0,1,1,&out);
    if(out.code!=MX_FLOW_STOP||!no_writes()||backups)return 86;
    return 0;
}