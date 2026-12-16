#include "vberti_lite.h"

// Comparison functions for std::sort
static bool compare_greater_vblite_stride_t(vblite_stride_t a, vblite_stride_t b)
{
  if (a.rpl == VBLITE_L1 && b.rpl != VBLITE_L1) return 1;
  if (a.rpl != VBLITE_L1 && b.rpl == VBLITE_L1) return 0;
  if (a.rpl == VBLITE_L2 && b.rpl != VBLITE_L2) return 1;
  if (a.rpl != VBLITE_L2 && b.rpl == VBLITE_L2) return 0;
  if (a.rpl == VBLITE_L2R && b.rpl != VBLITE_L2R) return 1;
  if (a.rpl != VBLITE_L2R && b.rpl == VBLITE_L2R) return 0;
  if (std::abs(a.stride) < std::abs(b.stride)) return 1;
  return 0;
}

static bool compare_greater_vblite_stride_t_per(vblite_stride_t a, vblite_stride_t b)
{
    if (a.per > b.per) return 1;
    if (std::abs(a.stride) < std::abs(b.stride)) return 1;
    return 0;
}

// Constructor
VBERTI_LITE::VBERTI_LITE(std::string name, CACHE* cache) : Prefetcher(name), m_parent_cache(cache) {
    std::cout << "Initialized V-BERTI-Lite Prefetcher" << std::endl;
    std::cout << "Latency Table Size: " << LATENCY_TABLE_SIZE_LITE << std::endl;
    std::cout << "History Sets: " << HISTORY_TABLE_SET_LITE << std::endl;
    std::cout << "History Ways: " << HISTORY_TABLE_WAY_LITE << std::endl;
    std::cout << "BERTI Size: " << BERTI_TABLE_SIZE_LITE << std::endl;
    std::cout << "BERTI Stride Size: " << BERTI_TABLE_STRIDE_SIZE_LITE << std::endl;
    std::cout << "Shadow Cache: " << VBLITE_SHADOW_CACHE_SET << " sets x " << VBLITE_SHADOW_CACHE_WAY << " ways" << std::endl;

    for (int i = 0; i < NUM_CPUS; i++) {
        shadow_cache_init(i);
        latency_table_init(i);
        history_table_init(i);
    }
}

VBERTI_LITE::~VBERTI_LITE() {
    for (int i = 0; i < NUM_CPUS; i++) {
        for (auto const& [key, val] : vbertit[i]) {
            delete[] val->stride;
            delete val;
        }
    }
}

// Main prefetcher logic
void VBERTI_LITE::invoke_prefetcher(uint64_t ip, uint64_t addr, uint8_t cache_hit, uint8_t type, std::vector<uint64_t>& pref_addr) {
    uint32_t cpu = m_parent_cache->cpu;
    uint64_t line_addr = addr >> LOG2_BLOCK_SIZE;

    uint64_t hashed_ip = ((ip >> 1) ^ (ip >> 4)) & VBLITE_IP_MASK;

    if (!cache_hit) {
        latency_table_add(line_addr, hashed_ip, cpu, 1);
        history_table_add(hashed_ip, cpu, line_addr);
    } else if (cache_hit && shadow_cache_is_pf(cpu, line_addr)) {
        shadow_cache_pf(cpu, line_addr);
        uint64_t latency = shadow_cache_latency(cpu, line_addr);
        find_and_update(cpu, latency, hashed_ip, current_core_cycle[cpu] & VBLITE_TIME_MASK, line_addr);
        history_table_add(hashed_ip, cpu, line_addr);
    } else {
        shadow_cache_pf(cpu, line_addr);
    }

    vblite_stride_t stride[VBLITE_MAX_PF];
    for (int i = 0; i < VBLITE_MAX_PF; i++) {
        stride[i] = {};
    }

    if (!vberti_table_get(hashed_ip, cpu, stride)) return;

    for (int i = 0; i < VBLITE_MAX_PF_LAUNCH; i++) {
        if (stride[i].stride == 0) continue;

        uint64_t pf_addr = (line_addr + stride[i].stride) << LOG2_BLOCK_SIZE;

        if (!latency_table_get(pf_addr >> LOG2_BLOCK_SIZE, cpu)) {
            int fill_level = FILL_L1;
            float mshr_load = ((float)m_parent_cache->MSHR.SIZE / (float)m_parent_cache->MSHR_SIZE) * 100;

            if (stride[i].rpl == VBLITE_L1 && mshr_load < VBLITE_MSHR_LIMIT) {
                fill_level = FILL_L1;
            } else if (stride[i].rpl == VBLITE_L1 || stride[i].rpl == VBLITE_L2 || stride[i].rpl == VBLITE_L2R) {
                fill_level = FILL_L2;
            } else {
                continue;
            }

            m_parent_cache->prefetch_line(hashed_ip, addr, pf_addr, fill_level, 0);
        }
    }
}

