#include "vberti.h"

// Comparison functions for std::sort can remain in the .cc file's scope
bool compare_greater_stride_t(stride_t a, stride_t b)
{
  if (a.rpl == L1 && b.rpl != L1) return 1;
  if (a.rpl != L1 && b.rpl == L1) return 0;
  if (a.rpl == L2 && b.rpl != L2) return 1;
  if (a.rpl != L2 && b.rpl == L2) return 0;
  if (a.rpl == L2R && b.rpl != L2R) return 1;
  if (a.rpl != L2R && b.rpl == L2R) return 0;
  if (std::abs(a.stride) < std::abs(b.stride)) return 1;
  return 0;
}

bool compare_greater_stride_t_per(stride_t a, stride_t b)
{
    if (a.per > b.per) return 1;
    if (std::abs(a.stride) < std::abs(b.stride)) return 1;
    return 0;
}

// Constructor: Initializes the prefetcher and its tables
VBERTI::VBERTI(std::string name, CACHE* cache) : Prefetcher(name), m_parent_cache(cache) {
    std::cout << "Initialized V-BERTI Prefetcher" << std::endl;
    std::cout << "History Sets: " << HISTORY_TABLE_SET << std::endl;
    std::cout << "History Ways: " << HISTORY_TABLE_WAY << std::endl;
    std::cout << "BERTI Size: " << BERTI_TABLE_SIZE << std::endl;
    std::cout << "BERTI Stride Size: " << BERTI_TABLE_STRIDE_SIZE << std::endl;

    for (int i = 0; i < NUM_CPUS; i++) {
        shadow_cache_init(i);
        latency_table_init(i);
        history_table_init(i);
    }
}

VBERTI::~VBERTI() {
    // Clean up dynamically allocated memory
    for (int i = 0; i < NUM_CPUS; i++) {
        for (auto const& [key, val] : vbertit[i]) {
            delete[] val->stride;
            delete val;
        }
    }
}

// Main prefetcher logic, adapted from l1d_prefetcher_operate
void VBERTI::invoke_prefetcher(uint64_t ip, uint64_t addr, uint8_t cache_hit, uint8_t type, std::vector<uint64_t>& pref_addr) {
    uint32_t cpu = m_parent_cache->cpu;
    uint64_t line_addr = addr >> LOG2_BLOCK_SIZE;

    // IP hashing from original code
    uint64_t hashed_ip = ((ip >> 1) ^ (ip >> 4)) & IP_MASK;

    if (!cache_hit) {
        latency_table_add(line_addr, hashed_ip, cpu, 1);
        history_table_add(hashed_ip, cpu, line_addr);
    } else if (cache_hit && shadow_cache_is_pf(cpu, line_addr)) {
        shadow_cache_pf(cpu, line_addr);
        uint64_t latency = shadow_cache_latency(cpu, line_addr);
        find_and_update(cpu, latency, hashed_ip, current_core_cycle[cpu] & TIME_MASK, line_addr);
        history_table_add(hashed_ip, cpu, line_addr);
    } else {
        shadow_cache_pf(cpu, line_addr);
    }

    stride_t stride[MAX_PF];
    for (int i = 0; i < MAX_PF; i++) {
        stride[i] = {}; // Initialize struct
    }
    // 将 uint8_t vberti_table_get(...) 的返回值存下来
    // uint8_t found_candidates = vberti_table_get(hashed_ip, cpu, stride);

    // // --- 添加第一个探针 ---
    // if (found_candidates) {
    //     std::cout << "[DEBUG] INVOKE_PREFETCHER for ip: " << std::hex << hashed_ip << std::dec << ". Found " << (int)found_candidates << " candidate(s)." << std::endl;
    //     for (int i = 0; i < MAX_PF; i++) {
    //         if (stride[i].stride != 0) {
    //             std::cout << "    -> Candidate " << i << ": stride=" << stride[i].stride << ", rpl=" << (int)stride[i].rpl << std::endl;
    //         }
    //     }
    // }
    if (!vberti_table_get(hashed_ip, cpu, stride)) return;

    for (int i = 0; i < MAX_PF_LAUNCH; i++) {
        if (stride[i].stride == 0) continue;

        uint64_t pf_addr = (line_addr + stride[i].stride) << LOG2_BLOCK_SIZE;

        if (!latency_table_get(pf_addr >> LOG2_BLOCK_SIZE, cpu)) {
            int fill_level = FILL_L1;
            float mshr_load = ((float)m_parent_cache->MSHR.SIZE / (float)m_parent_cache->MSHR_SIZE) * 100;

            if (stride[i].rpl == L1 && mshr_load < MSHR_LIMIT) {
                fill_level = FILL_L1;
            } else if (stride[i].rpl == L1 || stride[i].rpl == L2 || stride[i].rpl == L2R) {
                fill_level = FILL_L2;
            } else {
                continue; // Do not prefetch if rpl is R
            }
            // --- 添加第二个探针 ---
            // std::cout << "        --> Attempting to issue prefetch for addr: " << std::hex << pf_addr << std::dec << " with fill_level " << fill_level << std::endl;
            // --- 探针结束 ---
            m_parent_cache->prefetch_line(hashed_ip, addr, pf_addr, fill_level, 0); // metadata 0 as it's not used in this prefetcher
        }
    }
}

