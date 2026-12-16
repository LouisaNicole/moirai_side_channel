#ifndef P23_CHAMPSIM_H
#define P23_CHAMPSIM_H

#include <cstdint>
#include "champsim.h"
#include "instruction.h"

namespace p23 {

struct MoiraiSnap {
    uint64_t phase = 0;
    uint64_t counter = 0;
    uint64_t acc = 0;
    uint64_t weight = 0;
    uint64_t ht_hash = 0;
    uint64_t delta_len = 0;
    uint64_t aux_hash = 0;
    double loss_ema = 999.0;
};

bool enabled();
void init();
void fini();

uint8_t active_asid();
bool is_hypercall_ret(uint64_t ip);
bool read_trace_instr(input_instr* out);
void tick(uint8_t& run_simulation);

void on_load_issue(uint64_t instr_id, uint64_t ip, uint64_t cycle);
void on_cache_access(uint8_t cache_type, uint64_t instr_id, uint64_t ip, int is_hit);
void on_load_complete(uint64_t instr_id, uint64_t ip, uint64_t cycle);

void on_moirai_call(uint64_t cycle, uint64_t phase_before, uint64_t phase_after,
                    uint64_t weight_before, uint64_t weight_after,
                    uint64_t acc_before, uint64_t acc_after);

} // namespace p23

#endif
