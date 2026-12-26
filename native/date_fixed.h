#ifndef MX_DATE_FIXED_H
#define MX_DATE_FIXED_H
#include <stdint.h>
static int mx_calendar_valid(unsigned year,unsigned month,unsigned day){
    static const unsigned days[]={31,28,31,30,31,30,31,31,30,31,30,31};
    if(year<2000||year>2099||month<1||month>12||day<1)return 0;
    unsigned limit=days[month-1];if(month==2&&year%4==0)limit++;
    return day<=limit;
}
static int mx_date_bcd_valid(const unsigned char date[3]){
    if(!date)return 0;
    for(unsigned i=0;i<3;i++)if((date[i]&15)>9||(date[i]>>4)>9)return 0;
    return mx_calendar_valid(2000+(date[0]>>4)*10+(date[0]&15),(date[1]>>4)*10+(date[1]&15),(date[2]>>4)*10+(date[2]&15));
}
static int mx_date_parse(const char *text,unsigned char out[3]){
    if(!text||!out)return 0;
    unsigned length=0;while(length<11&&text[length])length++;
    if(length!=10||text[4]!='-'||text[7]!='-')return 0;
    for(unsigned i=0;i<10;i++)if(i!=4&&i!=7&&(text[i]<'0'||text[i]>'9'))return 0;
    unsigned year=(text[0]-'0')*1000+(text[1]-'0')*100+(text[2]-'0')*10+text[3]-'0';
    unsigned month=(text[5]-'0')*10+text[6]-'0',day=(text[8]-'0')*10+text[9]-'0';
    if(!mx_calendar_valid(year,month,day))return 0;
    out[0]=(unsigned char)(((year%100)/10)*16+year%10);
    out[1]=(unsigned char)((month/10)*16+month%10);out[2]=(unsigned char)((day/10)*16+day%10);return 1;
}
#endif