// Cache fill handler, adapted from l1d_prefetcher_cache_fill
void VBERTI::cache_fill(uint64_t addr, uint32_t set, uint32_t way, uint8_t prefetch, uint64_t evicted_addr, uint32_t metadata_in) {
    // cout << "VBERTI cache_fill called for addr: " << std::hex << addr << std::dec << ", set: " << set << ", way: " << way << ", prefetch: " << (int)prefetch << endl;
    uint32_t cpu = m_parent_cache->cpu;
    uint64_t line_addr = addr >> LOG2_BLOCK_SIZE;

    uint64_t tag = latency_table_get_ip(line_addr, cpu);
    uint64_t cycle = latency_table_get(line_addr, cpu);
    uint64_t latency = latency_table_del(line_addr, cpu);

    if (latency > LAT_MASK) latency = 0;

    shadow_cache_add(cpu, set, way, line_addr, prefetch, latency);

    if (latency != 0 && !prefetch && tag != 0) {
        find_and_update(cpu, latency, tag, cycle, line_addr);
    }
    // return metadata_in; // Return metadata as per the original function signature
}


// Implementations of all helper functions as class methods
// Note the use of VBERTI:: scope resolution operator and access to m_parent_cache

void VBERTI::latency_table_init(uint32_t cpu) {
    for (uint32_t i = 0; i < LATENCY_TABLE_SIZE; i++) {
        latencyt[cpu][i] = {};
    }
}

uint8_t VBERTI::latency_table_add(uint64_t line_addr, uint64_t tag, uint32_t cpu, uint8_t pf, uint64_t cycle) {
    latency_table_t* free_entry = nullptr;
    for (uint32_t i = 0; i < LATENCY_TABLE_SIZE; i++) {
        if (latencyt[cpu][i].addr == line_addr) {
            latencyt[cpu][i].time = cycle;
            latencyt[cpu][i].tag = tag;
            latencyt[cpu][i].pf = pf;
            return latencyt[cpu][i].pf;
        }
        if (latencyt[cpu][i].tag == 0 && free_entry == nullptr) {
            free_entry = &latencyt[cpu][i];
        }
    }

    if (free_entry != nullptr) {
        free_entry->addr = line_addr;
        free_entry->time = cycle;
        free_entry->tag = tag;
        free_entry->pf = pf;
        return free_entry->pf;
    }
    return 0; // Should not happen if LATENCY_TABLE_SIZE is adequate
}


uint8_t VBERTI::latency_table_add(uint64_t line_addr, uint64_t tag, uint32_t cpu, uint8_t pf) {
    return latency_table_add(line_addr, tag, cpu, pf, current_core_cycle[cpu] & TIME_MASK);
}