// Cache fill handler
void VBERTI_LITE::cache_fill(uint64_t addr, uint32_t set, uint32_t way, uint8_t prefetch, uint64_t evicted_addr, uint32_t metadata_in) {
    uint32_t cpu = m_parent_cache->cpu;
    uint64_t line_addr = addr >> LOG2_BLOCK_SIZE;

    uint64_t tag = latency_table_get_ip(line_addr, cpu);
    uint64_t cycle = latency_table_get(line_addr, cpu);
    uint64_t latency = latency_table_del(line_addr, cpu);

    if (latency > VBLITE_LAT_MASK) latency = 0;

    shadow_cache_add(cpu, set % VBLITE_SHADOW_CACHE_SET, way % VBLITE_SHADOW_CACHE_WAY, line_addr, prefetch, latency);

    if (latency != 0 && !prefetch && tag != 0) {
        find_and_update(cpu, latency, tag, cycle, line_addr);
    }
}

// ---- Latency Table ----

void VBERTI_LITE::latency_table_init(uint32_t cpu) {
    for (uint32_t i = 0; i < LATENCY_TABLE_SIZE_LITE; i++) {
        latencyt[cpu][i] = {};
    }
}

uint8_t VBERTI_LITE::latency_table_add(uint64_t line_addr, uint64_t tag, uint32_t cpu, uint8_t pf, uint64_t cycle) {
    vblite_latency_table_t* free_entry = nullptr;
    for (uint32_t i = 0; i < LATENCY_TABLE_SIZE_LITE; i++) {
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
    return 0;
}

uint8_t VBERTI_LITE::latency_table_add(uint64_t line_addr, uint64_t tag, uint32_t cpu, uint8_t pf) {
    return latency_table_add(line_addr, tag, cpu, pf, current_core_cycle[cpu] & VBLITE_TIME_MASK);
}

uint64_t VBERTI_LITE::latency_table_del(uint64_t line_addr, uint32_t cpu) {
    for (uint32_t i = 0; i < LATENCY_TABLE_SIZE_LITE; i++) {
        if (latencyt[cpu][i].addr == line_addr) {
            uint64_t latency = (current_core_cycle[cpu] & VBLITE_TIME_MASK) - latencyt[cpu][i].time;
            latencyt[cpu][i] = {};
            return latency;
        }
    }
    return 0;
}

uint64_t VBERTI_LITE::latency_table_get(uint64_t line_addr, uint32_t cpu) {
    for (uint32_t i = 0; i < LATENCY_TABLE_SIZE_LITE; i++) {
        if (latencyt[cpu][i].addr == line_addr && latencyt[cpu][i].tag)
            return latencyt[cpu][i].time;
    }
    return 0;
}

uint64_t VBERTI_LITE::latency_table_get_ip(uint64_t line_addr, uint32_t cpu) {
    for (uint32_t i = 0; i < LATENCY_TABLE_SIZE_LITE; i++) {
        if (latencyt[cpu][i].addr == line_addr && latencyt[cpu][i].tag)
            return latencyt[cpu][i].tag;
    }
    return 0;
}

// ---- Shadow Cache ----

void VBERTI_LITE::shadow_cache_init(uint32_t cpu) {
    for (uint32_t i = 0; i < VBLITE_SHADOW_CACHE_SET; i++) {
        for (uint32_t ii = 0; ii < VBLITE_SHADOW_CACHE_WAY; ii++) {
            scache[cpu][i][ii] = {};
        }
    }
}

uint8_t VBERTI_LITE::shadow_cache_add(uint32_t cpu, uint32_t set, uint32_t way, uint64_t line_addr, uint8_t pf, uint64_t latency) {
    scache[cpu][set][way].addr = line_addr;
    scache[cpu][set][way].pf = pf;
    scache[cpu][set][way].lat = latency;
    return scache[cpu][set][way].pf;
}

uint8_t VBERTI_LITE::shadow_cache_pf(uint32_t cpu, uint64_t line_addr) {
    for (uint32_t i = 0; i < VBLITE_SHADOW_CACHE_SET; i++) {
        for (uint32_t ii = 0; ii < VBLITE_SHADOW_CACHE_WAY; ii++) {
            if (scache[cpu][i][ii].addr == line_addr) {
                scache[cpu][i][ii].pf = 0;
                return 1;
            }
        }
    }
    return 0;
}

uint8_t VBERTI_LITE::shadow_cache_is_pf(uint32_t cpu, uint64_t line_addr) {
    for (uint32_t i = 0; i < VBLITE_SHADOW_CACHE_SET; i++) {
        for (uint32_t ii = 0; ii < VBLITE_SHADOW_CACHE_WAY; ii++) {
            if (scache[cpu][i][ii].addr == line_addr) return scache[cpu][i][ii].pf;
        }
    }
    return 0;
}

uint8_t VBERTI_LITE::shadow_cache_latency(uint32_t cpu, uint64_t line_addr) {
    for (uint32_t i = 0; i < VBLITE_SHADOW_CACHE_SET; i++) {
        for (uint32_t ii = 0; ii < VBLITE_SHADOW_CACHE_WAY; ii++) {
            if (scache[cpu][i][ii].addr == line_addr) return scache[cpu][i][ii].lat;
        }
    }
    return 0;
}

// ---- History Table ----

void VBERTI_LITE::history_table_init(uint32_t cpu) {
    for (uint32_t i = 0; i < HISTORY_TABLE_SET_LITE; i++) {
        history_pointers[cpu][i] = historyt[cpu][i];
        for (uint32_t ii = 0; ii < HISTORY_TABLE_WAY_LITE; ii++) {
            historyt[cpu][i][ii] = {};
        }
    }
}

void VBERTI_LITE::history_table_add(uint64_t tag, uint32_t cpu, uint64_t addr) {
    uint16_t set = tag & TABLE_SET_MASK_LITE;
    addr &= VBLITE_ADDR_MASK;

    uint64_t cycle = current_core_cycle[cpu] & VBLITE_TIME_MASK;
    history_pointers[cpu][set]->tag = tag;
    history_pointers[cpu][set]->time = cycle;
    history_pointers[cpu][set]->addr = addr;

    if (history_pointers[cpu][set] == &historyt[cpu][set][HISTORY_TABLE_WAY_LITE - 1]) {
        history_pointers[cpu][set] = &historyt[cpu][set][0];
    } else {
        history_pointers[cpu][set]++;
    }
}

uint16_t VBERTI_LITE::history_table_get_aux(uint32_t cpu, uint32_t latency, uint64_t tag, uint64_t act_addr, uint64_t ip[HISTORY_TABLE_WAY_LITE], uint64_t addr[HISTORY_TABLE_WAY_LITE], uint64_t cycle) {
    uint16_t num_on_time = 0;
    uint16_t set = tag & TABLE_SET_MASK_LITE;

    if (cycle < latency) return num_on_time;
    cycle -= latency;

    vblite_history_table_t* pointer = history_pointers[cpu][set];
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
            pointer = &historyt[cpu][set][HISTORY_TABLE_WAY_LITE - 1];
        } else {
            pointer--;
        }
    } while (pointer != history_pointers[cpu][set]);

    return num_on_time;
}

