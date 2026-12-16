#include "p23.h"
#include "champsim.h"
#include "ooo_cpu.h"
#include "uncore.h"
#include "moirai.h"

#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>
#include <fstream>
#include <sstream>
#include <unordered_map>
#include <map>
#include <unistd.h>
#include <sys/stat.h>

extern O3_CPU ooo_cpu[NUM_CPUS];
extern UNCORE uncore;
extern uint64_t current_core_cycle[NUM_CPUS];
extern std::map<uint64_t, uint64_t> page_table;
extern MoiraiPrefetcher* g_moirai_l1d;

namespace p23 {

enum {
    KIND_S0 = 0, KIND_S1 = 1, KIND_WARM = 2, KIND_S2 = 3,
    KIND_CS4 = 4, KIND_C0 = 5, KIND_C1 = 6, KIND_S3 = 7,
    KIND_S4 = 8, KIND_S5 = 9, KIND_S6 = 10, KIND_S7 = 11,
    KIND_INVALID = 12, KIND_PREP_BEGIN = 19, KIND_COMMON_SQUARE_END = 20,
    KIND_FLUSH_START = 40, KIND_FLUSH_END = 41, KIND_CALIB_END = 42,
    KIND_CTX_SWITCH = 50, KIND_ASID_PROBE = 51,
    KIND_END = 99
};

struct P23State {
    uint64_t seq, phase, counter, acc, weight, cycle, retired;
    uint64_t last_latency, last_l1, last_l2, last_llc, status;
    double loss_ema;
};

struct ReadyMsg {
    uint64_t seq = 0;
    uint64_t kind = 0;
    uint64_t pos = 0;
    uint64_t epoch = 0;
    uint64_t tag = 0;
    uint64_t state_ptr = 0;
    uint64_t trace_records = 0;
    uint64_t cp_pc = 0;
};

struct LoadTrack {
    uint64_t start_cycle = 0;
    int l1d_hit = -1;
    int l2_hit = -1;
    int llc_hit = -1;
    uint64_t complete_cycle = 0;
    uint64_t latency = 0;
    bool completed = false;
};

static bool g_enabled = false;
static bool g_isolate_moirai = false;
static uint8_t g_active_asid = 0;
static std::string g_p23_dir;
static std::string g_out_dir;
static uint64_t g_sample_pc = 0;
static uint64_t g_hypercall_ret_pc = 0;

static FILE* g_trace_fp = nullptr;
static uint64_t g_trace_read_count = 0;
static uint64_t g_trace_limit = 0;

static ReadyMsg g_cur;
static bool g_has_cur = false;
static uint64_t g_next_seq = 1;
static uint64_t g_cp_start_cycle = 0;
static uint64_t g_cp_start_retired = 0;

static std::unordered_map<uint64_t, LoadTrack> g_loads;
static bool g_have_sample = false;
static uint64_t g_last_sample_id = 0;
static LoadTrack g_last_sample;

static std::ofstream g_cp_csv;
static std::ofstream g_lat_csv;
static std::ofstream g_calls_csv;
static std::ofstream g_ctx_csv;
static std::ofstream g_asid_csv;

static constexpr uint64_t TOTAL_CYCLE_LIMIT = 64000000ULL;
static constexpr uint64_t CP_CYCLE_LIMIT = 200000ULL;

static bool file_exists(const std::string& p) {
    struct stat st;
    return stat(p.c_str(), &st) == 0 && st.st_size > 0;
}

static bool load_ready(uint64_t seq, ReadyMsg& msg) {
    char buf[512];
    std::snprintf(buf, sizeof(buf), "%s/ready_%06llu.txt", g_p23_dir.c_str(), (unsigned long long)seq);
    std::string path(buf);
    for (int wait_i = 0; wait_i < 60000; ++wait_i) {
        if (file_exists(path)) {
            std::ifstream in(path);
            if (in >> msg.seq >> msg.kind >> msg.pos >> msg.epoch >> msg.tag >> msg.state_ptr >> msg.trace_records >> msg.cp_pc) {
                return true;
            }
        }
        usleep(1000);
    }
    return false;
}

static void write_reply(uint64_t seq, const P23State& st) {
    char tmp[512], dst[512];
    std::snprintf(tmp, sizeof(tmp), "%s/reply_%06llu.bin.tmp", g_p23_dir.c_str(), (unsigned long long)seq);
    std::snprintf(dst, sizeof(dst), "%s/reply_%06llu.bin", g_p23_dir.c_str(), (unsigned long long)seq);
    FILE* f = std::fopen(tmp, "wb");
    if (!f) { std::perror("p23 write_reply"); std::exit(44); }
    std::fwrite(&st, sizeof(st), 1, f);
    std::fflush(f);
    std::fclose(f);
    std::rename(tmp, dst);
}

static uint64_t flush_tlb_cache(CACHE& tlb) {
    uint64_t count = 0;
    for (uint32_t s = 0; s < tlb.NUM_SET; ++s) {
        for (uint32_t w = 0; w < tlb.NUM_WAY; ++w) {
            if (tlb.block[s][w].valid) {
                tlb.block[s][w].valid = 0;
                count++;
            }
        }
    }
    return count;
}

static bool core_and_caches_drained() {
    O3_CPU& c = ooo_cpu[0];
    if (c.IFETCH_BUFFER.occupancy > 0 || c.DECODE_BUFFER.occupancy > 0 ||
        c.ROB.occupancy > 0 || c.LQ.occupancy > 0 || c.SQ.occupancy > 0)
        return false;
    auto cache_busy = [](CACHE& k) {
        return k.MSHR.occupancy > 0 || k.PQ.occupancy > 0 || (k.RQ && k.RQ->occupancy > 0);
    };
    if (cache_busy(c.ITLB) || cache_busy(c.DTLB) || cache_busy(c.STLB)) return false;
    if (cache_busy(c.L1I) || cache_busy(c.L1D) || cache_busy(c.L2C) || cache_busy(uncore.LLC)) return false;
    return true;
}

static MoiraiSnap get_moirai_snap() {
    if (g_moirai_l1d) return g_moirai_l1d->p7_snapshot();
    return MoiraiSnap{};
}

bool enabled() { return g_enabled; }
uint8_t active_asid() { return g_active_asid; }
bool is_hypercall_ret(uint64_t ip) { return g_enabled && g_hypercall_ret_pc != 0 && ip == g_hypercall_ret_pc; }

void init() {
    const char* d = std::getenv("P23_DIR");
    const char* o = std::getenv("P23_OUTPUT");
    if (!d || !*d || !o || !*o) return;
    g_enabled = true;
    g_p23_dir = d;
    g_out_dir = o;
    const char* spc = std::getenv("P23_SAMPLE_PC");
    if (spc && *spc) g_sample_pc = std::strtoull(spc, nullptr, 0);
    const char* cpc = std::getenv("P23_CHECKPOINT_PC");
    if (cpc && *cpc) g_hypercall_ret_pc = std::strtoull(cpc, nullptr, 0) + 1;
    const char* iso = std::getenv("P7_MOIRAI_ISOLATE_ON_SWITCH");
    g_isolate_moirai = (iso && std::atoi(iso) != 0);

    std::string trace_path = g_p23_dir + "/pin.trace";
    g_trace_fp = std::fopen(trace_path.c_str(), "rb");
    if (!g_trace_fp) {
        std::fprintf(stderr, "[p23] cannot open %s\n", trace_path.c_str());
        std::exit(41);
    }

    g_cp_csv.open(g_out_dir + "/checkpoints.csv");
    g_cp_csv << "seq,kind,position,epoch,tag,asid,cycle,retired,phase,counter,acc,weight,last_latency,loss_ema\n";

    g_lat_csv.open(g_out_dir + "/latencies.csv");
    g_lat_csv << "instr_id,position,epoch,closing_kind,closing_tag,asid,request_cycle,complete_cycle,latency_cycles,l1d_hit,l2_hit,llc_hit\n";

    g_calls_csv.open(g_out_dir + "/calls.csv");
    g_calls_csv << "cycle,seq,position,epoch,closing_kind,asid,phase_before,phase_after,weight_before,weight_after,acc_before,acc_after\n";

    g_ctx_csv.open(g_out_dir + "/context_switches.csv");
    g_ctx_csv << "seq,cycle,position,epoch,asid_before,asid_after,tlb_flushed,moirai_isolated,"
              << "phase_before,phase_after,counter_before,counter_after,"
              << "weight_before,weight_after,weight_preserved,"
              << "ht_before,ht_after,ht_preserved,"
              << "delta_len_before,delta_len_after,aux_before,aux_after\n";

    g_asid_csv.open(g_out_dir + "/asid_translation_proof.csv");
    g_asid_csv << "seq,cycle,asid,va,vpage_key,ppage,pa\n";

    if (!load_ready(g_next_seq, g_cur)) {
        std::fprintf(stderr, "[p23] timeout waiting for ready_000001.txt\n");
        std::exit(43);
    }
    g_has_cur = true;
    g_trace_limit = g_cur.trace_records;
    g_cp_start_cycle = current_core_cycle[0];
    g_cp_start_retired = ooo_cpu[0].num_retired;
}

void fini() {
    if (!g_enabled) return;
    if (g_trace_fp) { std::fclose(g_trace_fp); g_trace_fp = nullptr; }
    g_cp_csv.flush(); g_lat_csv.flush(); g_calls_csv.flush(); g_ctx_csv.flush(); g_asid_csv.flush();
}

bool read_trace_instr(input_instr* out) {
    if (!g_enabled) return false;
    if (g_trace_read_count >= g_trace_limit) return false;
    std::clearerr(g_trace_fp);
    if (std::fread(out, sizeof(input_instr), 1, g_trace_fp) != 1) {
        std::fseek(g_trace_fp, (long)(g_trace_read_count * sizeof(input_instr)), SEEK_SET);
        return false;
    }
    g_trace_read_count++;
    return true;
}

void on_load_issue(uint64_t instr_id, uint64_t ip, uint64_t cycle) {
    if (!g_enabled || g_sample_pc == 0 || ip != g_sample_pc) return;
    LoadTrack t;
    t.start_cycle = cycle;
    g_loads[instr_id] = t;
}

void on_cache_access(uint8_t cache_type, uint64_t instr_id, uint64_t ip, int is_hit) {
    if (!g_enabled || g_sample_pc == 0 || ip != g_sample_pc) return;
    auto it = g_loads.find(instr_id);
    if (it == g_loads.end()) return;
    if (cache_type == IS_L1D && it->second.l1d_hit == -1) it->second.l1d_hit = is_hit;
    else if (cache_type == IS_L2C && it->second.l2_hit == -1) it->second.l2_hit = is_hit;
    else if (cache_type == IS_LLC && it->second.llc_hit == -1) it->second.llc_hit = is_hit;
}

void on_load_complete(uint64_t instr_id, uint64_t ip, uint64_t cycle) {
    if (!g_enabled || g_sample_pc == 0 || ip != g_sample_pc) return;
    auto it = g_loads.find(instr_id);
    if (it == g_loads.end()) return;
    it->second.complete_cycle = cycle;
    it->second.latency = (cycle >= it->second.start_cycle) ? (cycle - it->second.start_cycle) : 0;
    it->second.completed = true;
    g_last_sample = it->second;
    g_last_sample_id = instr_id;
    g_have_sample = true;
    g_loads.erase(it);
}

void on_moirai_call(uint64_t cycle, uint64_t phase_before, uint64_t phase_after,
                    uint64_t weight_before, uint64_t weight_after,
                    uint64_t acc_before, uint64_t acc_after) {
    if (!g_enabled) return;
    g_calls_csv << cycle << ',' << g_cur.seq << ',' << g_cur.pos << ',' << g_cur.epoch << ','
                << g_cur.kind << ',' << (int)g_active_asid << ','
                << phase_before << ',' << phase_after << ','
                << weight_before << ',' << weight_after << ','
                << acc_before << ',' << acc_after << '\n';
}

void tick(uint8_t& run_simulation) {
    if (!g_enabled || !g_has_cur) return;
    uint64_t cyc = current_core_cycle[0];
    uint64_t ret = ooo_cpu[0].num_retired;

    if (cyc > TOTAL_CYCLE_LIMIT) {
        std::fprintf(stderr, "[p23] total cycle limit %llu exceeded at seq=%llu\n",
                     (unsigned long long)TOTAL_CYCLE_LIMIT, (unsigned long long)g_cur.seq);
        fini();
        std::exit(49);
    }
    if (cyc - g_cp_start_cycle > CP_CYCLE_LIMIT) {
        std::fprintf(stderr, "[p23] checkpoint cycle limit exceeded at seq=%llu kind=%llu\n",
                     (unsigned long long)g_cur.seq, (unsigned long long)g_cur.kind);
        fini();
        std::exit(42);
    }

    // Wait until all trace records up to this checkpoint have been read and retired
    if (g_trace_read_count < g_trace_limit) return;
    if (ret < g_trace_limit) return;

    // Context switch requires complete pipeline + cache MSHR/PQ/RQ drain
    if (g_cur.kind == KIND_CTX_SWITCH) {
        if (!core_and_caches_drained()) return;
        uint8_t prev_asid = g_active_asid;
        uint8_t next_asid = (uint8_t)(g_cur.tag & 0xFFULL);
        uint64_t tlb_flushed = flush_tlb_cache(ooo_cpu[0].ITLB)
                             + flush_tlb_cache(ooo_cpu[0].DTLB)
                             + flush_tlb_cache(ooo_cpu[0].STLB);
        MoiraiSnap before = get_moirai_snap();
        g_active_asid = next_asid;
        if (g_isolate_moirai && g_moirai_l1d && prev_asid != next_asid) {
            g_moirai_l1d->p7_switch_context(prev_asid, next_asid);
        }
        MoiraiSnap after = get_moirai_snap();
        g_ctx_csv << g_cur.seq << ',' << cyc << ',' << g_cur.pos << ',' << g_cur.epoch << ','
                  << (int)prev_asid << ',' << (int)next_asid << ',' << tlb_flushed << ','
                  << (g_isolate_moirai ? 1 : 0) << ','
                  << before.phase << ',' << after.phase << ','
                  << before.counter << ',' << after.counter << ','
                  << before.weight << ',' << after.weight << ','
                  << ((before.weight == after.weight) ? 1 : 0) << ','
                  << before.ht_hash << ',' << after.ht_hash << ','
                  << ((before.ht_hash == after.ht_hash) ? 1 : 0) << ','
                  << before.delta_len << ',' << after.delta_len << ','
                  << before.aux_hash << ',' << after.aux_hash << '\n';
    } else if (g_cur.kind == KIND_ASID_PROBE) {
        if (!core_and_caches_drained()) return;
        uint64_t va = g_cur.pos;
        uint64_t asid_mask = ((uint64_t)g_active_asid & 0xFFULL) << 48;
        uint64_t vpage_key = (va >> LOG2_PAGE_SIZE) | asid_mask;
        auto it = page_table.find(vpage_key);
        uint64_t ppage = (it != page_table.end()) ? it->second : 0;
        uint64_t pa = (ppage << LOG2_PAGE_SIZE) | (va & ((1ULL << LOG2_PAGE_SIZE) - 1));
        g_asid_csv << g_cur.seq << ',' << cyc << ',' << (int)g_active_asid << ','
                   << std::hex << va << ',' << vpage_key << ',' << ppage << ',' << pa << std::dec << '\n';
    }

    // Record sample latency if closing a probe checkpoint (C0=5, C1=6, CS4=4, S7 end=11 tag=1)
    bool is_probe_close = (g_cur.kind == KIND_CS4 || g_cur.kind == KIND_C0 || g_cur.kind == KIND_C1 ||
                           (g_cur.kind == KIND_S7 && g_cur.tag == 1));
    uint64_t reported_lat = UINT64_MAX;
    uint64_t r_l1 = UINT64_MAX, r_l2 = UINT64_MAX, r_llc = UINT64_MAX;
    if (is_probe_close && g_have_sample) {
        reported_lat = g_last_sample.latency;
        r_l1 = (g_last_sample.l1d_hit >= 0) ? (uint64_t)g_last_sample.l1d_hit : UINT64_MAX;
        r_l2 = (g_last_sample.l2_hit >= 0) ? (uint64_t)g_last_sample.l2_hit : UINT64_MAX;
        r_llc = (g_last_sample.llc_hit >= 0) ? (uint64_t)g_last_sample.llc_hit : UINT64_MAX;
        g_lat_csv << g_last_sample_id << ',' << g_cur.pos << ',' << g_cur.epoch << ','
                  << g_cur.kind << ',' << g_cur.tag << ',' << (int)g_active_asid << ','
                  << g_last_sample.start_cycle << ',' << g_last_sample.complete_cycle << ','
                  << g_last_sample.latency << ','
                  << g_last_sample.l1d_hit << ',' << g_last_sample.l2_hit << ',' << g_last_sample.llc_hit << '\n';
        g_have_sample = false;
    }

    MoiraiSnap snap = get_moirai_snap();
    g_cp_csv << g_cur.seq << ',' << g_cur.kind << ',' << g_cur.pos << ',' << g_cur.epoch << ','
             << g_cur.tag << ',' << (int)g_active_asid << ',' << cyc << ',' << ret << ','
             << snap.phase << ',' << snap.counter << ',' << snap.acc << ',' << snap.weight << ','
             << reported_lat << ',' << snap.loss_ema << '\n';

    P23State reply{};
    reply.seq = g_cur.seq;
    reply.phase = snap.phase;
    reply.counter = snap.counter;
    reply.acc = snap.acc;
    reply.weight = snap.weight;
    reply.cycle = cyc;
    reply.retired = ret;
    reply.last_latency = reported_lat;
    reply.last_l1 = r_l1;
    reply.last_l2 = r_l2;
    reply.last_llc = r_llc;
    reply.status = 0;
    reply.loss_ema = snap.loss_ema;
    write_reply(g_cur.seq, reply);

    if (g_cur.kind == KIND_END) {
        std::cout << "P23_COMPLETE seq=" << g_cur.seq << " cycle=" << cyc << " retired=" << ret << std::endl;
        fini();
        run_simulation = 0;
        g_has_cur = false;
        return;
    }

    g_next_seq++;
    if (!load_ready(g_next_seq, g_cur)) {
        std::fprintf(stderr, "[p23] timeout waiting for ready_%06llu.txt\n", (unsigned long long)g_next_seq);
        fini();
        std::exit(45);
    }
    g_trace_limit = g_cur.trace_records;
    g_cp_start_cycle = cyc;
    g_cp_start_retired = ret;
}

} // namespace p23