uint64_t VBERTI::latency_table_del(uint64_t line_addr, uint32_t cpu) {
    for (uint32_t i = 0; i < LATENCY_TABLE_SIZE; i++) {
        if (latencyt[cpu][i].addr == line_addr) {
            uint64_t latency = (current_core_cycle[cpu] & TIME_MASK) - latencyt[cpu][i].time;
            latencyt[cpu][i] = {}; // Clear the entry
            return latency;
        }
    }
    return 0;
}

uint64_t VBERTI::latency_table_get(uint64_t line_addr, uint32_t cpu) {
    for (uint32_t i = 0; i < LATENCY_TABLE_SIZE; i++) {
        if (latencyt[cpu][i].addr == line_addr && latencyt[cpu][i].tag)
            return latencyt[cpu][i].time;
    }
    return 0;
}


uint64_t VBERTI::latency_table_get_ip(uint64_t line_addr, uint32_t cpu) {
    for (uint32_t i = 0; i < LATENCY_TABLE_SIZE; i++) {
        if (latencyt[cpu][i].addr == line_addr && latencyt[cpu][i].tag)
            return latencyt[cpu][i].tag;
    }
    return 0;
}

void VBERTI::shadow_cache_init(uint32_t cpu) {
    for (uint8_t i = 0; i < L1D_SET; i++) {
        for (uint8_t ii = 0; ii < L1D_WAY; ii++) {
            scache[cpu][i][ii] = {};
        }
    }
}

uint8_t VBERTI::shadow_cache_add(uint32_t cpu, uint32_t set, uint32_t way, uint64_t line_addr, uint8_t pf, uint64_t latency) {
    scache[cpu][set][way].addr = line_addr;
    scache[cpu][set][way].pf = pf;
    scache[cpu][set][way].lat = latency;
    return scache[cpu][set][way].pf;
}

uint8_t VBERTI::shadow_cache_get(uint32_t cpu, uint64_t line_addr) {
    for (uint32_t i = 0; i < L1D_SET; i++) {
        for (uint32_t ii = 0; ii < L1D_WAY; ii++) {
            if (scache[cpu][i][ii].addr == line_addr) return 1;
        }
    }
    return 0;
}

uint8_t VBERTI::shadow_cache_pf(uint32_t cpu, uint64_t line_addr) {
    for (uint32_t i = 0; i < L1D_SET; i++) {
        for (uint32_t ii = 0; ii < L1D_WAY; ii++) {
            if (scache[cpu][i][ii].addr == line_addr) {
                scache[cpu][i][ii].pf = 0;
                return 1;
            }
        }
    }
    return 0;
}

uint8_t VBERTI::shadow_cache_is_pf(uint32_t cpu, uint64_t line_addr) {
    for (uint32_t i = 0; i < L1D_SET; i++) {
        for (uint32_t ii = 0; ii < L1D_WAY; ii++) {
            if (scache[cpu][i][ii].addr == line_addr) return scache[cpu][i][ii].pf;
        }
    }
    return 0;
}

uint8_t VBERTI::shadow_cache_latency(uint32_t cpu, uint64_t line_addr) {
    for (uint32_t i = 0; i < L1D_SET; i++) {
        for (uint32_t ii = 0; ii < L1D_WAY; ii++) {
            if (scache[cpu][i][ii].addr == line_addr) return scache[cpu][i][ii].lat;
        }
    }
    return 0;
}

void VBERTI::history_table_init(uint32_t cpu) {
    for (uint32_t i = 0; i < HISTORY_TABLE_SET; i++) {
        history_pointers[cpu][i] = historyt[cpu][i];
        for (uint32_t ii = 0; ii < HISTORY_TABLE_WAY; ii++) {
            historyt[cpu][i][ii] = {};
        }
    }
}

void VBERTI::history_table_add(uint64_t tag, uint32_t cpu, uint64_t addr) {
    uint16_t set = tag & TABLE_SET_MASK;
    addr &= ADDR_MASK;

    uint64_t cycle = current_core_cycle[cpu] & TIME_MASK;
    history_pointers[cpu][set]->tag = tag;
    history_pointers[cpu][set]->time = cycle;
    history_pointers[cpu][set]->addr = addr;

    if (history_pointers[cpu][set] == &historyt[cpu][set][HISTORY_TABLE_WAY - 1]) {
        history_pointers[cpu][set] = &historyt[cpu][set][0];
    } else {
        history_pointers[cpu][set]++;
    }
}