uint16_t VBERTI_LITE::history_table_get(uint32_t cpu, uint32_t latency, uint64_t tag, uint64_t act_addr, uint64_t ip[HISTORY_TABLE_WAY_LITE], uint64_t addr[HISTORY_TABLE_WAY_LITE], uint64_t cycle) {
    act_addr &= VBLITE_ADDR_MASK;
    return history_table_get_aux(cpu, latency, tag, act_addr, ip, addr, cycle);
}

// ---- VBerti Table ----

void VBERTI_LITE::vberti_increase_conf_ip(uint64_t tag, uint32_t cpu) {
    if (vbertit[cpu].find(tag) == vbertit[cpu].end()) return;

    vblite_vberti_t* tmp = vbertit[cpu][tag];
    vblite_stride_t* aux = tmp->stride;
    tmp->conf += VBLITE_CONFIDENCE_INC;

    if (tmp->conf >= VBLITE_CONFIDENCE_MAX) {
        for (int i = 0; i < BERTI_TABLE_STRIDE_SIZE_LITE; i++) {
            float temp = (float)aux[i].conf / (float)tmp->conf;
            uint64_t aux_conf = (uint64_t)(temp * 100);
            if (aux_conf > VBLITE_CONFIDENCE_L1) aux[i].rpl = VBLITE_L1;
            else if (aux_conf > VBLITE_CONFIDENCE_L2) aux[i].rpl = VBLITE_L2;
            else if (aux_conf > VBLITE_CONFIDENCE_L2R) aux[i].rpl = VBLITE_L2R;
            else aux[i].rpl = VBLITE_R;
            aux[i].conf = 0;
        }
        tmp->conf = 0;
    }
}

