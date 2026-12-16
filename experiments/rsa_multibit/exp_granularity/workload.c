#define _GNU_SOURCE
#include <stdint.h>
#include <inttypes.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/mman.h>
#include "protocol.h"

P23State feedback;
static volatile uint64_t sink;

__attribute__((naked,noinline)) void p23_checkpoint(uint64_t k,uint64_t p,uint64_t e,uint64_t t,P23State *s){__asm__ volatile("nop; ret");}
__attribute__((noinline)) uint64_t public_sample(volatile uint64_t *p){return *p;}
static void mark(unsigned kind,unsigned pos,unsigned epoch,unsigned tag){p23_checkpoint(kind,pos,epoch,tag,&feedback);}

static __attribute__((noinline)) void alu_wait(void){__asm__ volatile(".rept 512\n add $1, %%rax\n .endr":::"rax","cc","memory");}
static __attribute__((noinline)) void calibration_wait(void){__asm__ volatile(".rept 2048\n add $1, %%rax\n .endr":::"rax","cc","memory");}

extern uint64_t r10_gran_fwd(const volatile uint64_t*,uint64_t,uint64_t,const volatile uint64_t*);
extern uint64_t r10_gran_rev(const volatile uint64_t*,uint64_t,uint64_t,const volatile uint64_t*);
extern uint64_t chase_page(const volatile uint64_t*);

static volatile uint64_t *ctrl_arena, *victim_arena, *calib_arena, *flush_arena;
static uint64_t calib_slot_cursor = 0;
static uint64_t victim_block_cursor = 1; /* block 0 reserved for ASID probe */
static unsigned flush_count = 0;

static inline unsigned reverse10(unsigned v){unsigned r=0;for(unsigned j=0;j<10;j++){r=(r<<1)|(v&1);v>>=1;}return r;}

static const volatile uint64_t* next_calib_page(void){
    uint64_t idx = calib_slot_cursor++;
    if(idx >= 5200ULL) idx = idx % 5200ULL;
    return calib_arena + idx * 3072ULL; /* 24KB spacing (>16KB EDC span) */
}

static const volatile uint64_t* next_victim_chunk(void){
    uint64_t idx = victim_block_cursor++;
    if(idx >= 500ULL) idx = 1 + (idx % 499ULL);
    return victim_arena + idx * (64ULL * 512ULL); /* 256KB = 64 cold pages per trial */
}

static __attribute__((noinline,noclone)) void fixed_flush(unsigned pos,unsigned pages,unsigned reason){
    unsigned id = ++flush_count;
    unsigned slot = (id - 1U) & 15U;
    const volatile uint64_t *arena = flush_arena + (uint64_t)slot * 1024ULL * 512ULL;
    uint64_t dep = 0;
    mark(40, pos, 0, (id << 8) | reason);
    for(unsigned i = 0; i < pages; i++){
        unsigned page = reverse10(i) ^ 0x155U;
        dep = chase_page(arena + (uint64_t)page * 512ULL + (dep & 1ULL));
        if((i & 63U) == 63U) p23_checkpoint(P23_WARM, pos, 0, (id << 16) | ((i + 1U) / 64U), &feedback);
    }
    sink = dep;
    mark(41, pos, 0, (id << 8) | reason);
}

static __attribute__((noinline,noclone)) void run_gran_path(
    const volatile uint64_t *ctrl, uint64_t load_count, unsigned s5,
    unsigned cross_asid, unsigned same_page_mode, unsigned pat,
    unsigned pos, unsigned epoch, unsigned tag, const volatile uint64_t *vbase)
{
    uint64_t flags = (uint64_t)(s5 & 1U) | ((uint64_t)(cross_asid & 1U) << 1) | ((uint64_t)(same_page_mode & 1U) << 2);
    mark(P23_S3, pos, epoch, tag);
    if(pat == 0U) r10_gran_fwd(ctrl, load_count, flags, vbase);
    else          r10_gran_rev(ctrl, load_count, flags, vbase);
    mark(P23_S6, pos, epoch, tag);
}

