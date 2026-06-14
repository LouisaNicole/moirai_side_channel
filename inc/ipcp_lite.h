#ifndef IPCP_LITE_H
#define IPCP_LITE_H

/***************************************************************************
 * IPCP-Lite: Reduced-storage (~0.85 KB) version of IPCP L1 prefetcher.
 * Retains ALL original IPCP logic (CS, CPLX, Stream, MPKC) with smaller tables.
 *
 * Hardware budget:
 *   L1 IP Table: 128 x (4b tag + 6b offset + 7b stride + 1b valid + 2b conf
 *                        + 12b sig + 1b str_dir + 1b str_valid + 1b str_strength)
 *              = 128 x 35b = 4,480 bits
 *   L1 DPT:     128 x (7b delta + 2b conf) = 128 x 9b = 1,152 bits
 *   L1 GHB:     8 x 24b = 192 bits
 *   L2 Tracker: 32 x (5b tag + 1b valid + 3b type + 7b stride) = 32 x 16b = 512 bits
 *   Total: 6,336 bits = 0.77 KB (matches Moirai's hardware budget)
 ***************************************************************************/

#include "cache.h"
#include "prefetcher.h"

/* IPCP-Lite L1 constants */
#define IPCP_LITE_NUM_IP_TABLE_L1_ENTRIES  128
#define IPCP_LITE_NUM_IP_INDEX_BITS        7
#define IPCP_LITE_NUM_IP_TAG_BITS          4
#define IPCP_LITE_NUM_DPT_ENTRIES          128
#define IPCP_LITE_SIG_BITS                 12
#define IPCP_LITE_SIG_MASK                 0xFFF
#define IPCP_LITE_NUM_GHB_ENTRIES          8

#define IPCP_LITE_S_TYPE    1
#define IPCP_LITE_CS_TYPE   2
#define IPCP_LITE_CPLX_TYPE 3
#define IPCP_LITE_NL_TYPE   4

// #define IPCP_LITE_DEBUG_PRINT
#ifdef IPCP_LITE_DEBUG_PRINT
#define IPCP_LITE_DP(x) x
#else
#define IPCP_LITE_DP(x)
#endif

class IP_TABLE_L1_LITE
{
  public:
    uint64_t ip_tag;
    uint64_t last_page;
    uint64_t last_cl_offset;
    int64_t  last_stride;
    uint16_t ip_valid;
    int      conf;
    uint16_t signature;
    uint16_t str_dir;
    uint16_t str_valid;
    uint16_t str_strength;

    IP_TABLE_L1_LITE()
    {
        ip_tag = 0;
        last_page = 0;
        last_cl_offset = 0;
        last_stride = 0;
        ip_valid = 0;
        signature = 0;
        conf = 0;
        str_dir = 0;
        str_valid = 0;
        str_strength = 0;
    };
};

class DELTA_PRED_TABLE_LITE
{
public:
    int delta;
    int conf;

    DELTA_PRED_TABLE_LITE()
    {
        delta = 0;
        conf = 0;
    };
};

class IPCP_L1_LITE : public Prefetcher
{
public:
   CACHE *m_parent_cache;
   IP_TABLE_L1_LITE trackers_l1[NUM_CPUS][IPCP_LITE_NUM_IP_TABLE_L1_ENTRIES];
   DELTA_PRED_TABLE_LITE DPT_l1[NUM_CPUS][IPCP_LITE_NUM_DPT_ENTRIES];
   uint64_t ghb_l1[NUM_CPUS][IPCP_LITE_NUM_GHB_ENTRIES];
   uint64_t prev_cpu_cycle[NUM_CPUS];
   uint64_t num_misses[NUM_CPUS];
   float mpkc[NUM_CPUS] = {0};
   int spec_nl[NUM_CPUS] = {0};

private:
   void init_stats();
   void init_knobs();
   uint16_t update_sig_l1(uint16_t old_sig, int delta);
   uint16_t dpt_index(uint16_t signature);
   uint32_t encode_metadata(int stride, uint16_t type, int spec_nl);
   void check_for_stream_l1(int index, uint64_t cl_addr, uint8_t cpu);
   int update_conf(int stride, int pred_stride, int conf);

public:
   IPCP_L1_LITE(std::string type, CACHE *cache);
   ~IPCP_L1_LITE();
   void invoke_prefetcher(uint64_t pc, uint64_t address, uint8_t cache_hit, uint8_t type, std::vector<uint64_t> &pref_addr);
   void dump_stats();
   void print_config();
   void cache_fill(uint64_t addr, uint32_t set, uint32_t way, uint8_t prefetch, uint64_t evicted_addr);
};

#endif /* IPCP_LITE_H */