void VBERTI_LITE::vberti_table_add(uint64_t tag, uint32_t cpu, int64_t stride) {
    if (vbertit[cpu].find(tag) == vbertit[cpu].end()) {
        if (vbertit_queue[cpu].size() >= BERTI_TABLE_SIZE_LITE) {
            uint64_t key = vbertit_queue[cpu].front();
            vblite_vberti_t* entry_to_delete = vbertit[cpu][key];
            delete[] entry_to_delete->stride;
            delete entry_to_delete;
            vbertit[cpu].erase(key);
            vbertit_queue[cpu].pop();
        }
        vbertit_queue[cpu].push(tag);

        vblite_vberti_t* tmp = new vblite_vberti_t;
        tmp->stride = new vblite_stride_t[BERTI_TABLE_STRIDE_SIZE_LITE]();
        tmp->conf = VBLITE_CONFIDENCE_INC;
        tmp->stride[0].stride = stride;
        tmp->stride[0].conf = VBLITE_CONFIDENCE_INIT;
        tmp->stride[0].rpl = VBLITE_R;
        vbertit[cpu].insert(make_pair(tag, tmp));
        return;
    }

    vblite_vberti_t* tmp = vbertit[cpu][tag];
    vblite_stride_t* aux = tmp->stride;

    for (int i = 0; i < BERTI_TABLE_STRIDE_SIZE_LITE; i++) {
        if (aux[i].stride == stride) {
            aux[i].conf += VBLITE_CONFIDENCE_INC;
            if (aux[i].conf > VBLITE_CONFIDENCE_MAX) aux[i].conf = VBLITE_CONFIDENCE_MAX;
            return;
        }
    }

    int dx_remove = -1;
    uint8_t min_conf = 255;

    for (int i = 0; i < BERTI_TABLE_STRIDE_SIZE_LITE; i++) {
        if (aux[i].rpl == VBLITE_R && aux[i].conf < min_conf) {
            min_conf = aux[i].conf;
            dx_remove = i;
        }
    }

    if (dx_remove == -1) {
        min_conf = 255;
        for (int i = 0; i < BERTI_TABLE_STRIDE_SIZE_LITE; i++) {
            if (aux[i].rpl == VBLITE_L2R && aux[i].conf < min_conf) {
                min_conf = aux[i].conf;
                dx_remove = i;
            }
        }
    }

    if (dx_remove != -1) {
        tmp->stride[dx_remove].stride = stride;
        tmp->stride[dx_remove].conf = VBLITE_CONFIDENCE_INIT;
        tmp->stride[dx_remove].rpl = VBLITE_R;
    }
}

