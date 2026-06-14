#ifndef VBERTI_LITE_H
#define VBERTI_LITE_H

/***************************************************************************
 * VBerti-Lite: Reduced-storage version of VBerti prefetcher.
 * Preserves the original shadow-cache semantics with a much smaller shadow cache.
 * Reduced table sizes for all structures.
 *
 * Hardware budget:
 *   Latency Table:   16 x (24b addr + 10b tag + 16b time + 1b pf) = 816 bits
 *   History Table:   4x16 x (10b tag + 24b addr + 16b time) = 3,200 bits
 *   Berti Table:     12 IPs x (10b key + 4b conf + 6b total + 8x(4b conf + 7b stride + 2b rpl)) = 1,488 bits
 *   Shadow Cache:    4 x 4 x (24b addr + 12b lat + 1b pf) = 592 bits
 *   Queue + Pointers: ~100 bits
 *   Total: 6,212 bits = 0.76 KB
 ***************************************************************************/

#include <algorithm>
#include <cmath>
#include <map>
#include <queue>
#include <vector>

#include "cache.h"
#include "prefetcher.h"

/* VBerti-Lite size constants */
#define LATENCY_TABLE_SIZE_LITE    16
#define HISTORY_TABLE_SET_LITE     4
#define HISTORY_TABLE_WAY_LITE     16
#define TABLE_SET_MASK_LITE        0x3
#define BERTI_TABLE_SIZE_LITE      12
#define BERTI_TABLE_STRIDE_SIZE_LITE 8

/* Reuse original VBerti defines that don't conflict */
#define VBLITE_L1D_SET 64
#define VBLITE_L1D_WAY 12
#define VBLITE_MAX_HISTORY_IP  8
#define VBLITE_MAX_PF          16
#define VBLITE_MAX_PF_LAUNCH   12
#define VBLITE_STRIDE_MASK     12
#define VBLITE_IP_MASK         0x3FF
#define VBLITE_TIME_MASK       0xFFFF
#define VBLITE_LAT_MASK        0xFFF
#define VBLITE_ADDR_MASK       0xFFFFFF
#define VBLITE_CONFIDENCE_MAX  16
#define VBLITE_CONFIDENCE_INC  1
#define VBLITE_CONFIDENCE_INIT 1
#define VBLITE_CONFIDENCE_L1   65
#define VBLITE_CONFIDENCE_L2   50
#define VBLITE_CONFIDENCE_L2R  35
#define VBLITE_MSHR_LIMIT      70
#define VBLITE_R               0x0
#define VBLITE_L1              0x1
#define VBLITE_L2              0x2
#define VBLITE_L2R             0x3
#define VBLITE_LANZAR_INT      8
#define VBLITE_SHADOW_CACHE_SET 4
#define VBLITE_SHADOW_CACHE_WAY 4

/* Struct definitions */
typedef struct vblite_latency_table {
  uint64_t addr;
  uint64_t tag;
  uint64_t time;
  uint8_t pf;
} vblite_latency_table_t;

typedef struct vblite_history_table {
  uint64_t tag;
  uint64_t addr;
  uint64_t time;
} vblite_history_table_t;

typedef struct VBLiteStride {
  uint64_t conf;
  int64_t stride;
  uint8_t rpl;
  float per;
  VBLiteStride() : conf(0), stride(0), rpl(0), per(0){};
} vblite_stride_t;

typedef struct VBLiteBerti {
  vblite_stride_t* stride;
  uint64_t conf;
  uint64_t total_used;
} vblite_vberti_t;

typedef struct shadow_cache_lite {
  uint64_t addr;
  uint64_t lat;
  uint8_t pf;
} shadow_cache_lite_t;

class VBERTI_LITE : public Prefetcher {
private:
  CACHE* m_parent_cache;

  /* Data structures */
  vblite_latency_table_t latencyt[NUM_CPUS][LATENCY_TABLE_SIZE_LITE];
  vblite_history_table_t historyt[NUM_CPUS][HISTORY_TABLE_SET_LITE][HISTORY_TABLE_WAY_LITE];
  shadow_cache_lite_t scache[NUM_CPUS][VBLITE_SHADOW_CACHE_SET][VBLITE_SHADOW_CACHE_WAY];
  std::map<uint64_t, vblite_vberti_t*> vbertit[NUM_CPUS];
  std::queue<uint64_t> vbertit_queue[NUM_CPUS];
  vblite_history_table_t* history_pointers[NUM_CPUS][HISTORY_TABLE_SET_LITE];

  /* Helper functions */
  void latency_table_init(uint32_t cpu);
  uint8_t latency_table_add(uint64_t line_addr, uint64_t tag, uint32_t cpu, uint8_t pf);
  uint8_t latency_table_add(uint64_t line_addr, uint64_t tag, uint32_t cpu, uint8_t pf, uint64_t cycle);
  uint64_t latency_table_del(uint64_t line_addr, uint32_t cpu);
  uint64_t latency_table_get(uint64_t line_addr, uint32_t cpu);
  uint64_t latency_table_get_ip(uint64_t line_addr, uint32_t cpu);

  void shadow_cache_init(uint32_t cpu);
  uint8_t shadow_cache_add(uint32_t cpu, uint32_t set, uint32_t way, uint64_t line_addr, uint8_t pf, uint64_t latency);
  uint8_t shadow_cache_pf(uint32_t cpu, uint64_t line_addr);
  uint8_t shadow_cache_is_pf(uint32_t cpu, uint64_t line_addr);
  uint8_t shadow_cache_latency(uint32_t cpu, uint64_t line_addr);

  void history_table_init(uint32_t cpu);
  void history_table_add(uint64_t tag, uint32_t cpu, uint64_t addr);
  uint16_t history_table_get(uint32_t cpu, uint32_t latency, uint64_t tag, uint64_t act_addr, uint64_t ip[HISTORY_TABLE_WAY_LITE], uint64_t addr[HISTORY_TABLE_WAY_LITE], uint64_t cycle);
  uint16_t history_table_get_aux(uint32_t cpu, uint32_t latency, uint64_t tag, uint64_t act_addr, uint64_t ip[HISTORY_TABLE_WAY_LITE], uint64_t addr[HISTORY_TABLE_WAY_LITE], uint64_t cycle);

  void vberti_table_add(uint64_t tag, uint32_t cpu, int64_t stride);
  uint8_t vberti_table_get(uint64_t tag, uint32_t cpu, vblite_stride_t res[VBLITE_MAX_PF]);
  void vberti_increase_conf_ip(uint64_t tag, uint32_t cpu);

  void find_and_update(uint32_t cpu, uint64_t latency, uint64_t tag, uint64_t cycle, uint64_t line_addr);

public:
  VBERTI_LITE(std::string name, CACHE* cache);
  ~VBERTI_LITE();

  void invoke_prefetcher(uint64_t ip, uint64_t addr, uint8_t cache_hit, uint8_t type, std::vector<uint64_t>& pref_addr) override;
  void cache_fill(uint64_t addr, uint32_t set, uint32_t way, uint8_t prefetch, uint64_t evicted_addr, uint32_t metadata_in) override;
  void dump_stats() override {}

  void print_config() override;
  void broadcast_bw(uint8_t bw_level) override {};
  void broadcast_ipc(uint8_t ipc) override {};
  void broadcast_acc(uint32_t acc_level) override {};
};

#endif /* VBERTI_LITE_H */
