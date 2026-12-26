#ifndef MX_FIXED_FILTER_H
#define MX_FIXED_FILTER_H
#include "uds_fixed.h"
/* SAE J2534-1 7.2.9: ISO15765 filter messages must share DataSize and
 * TxFlags. Pattern is the receive ID; flow control uses the request ID. */
static void mx_flow_filter(PT_MSG *mask,PT_MSG *pattern,PT_MSG *flow){
    mx_zero(mask);mx_zero(pattern);mx_zero(flow);
    mx_id(mask,0xffffffffu);mx_id(pattern,MX_RX);mx_id(flow,MX_TX);
    mask->TxFlags=pattern->TxFlags=flow->TxFlags=MX_FRAME_PAD;
}
#endif
