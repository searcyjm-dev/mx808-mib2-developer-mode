#include "uds_fixed.h"
static PT_MSG message;
int mainCRTStartup(void){
    unsigned char date[3];
    if(!mx_date_parse("2026-12-25",date)||date[0]!=0x26||date[1]!=0x12||date[2]!=0x25)return 1;
    if(!mx_date_request(date,&message)||message.DataSize!=10||message.Data[4]!=0x2e||message.Data[5]!=0xf1||message.Data[6]!=0x99||message.Data[7]!=0x26||message.Data[8]!=0x12||message.Data[9]!=0x25)return 2;
    if(!mx_date_parse("2000-02-29",date)||!mx_date_parse("2024-02-29",date)||!mx_date_parse("2099-12-31",date))return 3;
    const char *bad[]={"2100-01-01","1999-12-31","2023-02-29","2024-02-30","2026-04-31","2026-00-10","2026-13-01","2026-01-00","2026-01-32","2026-1-01","2026-01-1","2026-01-01x","2026/01/01","202x-01-01",""};
    for(unsigned i=0;i<sizeof(bad)/sizeof(*bad);i++)if(mx_date_parse(bad[i],date))return 10+(int)i;
    date[0]=0x26;date[1]=0x1a;date[2]=1;if(mx_date_request(date,&message))return 30;
    date[1]=2;date[2]=0x30;if(mx_date_request(date,&message))return 31;
    return 0;
}