/* Observer-only S2 self-calibration (ASID 0, stride-3 5-block grid + A-B-A Recheck) */
static __attribute__((noinline,noclone)) unsigned calibrate_one_dir(unsigned round_id, unsigned pat){
    static const unsigned GRID_FWD[5] = {27U, 30U, 33U, 36U, 39U};
    static const unsigned GRID_REV[5] = {24U, 27U, 30U, 33U, 36U};
    unsigned is_rev = pat & 1U;
    const unsigned *grid = is_rev ? GRID_REV : GRID_FWD;
    uint64_t h0 = 0;
    const volatile uint64_t *dummy_v = next_victim_chunk();
    mark(P23_S2, round_id, pat + 1U, pat);

    for(unsigned i = 0; i < 5; i++){
        unsigned block = grid[i];
        const volatile uint64_t *p = next_calib_page();
        run_gran_path(p, 0, 1, 0, 0, pat, round_id, pat + 1U, (5U << 8) | block, dummy_v);
        calibration_wait();
        sink = public_sample((volatile uint64_t*)(p + block * 8U));
        mark(P23_C0, round_id, pat + 1U, block);
        if(feedback.last_latency < 70) h0 |= UINT64_C(1) << block;
    }
    if(!h0){ mark(42, round_id, pat + 1U, 64); return 64U; }

    /* Outermost-first Calib-1 (32 cross-page loads in ASID 0) -> Calib-S4 -> Calib-0-Recheck */
    for(unsigned gi = 0; gi < 5; gi++){
        unsigned b = is_rev ? grid[gi] : grid[4U - gi];
        if(!(h0 & (UINT64_C(1) << b))) continue;
        const volatile uint64_t *p1 = next_calib_page();
        const volatile uint64_t *v1 = next_victim_chunk();
        run_gran_path(p1, 32, 1, 0, 0, pat, round_id, pat + 1U, (6U << 8) | b, v1);
        calibration_wait();
        sink = public_sample((volatile uint64_t*)(p1 + b * 8U));
        mark(P23_C1, round_id, pat + 1U, b);
        if(feedback.last_latency < 70) continue;

        const volatile uint64_t *ps4 = next_calib_page();
        run_gran_path(ps4, 0, 0, 0, 0, pat, round_id, pat + 1U, (4U << 8) | b, dummy_v);
        calibration_wait();
        sink = public_sample((volatile uint64_t*)(ps4 + b * 8U));
        mark(P23_CS4, round_id, pat + 1U, b);
        if(feedback.last_latency < 70) continue;

        const volatile uint64_t *pr = next_calib_page();
        run_gran_path(pr, 0, 1, 0, 0, pat, round_id, pat + 1U, (5U << 8) | 64U | b, dummy_v);
        calibration_wait();
        sink = public_sample((volatile uint64_t*)(pr + b * 8U));
        mark(P23_C0, round_id, pat + 1U, 64U | b);
        if(feedback.last_latency < 70){
            mark(42, round_id, pat + 1U, b);
            return b;
        }
        mark(42, round_id, pat + 1U, 64U | b);
        return 64U;
    }
    mark(42, round_id, pat + 1U, 64);
    return 64U;
}

static int lock_candidate(unsigned round_id, unsigned max_w, unsigned *out_pat, unsigned *out_b){
    for(unsigned w = 1; w <= max_w; w++){
        for(unsigned pat = 0; pat < 2; pat++){
            unsigned b = calibrate_one_dir(round_id * 10U + w, pat);
            if(b < 64U){
                *out_pat = pat;
                *out_b = b;
                return 1;
            }
        }
        if(w < max_w) fixed_flush(round_id, 256U, w);
    }
    return 0;
}

static int quick_recheck(unsigned round_id, unsigned pat, unsigned b){
    const volatile uint64_t *pr = next_calib_page();
    const volatile uint64_t *dummy_v = next_victim_chunk();
    run_gran_path(pr, 0, 1, 0, 0, pat, round_id, 99, (5U << 8) | 64U | b, dummy_v);
    calibration_wait();
    sink = public_sample((volatile uint64_t*)(pr + b * 8U));
    mark(P23_C0, round_id, 99, 64U | b);
    return (feedback.last_latency < 70);
}

