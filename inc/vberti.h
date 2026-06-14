#ifndef VBERTI_NEW_H
#define VBERTI_NEW_H

#include <algorithm>
#include <cmath>
#include <map>
#include <queue>
#include <vector>

#include "cache.h"
#include "prefetcher.h"
#include "vberti_size.h" // Original size definitions, remains unchanged

// vBerti defines
#define LATENCY_TABLE_SIZE (32)
#define L1D_SET 64
#define L1D_WAY 12
#define MAX_HISTORY_IP (8)
#define MAX_PF (16)
#define MAX_PF_LAUNCH (12)
#define STRIDE_MASK (12)
#define IP_MASK (0x3FF)
#define TIME_MASK (0xFFFF)
#define LAT_MASK (0xFFF)
#define ADDR_MASK (0xFFFFFF)
#define CONFIDENCE_MAX (16)
#define CONFIDENCE_INC (1)
#define CONFIDENCE_INIT (1)
#define CONFIDENCE_L1 (65)
#define CONFIDENCE_L2 (50)
#define CONFIDENCE_L2R (35)
#define MSHR_LIMIT (70)
#define R (0x0)
#define L1 (0x1)
#define L2 (0x2)
#define L2R (0x3)
#define LANZAR_INT 8

// Struct definitions from the original code
typedef struct latency_table {
  uint64_t addr;
  uint64_t tag;
  uint64_t time;
  uint8_t pf;
} latency_table_t;

typedef struct history_table {
  uint64_t tag;
  uint64_t addr;
  uint64_t time;
} history_table_t;

typedef struct Stride {
  uint64_t conf;
  int64_t stride;
  uint8_t rpl;
  float per;
  Stride() : conf(0), stride(0), rpl(0), per(0){};
} stride_t;

typedef struct VBerti {
  stride_t* stride;
  uint64_t conf;
  uint64_t total_used;
} vberti_t;

typedef struct shadow_cache {
  uint64_t addr;
  uint64_t lat;
  uint8_t pf;
} shadow_cache_t;

class VBERTI : public Prefetcher {
private:
  CACHE* m_parent_cache;

  // Data structures moved from global scope to class members
  latency_table_t latencyt[NUM_CPUS][LATENCY_TABLE_SIZE];
  history_table_t historyt[NUM_CPUS][HISTORY_TABLE_SET][HISTORY_TABLE_WAY];
  shadow_cache_t scache[NUM_CPUS][L1D_SET][L1D_WAY];
  std::map<uint64_t, vberti_t*> vbertit[NUM_CPUS];
  std::queue<uint64_t> vbertit_queue[NUM_CPUS];
  history_table_t* history_pointers[NUM_CPUS][HISTORY_TABLE_SET];

  // Helper functions moved to be private class methods
  void latency_table_init(uint32_t cpu);
  uint8_t latency_table_add(uint64_t line_addr, uint64_t tag, uint32_t cpu, uint8_t pf);
  uint8_t latency_table_add(uint64_t line_addr, uint64_t tag, uint32_t cpu, uint8_t pf, uint64_t cycle);
  uint64_t latency_table_del(uint64_t line_addr, uint32_t cpu);
  uint64_t latency_table_get(uint64_t line_addr, uint32_t cpu);
  uint64_t latency_table_get_ip(uint64_t line_addr, uint32_t cpu);

  void shadow_cache_init(uint32_t cpu);
  uint8_t shadow_cache_add(uint32_t cpu, uint32_t set, uint32_t way, uint64_t line_addr, uint8_t pf, uint64_t latency);
  uint8_t shadow_cache_get(uint32_t cpu, uint64_t line_addr);
  uint8_t shadow_cache_pf(uint32_t cpu, uint64_t line_addr);
  uint8_t shadow_cache_is_pf(uint32_t cpu, uint64_t line_addr);
  uint8_t shadow_cache_latency(uint32_t cpu, uint64_t line_addr);

  void history_table_init(uint32_t cpu);
  void history_table_add(uint64_t tag, uint32_t cpu, uint64_t addr);
  uint16_t history_table_get(uint32_t cpu, uint32_t latency, uint64_t tag, uint64_t act_addr, uint64_t ip[HISTORY_TABLE_WAY], uint64_t addr[HISTORY_TABLE_WAY], uint64_t cycle);
  uint16_t history_table_get_aux(uint32_t cpu, uint32_t latency, uint64_t tag, uint64_t act_addr, uint64_t ip[HISTORY_TABLE_WAY], uint64_t addr[HISTORY_TABLE_WAY], uint64_t cycle);

  void vberti_table_add(uint64_t tag, uint32_t cpu, int64_t stride);
  uint8_t vberti_table_get(uint64_t tag, uint32_t cpu, stride_t res[MAX_PF]);
  void vberti_increase_conf_ip(uint64_t tag, uint32_t cpu);

  void find_and_update(uint32_t cpu, uint64_t latency, uint64_t tag, uint64_t cycle, uint64_t line_addr);

public:
  VBERTI(std::string name, CACHE* cache);
  ~VBERTI();

  // Required prefetcher methods
  void invoke_prefetcher(uint64_t ip, uint64_t addr, uint8_t cache_hit, uint8_t type, std::vector<uint64_t>& pref_addr) override;
  void cache_fill(uint64_t addr, uint32_t set, uint32_t way, uint8_t prefetch, uint64_t evicted_addr, uint32_t metadata_in) override;
  void dump_stats() override {} // Can be implemented if needed

  void print_config() override;
  void broadcast_bw(uint8_t bw_level) override; ;
  void broadcast_ipc(uint8_t ipc) override;
  void broadcast_acc(uint32_t acc_level) override;
};

#endif