uint8_t VBERTI_LITE::vberti_table_get(uint64_t tag, uint32_t cpu, vblite_stride_t res[VBLITE_MAX_PF]) {
    if (vbertit[cpu].find(tag) == vbertit[cpu].end()) return 0;

    vblite_vberti_t* tmp = vbertit[cpu][tag];
    vblite_stride_t* aux = tmp->stride;
    int dx = 0;

    for (int i = 0; i < BERTI_TABLE_STRIDE_SIZE_LITE && dx < VBLITE_MAX_PF; i++) {
        if (aux[i].stride != 0 && aux[i].rpl != VBLITE_R) {
            res[dx].stride = aux[i].stride;
            res[dx].rpl = aux[i].rpl;
            dx++;
        }
    }

    if (dx == 0 && tmp->conf >= VBLITE_LANZAR_INT) {
        for (int i = 0; i < BERTI_TABLE_STRIDE_SIZE_LITE && dx < VBLITE_MAX_PF; i++) {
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
        std::sort(res, res + dx, compare_greater_vblite_stride_t_per);

        for (int i = 0; i < dx; i++) {
            if (res[i].per > 80) res[i].rpl = VBLITE_L1;
            else if (res[i].per > 35) res[i].rpl = VBLITE_L2;
            else res[i].rpl = VBLITE_R;
        }
    }

    std::sort(res, res + dx, compare_greater_vblite_stride_t);
    return dx > 0;
}

void VBERTI_LITE::find_and_update(uint32_t cpu, uint64_t latency, uint64_t tag, uint64_t cycle, uint64_t line_addr) {
    uint64_t ip_hist[HISTORY_TABLE_WAY_LITE];
    uint64_t addr_hist[HISTORY_TABLE_WAY_LITE];

    uint16_t num_on_time = history_table_get(cpu, latency, tag, line_addr, ip_hist, addr_hist, cycle);

    if (num_on_time > 0) {
        vberti_increase_conf_ip(tag, cpu);
    }

    for (uint32_t i = 0; i < num_on_time; i++) {
        if (i >= VBLITE_MAX_HISTORY_IP) break;

        line_addr &= VBLITE_ADDR_MASK;
        int64_t stride = (int64_t)(line_addr - addr_hist[i]);

        if (stride != 0 && std::abs(stride) < (1 << VBLITE_STRIDE_MASK)) {
            vberti_table_add(ip_hist[i], cpu, stride);
        }
    }
}

void VBERTI_LITE::print_config()
{
    std::cout << "V-BERTI-Lite Config:" << std::endl;
    std::cout << "  Latency Table: " << LATENCY_TABLE_SIZE_LITE << " entries" << std::endl;
    std::cout << "  History Table: " << HISTORY_TABLE_SET_LITE << " sets x " << HISTORY_TABLE_WAY_LITE << " ways" << std::endl;
    std::cout << "  Berti Table: " << BERTI_TABLE_SIZE_LITE << " entries, " << BERTI_TABLE_STRIDE_SIZE_LITE << " strides each" << std::endl;
    std::cout << "  Shadow Cache: " << VBLITE_SHADOW_CACHE_SET << " sets x " << VBLITE_SHADOW_CACHE_WAY << " ways" << std::endl;
}
