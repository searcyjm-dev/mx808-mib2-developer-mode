/* Tests the real query function with a scripted J2534 boundary. Neither the
 * helper entry point nor an Autel library or hardware API is executed. */
#define main mx_unused_worker_entry
#include "worker.c"
#undef main

int mx_helper_init(const char *p,char *out,size_t n){(void)p;(void)out;(void)n;return 0;}
int mx_helper_wire(int fd,const char *p,const char *mirror,char *out,size_t n){(void)fd;(void)p;(void)mirror;(void)out;(void)n;return 0;}
void mx_stats(char *out,size_t n){if(n)out[0]=0;}

static unsigned calls,writes,expected_action;static int scenario,bad_request;
static int32_t fake_write(uint32_t channel,PT_MSG *m,uint32_t *n,uint32_t timeout){
    (void)channel;(void)timeout;writes++;
    if(*n!=1||m->ProtocolID!=6||m->Data[2]!=7||m->Data[3]!=0x73||m->Data[5]!=mx_payload[expected_action][1]||m->Data[6]!=mx_payload[expected_action][2])bad_request=1;
    if(expected_action==MX_TESTER_WRITE){if(m->DataSize!=13||m->Data[4]!=0x2e)bad_request=1;for(unsigned i=7;i<13;i++)if(m->Data[i]!=255)bad_request=1;}
    else if(expected_action==MX_DATE_WRITE){if(m->DataSize!=10||m->Data[4]!=0x2e||m->Data[7]!=0x26||m->Data[8]!=0x12||m->Data[9]!=0x25)bad_request=1;}
    else if(m->DataSize!=7||m->Data[4]!=0x22)bad_request=1;
    *n=1;return 0;
}
static int32_t fake_read(uint32_t channel,PT_MSG *m,uint32_t *n,uint32_t timeout){
    (void)channel;(void)timeout;unsigned call=calls++;
    if(*n!=1)bad_request=1;

    if(scenario==1&&call==0){*n=0;return 16;}
    if(scenario==4){*n=2;return 9;}
    if(call>1||(scenario!=1&&scenario!=3&&call>0)){*n=0;return 16;}
    mx_zero(m);mx_id(m,MX_RX);*n=1;
    if(scenario==3&&call==0){m->RxStatus=2;return 9;}
    if(scenario==2||scenario>=5){m->Data[4]=0x7f;m->Data[5]=scenario>=8?0x2e:0x22;m->Data[6]=scenario==6?0x33:0x31;m->DataSize=7;return 9;}
    const unsigned char response[]={0x62,0xf1,0x87,'5','C','0','0','3','5','6','8','4','B'};
    memcpy(m->Data+4,response,sizeof(response));m->DataSize=4+sizeof(response);return 9;
}
static int run_case(int which,int expected){
    calls=writes=bad_request=0;scenario=which;
    expected_action=which==5||which==6?MX_TESTER_READ:which==7?MX_DATE_READ:which==8?MX_TESTER_WRITE:which==9?MX_DATE_WRITE:MX_PART;
    API a={0};a.write=fake_write;a.read=fake_read;
    if(which==9)a.date_valid=mx_date_parse("2026-12-25",a.date);
    unsigned char value[128]={0};unsigned length=0;Report r={{0},0};
    int ok=query(&a,0,expected_action,value,&length,&r);
    if(ok!=expected||writes!=1||bad_request){printf("FAIL scenario %d: ok %d writes %u bad %d\n%s",which,ok,writes,bad_request,r.text);return 1;}
    if(ok==MX_QUERY_OK&&(length!=10||memcmp(value,"5C0035684B",10))){puts("FAIL decoded part");return 1;}
    if(ok==MX_QUERY_READ_UNAVAILABLE&&length){puts("FAIL unavailable data count");return 1;}
    printf("PASS scenario %d: accepted=%d, reads=%u, writes=%u\n",which,ok,calls,writes);
    return 0;
}
int main(void){
    alarm(10);
    if(run_case(0,1)||run_case(1,1)||run_case(2,0)||run_case(3,1)||run_case(4,0)||run_case(5,2)||run_case(6,0)||run_case(7,2)||run_case(8,0)||run_case(9,0))return 1;
    puts("Receiver tests passed, including exact metadata NRC31 classification and security-denial stop. No hardware access.");

    return 0;
}
