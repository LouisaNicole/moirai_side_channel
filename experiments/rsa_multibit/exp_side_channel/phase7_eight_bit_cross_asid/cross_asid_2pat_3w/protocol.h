#ifndef P23_PROTOCOL_H
#define P23_PROTOCOL_H
#include <stdint.h>
typedef struct {uint64_t seq,phase,counter,acc,weight,cycle,retired,last_latency,last_l1,last_l2,last_llc,status; double loss_ema;} P23State;
enum {
    P23_S0=0,P23_S1=1,P23_WARM=2,P23_S2=3,P23_CS4=4,P23_C0=5,P23_C1=6,
    P23_S3=7,P23_S4=8,P23_S5=9,P23_S6=10,P23_S7=11,P23_INVALID=12,
    P23_PREP_BEGIN=19,P23_COMMON_SQUARE_END=20,
    P23_CTX_SWITCH=50,P23_ASID_PROBE=51,
    P23_END=99
};
#endif
