#define main mx_unused_worker_entry
#include "worker.c"
#undef main
#ifndef MX_REAL_ADAPTER
int mx_helper_init(const char *p,char *out,size_t n){(void)p;(void)out;(void)n;return 0;}
int mx_helper_wire(int fd,const char *p,const char *m,char *out,size_t n){(void)fd;(void)p;(void)m;(void)out;(void)n;return 0;}
void mx_stats(char *out,size_t n){if(n)out[0]=0;}
#endif
static int read_file(const char *path,char *text,size_t cap){FILE *f=fopen(path,"rb");if(!f)return 0;size_t n=fread(text,1,cap-1,f);text[n]=0;fclose(f);return (int)n;}
int main(int argc,char **argv){
    (void)argc;(void)argv;
    char dir[]="/data/local/tmp/mx808-backup-test-XXXXXX";if(!mkdtemp(dir))return 1;
    char private[256],mirror[256],second[256],missing[256],limited[256],limited_mirror[256];
    snprintf(private,sizeof(private),"%s/private.json",dir);snprintf(mirror,sizeof(mirror),"%s/mirror.json",dir);
    snprintf(second,sizeof(second),"%s/second.json",dir);snprintf(missing,sizeof(missing),"%s/absent/mirror.json",dir);
    snprintf(limited,sizeof(limited),"%s/limited.json",dir);snprintf(limited_mirror,sizeof(limited_mirror),"%s/limited-mirror.json",dir);
    API a={0};a.date_valid=mx_date_parse("2026-12-25",a.date);
    Report report={{0},0};FlowContext ctx={&a,0,&report,private,mirror,"2026-12-25",0};
#ifdef MX_REAL_ADAPTER
    char detail[600];if(argc!=2||!mx_helper_init(argv[1],detail,sizeof(detail)))return 10;
    int mock[2];if(pipe(mock)||!mx_helper_wire(mock[0],private,mirror,detail,sizeof(detail)))return 11;
#endif
    MXSnapshot old={0,{1,2,3,4,5,6},{0x24,1,1},1,1};
    if(!save_backup(&ctx,&old))return 2;
    char one[1200],two[1200];int n=read_file(private,one,sizeof(one)),m=read_file(mirror,two,sizeof(two));
    if(n<=0||n!=m||memcmp(one,two,(size_t)n)||!strstr(one,"\"previousTester\":\"010203040506\"")||!strstr(one,"\"previousDate\":\"240101\"")||!strstr(one,"\"requestedDate\":\"261225\""))return 3;
    if(save_backup(&ctx,&old))return 4;
    if(read_file(private,two,sizeof(two))!=n||memcmp(one,two,(size_t)n))return 5;
    ctx.backup=second;ctx.mirror=missing;if(save_backup(&ctx,&old))return 6;
    ctx.backup=private;ctx.mirror=mirror;a.date_valid=0;if(save_backup(&ctx,&old))return 7;
    a.date_valid=1;ctx.backup=limited;ctx.mirror=limited_mirror;old.tester_available=old.date_available=0;
    if(save_backup(&ctx,&old))return 13;
    ctx.allow_unavailable=1;
#ifdef MX_REAL_ADAPTER
    if(!mx_helper_wire(mock[0],limited,limited_mirror,detail,sizeof(detail)))return 14;
#endif
    if(!save_backup(&ctx,&old)||read_file(limited,one,sizeof(one))<=0)return 15;
    if(!strstr(one,"\"previousTester\":null")||!strstr(one,"\"previousDate\":null")||!strstr(one,"\"testerReadNrc\":\"31\"")||!strstr(one,"\"unavailableHistoryAccepted\":true"))return 16;
    if(strstr(one,"\"previousTester\":\"010203040506\""))return 17;
    printf("Backup tests passed: matching private/persistent records, original metadata preserved, overwrite refused, mirror failure and invalid date rejected. No hardware access.\nFixture directory: %s\n",dir);
    puts("Unavailable metadata requires explicit acceptance and is recorded as null with NRC31; no old value is fabricated.");
#ifdef MX_REAL_ADAPTER
    char stats[600];mx_stats(stats,sizeof(stats));puts(stats);close(mock[0]);close(mock[1]);
    if(!strstr(stats,"USB OUT 0 bytes / 0 transfers; IN 0 bytes / 0 transfers"))return 12;
    puts("Actual adapter integration passed with an ordinary pipe in place of USB; both authorized backup destinations were writable and other writes were blocked.");
#endif
    return 0;
}