uint16_t VBERTI::history_table_get_aux(uint32_t cpu, uint32_t latency, uint64_t tag, uint64_t act_addr, uint64_t ip[HISTORY_TABLE_WAY], uint64_t addr[HISTORY_TABLE_WAY], uint64_t cycle) {
    uint16_t num_on_time = 0;
    uint16_t set = tag & TABLE_SET_MASK;

    if (cycle < latency) return num_on_time;
    cycle -= latency;

    history_table_t* pointer = history_pointers[cpu][set];
    do {
        if (pointer->tag == tag && pointer->time <= cycle) {
            if (pointer->addr == act_addr) return num_on_time;

            bool found = false;
            for (int i = 0; i < num_on_time; i++) {
                if (pointer->addr == addr[i]) found = true;
            }
            if(found) return num_on_time;


            ip[num_on_time] = pointer->tag;
            addr[num_on_time] = pointer->addr;
            num_on_time++;
        }

        if (pointer == historyt[cpu][set]) {
            pointer = &historyt[cpu][set][HISTORY_TABLE_WAY - 1];
        } else {
            pointer--;
        }
    } while (pointer != history_pointers[cpu][set]);

    return num_on_time;
}

uint16_t VBERTI::history_table_get(uint32_t cpu, uint32_t latency, uint64_t tag, uint64_t act_addr, uint64_t ip[HISTORY_TABLE_WAY], uint64_t addr[HISTORY_TABLE_WAY], uint64_t cycle) {
    act_addr &= ADDR_MASK;
    return history_table_get_aux(cpu, latency, tag, act_addr, ip, addr, cycle);
}

void VBERTI::vberti_increase_conf_ip(uint64_t tag, uint32_t cpu) {
    if (vbertit[cpu].find(tag) == vbertit[cpu].end()) return;

    vberti_t* tmp = vbertit[cpu][tag];
    stride_t* aux = tmp->stride;
    tmp->conf += CONFIDENCE_INC;

    if (tmp->conf >= CONFIDENCE_MAX) {
        for (int i = 0; i < BERTI_TABLE_STRIDE_SIZE; i++) {
            float temp = (float)aux[i].conf / (float)tmp->conf;
            uint64_t aux_conf = (uint64_t)(temp * 100);
            if (aux_conf > CONFIDENCE_L1) aux[i].rpl = L1;
            else if (aux_conf > CONFIDENCE_L2) aux[i].rpl = L2;
            else if (aux_conf > CONFIDENCE_L2R) aux[i].rpl = L2R;
            else aux[i].rpl = R;
            aux[i].conf = 0;
        }
        tmp->conf = 0;
    }
}

void VBERTI::vberti_table_add(uint64_t tag, uint32_t cpu, int64_t stride) {
  // std::cout << "    [DEBUG] VBERTI_TABLE_ADD: Adding stride " << stride << " for tag " << std::hex << tag << std::dec << std::endl;
    if (vbertit[cpu].find(tag) == vbertit[cpu].end()) {
        if (vbertit_queue[cpu].size() >= BERTI_TABLE_SIZE) {
            uint64_t key = vbertit_queue[cpu].front();
            vberti_t* entry_to_delete = vbertit[cpu][key];
            delete[] entry_to_delete->stride;
            delete entry_to_delete;
            vbertit[cpu].erase(key);
            vbertit_queue[cpu].pop();
        }
        vbertit_queue[cpu].push(tag);

        vberti_t* tmp = new vberti_t;
        tmp->stride = new stride_t[BERTI_TABLE_STRIDE_SIZE]();
        tmp->conf = CONFIDENCE_INC;
        tmp->stride[0].stride = stride;
        tmp->stride[0].conf = CONFIDENCE_INIT;
        tmp->stride[0].rpl = R;
        vbertit[cpu].insert(make_pair(tag, tmp));
        return;
    }

    vberti_t* tmp = vbertit[cpu][tag];
    stride_t* aux = tmp->stride;

    for (int i = 0; i < BERTI_TABLE_STRIDE_SIZE; i++) {
        if (aux[i].stride == stride) {
            aux[i].conf += CONFIDENCE_INC;
            if (aux[i].conf > CONFIDENCE_MAX) aux[i].conf = CONFIDENCE_MAX;
            return;
        }
    }

    int dx_remove = -1;
    uint8_t min_conf = 255;

    // Try to replace an entry with RPL=R
    for (int i = 0; i < BERTI_TABLE_STRIDE_SIZE; i++) {
        if (aux[i].rpl == R && aux[i].conf < min_conf) {
            min_conf = aux[i].conf;
            dx_remove = i;
        }
    }

    // If not found, try to replace an entry with RPL=L2R
    if (dx_remove == -1) {
        min_conf = 255;
        for (int i = 0; i < BERTI_TABLE_STRIDE_SIZE; i++) {
            if (aux[i].rpl == L2R && aux[i].conf < min_conf) {
                min_conf = aux[i].conf;
                dx_remove = i;
            }
        }
    }

    if (dx_remove != -1) {
        tmp->stride[dx_remove].stride = stride;
        tmp->stride[dx_remove].conf = CONFIDENCE_INIT;
        tmp->stride[dx_remove].rpl = R;
    }
}


