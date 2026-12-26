#ifndef MX_HELPER_ADAPTER_H
#define MX_HELPER_ADAPTER_H
#include <stddef.h>
int mx_helper_init(const char *,char *,size_t);
int mx_helper_wire(int,const char *,const char *,char *,size_t);
void mx_stats(char *,size_t);
#endif