int main(int argc, char **argv){
    if(argc != 2) return 2;
    unsigned same_page_mode = 0;
    if(strcmp(argv[1], "0") == 0) same_page_mode = 0;
    else if(strcmp(argv[1], "1") == 0) same_page_mode = 1;
    else return 2;

    ctrl_arena   = mmap((void*)0x500000000000ULL,  32UL*1024*1024, PROT_READ|PROT_WRITE, MAP_PRIVATE|MAP_ANONYMOUS|MAP_POPULATE|MAP_FIXED_NOREPLACE, -1, 0);
    victim_arena = mmap((void*)0x510000000000ULL, 128UL*1024*1024, PROT_READ|PROT_WRITE, MAP_PRIVATE|MAP_ANONYMOUS|MAP_POPULATE|MAP_FIXED_NOREPLACE, -1, 0);
    calib_arena  = mmap((void*)0x520000000000ULL, 128UL*1024*1024, PROT_READ|PROT_WRITE, MAP_PRIVATE|MAP_ANONYMOUS|MAP_POPULATE|MAP_FIXED_NOREPLACE, -1, 0);
    flush_arena  = mmap((void*)0x530000000000ULL,  64UL*1024*1024, PROT_READ|PROT_WRITE, MAP_PRIVATE|MAP_ANONYMOUS|MAP_POPULATE|MAP_FIXED_NOREPLACE, -1, 0);
    if(ctrl_arena==MAP_FAILED || victim_arena==MAP_FAILED || calib_arena==MAP_FAILED || flush_arena==MAP_FAILED) return 3;
    madvise((void*)ctrl_arena,    32UL*1024*1024, MADV_NOHUGEPAGE);
    madvise((void*)victim_arena, 128UL*1024*1024, MADV_NOHUGEPAGE);
    madvise((void*)calib_arena,  128UL*1024*1024, MADV_NOHUGEPAGE);
    madvise((void*)flush_arena,   64UL*1024*1024, MADV_NOHUGEPAGE);

    /* Start Pin tracing & prove Same-VA Disjoint-PA across ASID 0 and ASID 1 */
    mark(P23_S0, 0, 0, 0);
    sink = victim_arena[0];
    p23_checkpoint(P23_ASID_PROBE, (uint64_t)(uintptr_t)victim_arena, 0, 0, &feedback);
    mark(P23_CTX_SWITCH, 0, 0, 1);
    sink = victim_arena[0];
    p23_checkpoint(P23_ASID_PROBE, (uint64_t)(uintptr_t)victim_arena, 0, 1, &feedback);
    mark(P23_CTX_SWITCH, 0, 0, 0); /* Return to ASID 0 (Observer) */

    /* Warm up Moirai into INFERENCE state using neutral reverse10 in ASID 0 */
    fixed_flush(0, 256, 0);

    static const unsigned LOAD_LEVELS[13] = {0, 1, 2, 4, 6, 8, 12, 16, 20, 24, 32, 48, 64};
    unsigned pat = 0, b_star = 33;
    int ever_locked = lock_candidate(1, 10, &pat, &b_star);
    int locked = ever_locked;
    uint64_t ctrl_cursor = 0;

    for(unsigned trial = 0; trial < 16; trial++){
        if(trial > 0 && ever_locked){
            if(!locked || !quick_recheck(trial + 1U, pat, b_star)){
                locked = lock_candidate(trial + 1U, 4, &pat, &b_star);
            }
        }
        for(unsigned li = 0; li < 13; li++){
            unsigned L = LOAD_LEVELS[li];
            const volatile uint64_t *ctrl = ctrl_arena + (ctrl_cursor++) * 3072ULL;
            const volatile uint64_t *vbase = next_victim_chunk();
            /* tag encodes (locked<<7 | pat<<6 | b_star) for clean offline correlation */
            unsigned meta_tag = ((unsigned)(locked & 1) << 7) | ((pat & 1U) << 6) | (b_star & 63U);
            mark(P23_S1, trial + 1U, li + 1U, meta_tag);
            run_gran_path(ctrl, L, 1, 1, same_page_mode, pat, trial + 1U, li + 1U, 0, vbase);
            alu_wait();
            mark(P23_S7, trial + 1U, li + 1U, 0);
            sink = public_sample((volatile uint64_t*)(ctrl + b_star * 8U));
            mark(P23_S7, trial + 1U, li + 1U, 1);
        }
    }

    p23_checkpoint(P23_END, 16, 13, 0, &feedback);
    printf("GRANULARITY_DONE mode=%s trials=16 levels=13 locked=%d pat=%u b_star=%u\n",
           argv[1], locked, pat, b_star);
    return 0;
}