uint8_t VBERTI::vberti_table_get(uint64_t tag, uint32_t cpu, stride_t res[MAX_PF]) {
    if (vbertit[cpu].find(tag) == vbertit[cpu].end()) return 0;

    vberti_t* tmp = vbertit[cpu][tag];
    stride_t* aux = tmp->stride;
    int dx = 0;

    for (int i = 0; i < BERTI_TABLE_STRIDE_SIZE && dx < MAX_PF; i++) {
        if (aux[i].stride != 0 && aux[i].rpl != R) {
            res[dx].stride = aux[i].stride;
            res[dx].rpl = aux[i].rpl;
            dx++;
        }
    }

    if (dx == 0 && tmp->conf >= LANZAR_INT) {
        for (int i = 0; i < BERTI_TABLE_STRIDE_SIZE && dx < MAX_PF; i++) {
            if (aux[i].stride != 0) {
                res[dx].stride = aux[i].stride;
                if (tmp->conf > 0) {
                    res[dx].per = (float)aux[i].conf / (float)tmp->conf * 100.0f;
                } else {
                    res[dx].per = 0;
                }
                dx++;
            }
        }
        std::sort(res, res + dx, compare_greater_stride_t_per);

        for (int i = 0; i < dx; i++) {
            if (res[i].per > 80) res[i].rpl = L1;
            else if (res[i].per > 35) res[i].rpl = L2;
            else res[i].rpl = R;
        }
    }

    std::sort(res, res + dx, compare_greater_stride_t);
    return dx > 0;
}

void VBERTI::find_and_update(uint32_t cpu, uint64_t latency, uint64_t tag, uint64_t cycle, uint64_t line_addr) {
    uint64_t ip_hist[HISTORY_TABLE_WAY];
    uint64_t addr_hist[HISTORY_TABLE_WAY];

    uint16_t num_on_time = history_table_get(cpu, latency, tag, line_addr, ip_hist, addr_hist, cycle);
    
    if (num_on_time > 0) {
        vberti_increase_conf_ip(tag, cpu);
    }

    for (uint32_t i = 0; i < num_on_time; i++) {
        if (i >= MAX_HISTORY_IP) break;

        line_addr &= ADDR_MASK;
        int64_t stride = (int64_t)(line_addr - addr_hist[i]);

        if (stride != 0 && std::abs(stride) < (1 << STRIDE_MASK)) {
            vberti_table_add(ip_hist[i], cpu, stride);
        }
    }
}


void VBERTI::print_config() 
{
    // 这个函数可以留空
}

void VBERTI::broadcast_bw(uint8_t bw_level) 
{
    // 这个函数可以留空
}

void VBERTI::broadcast_ipc(uint8_t ipc) 
{
    // 这个函数可以留空
}

void VBERTI::broadcast_acc(uint32_t acc_level) 
{
    // 这个函数可以留空
}