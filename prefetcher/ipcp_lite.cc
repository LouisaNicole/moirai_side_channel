#include "ipcp_lite.h"

namespace knob
{

}

void IPCP_L1_LITE::init_knobs()
{

}

void IPCP_L1_LITE::init_stats()
{

}

IPCP_L1_LITE::IPCP_L1_LITE(string type, CACHE *cache) : Prefetcher(type), m_parent_cache(cache)
{
   init_knobs();
   init_stats();
   print_config();
}

IPCP_L1_LITE::~IPCP_L1_LITE()
{

}

void IPCP_L1_LITE::print_config()
{
   cout << "IPCP_LITE_AT_L1_CONFIG" << endl
   << "NUM_IP_TABLE_L1_ENTRIES " << IPCP_LITE_NUM_IP_TABLE_L1_ENTRIES << endl
   << "NUM_DPT_ENTRIES " << IPCP_LITE_NUM_DPT_ENTRIES << endl
   << "NUM_GHB_ENTRIES " << IPCP_LITE_NUM_GHB_ENTRIES << endl
   << "NUM_IP_INDEX_BITS " << IPCP_LITE_NUM_IP_INDEX_BITS << endl
   << "NUM_IP_TAG_BITS " << IPCP_LITE_NUM_IP_TAG_BITS << endl
   << "SIG_BITS " << IPCP_LITE_SIG_BITS << endl
   << "S_TYPE " << IPCP_LITE_S_TYPE << endl
   << "CS_TYPE " << IPCP_LITE_CS_TYPE << endl
   << "CPLX_TYPE " << IPCP_LITE_CPLX_TYPE << endl
   << "NL_TYPE " << IPCP_LITE_NL_TYPE << endl
   << endl;
}

/***************Updating the signature*************************************/
uint16_t IPCP_L1_LITE::update_sig_l1(uint16_t old_sig, int delta)
{
    uint16_t new_sig = 0;
    int sig_delta = 0;

// 7-bit sign magnitude form, since we need to track deltas from +63 to -63
    sig_delta = (delta < 0) ? (((-1) * delta) + (1 << 6)) : delta;
    new_sig = ((old_sig << 1) ^ sig_delta) & IPCP_LITE_SIG_MASK;

    return new_sig;
}

uint16_t IPCP_L1_LITE::dpt_index(uint16_t signature)
{
    return signature & (IPCP_LITE_NUM_DPT_ENTRIES - 1);
}

/****************Encoding the metadata***********************************/
uint32_t IPCP_L1_LITE::encode_metadata(int stride, uint16_t type, int spec_nl)
{
   uint32_t metadata = 0;

   // first encode stride in the last 8 bits of the metadata
   if(stride > 0)
       metadata = stride;
   else
       metadata = ((-1*stride) | 0b1000000);

   // encode the type of IP in the next 4 bits
   metadata = metadata | (type << 8);

   // encode the speculative NL bit in the next 1 bit
   metadata = metadata | (spec_nl << 12);

   return metadata;
}

/*********************Checking for a global stream (GS class)***************/

void IPCP_L1_LITE::check_for_stream_l1(int index, uint64_t cl_addr, uint8_t cpu)
{
   int pos_count=0, neg_count=0, count=0;
   uint64_t check_addr = cl_addr;

   // check for +ve stream
       for(int i=0; i<IPCP_LITE_NUM_GHB_ENTRIES; i++)
       {
           check_addr--;
           for(int j=0; j<IPCP_LITE_NUM_GHB_ENTRIES; j++)
               if(check_addr == ghb_l1[cpu][j])
               {
                   pos_count++;
                   break;
               }
       }

   check_addr = cl_addr;
   // check for -ve stream
       for(int i=0; i<IPCP_LITE_NUM_GHB_ENTRIES; i++)
       {
           check_addr++;
           for(int j=0; j<IPCP_LITE_NUM_GHB_ENTRIES; j++)
               if(check_addr == ghb_l1[cpu][j])
               {
                   neg_count++;
                   break;
               }
       }

       if(pos_count > neg_count){                                // stream direction is +ve
           trackers_l1[cpu][index].str_dir = 1;
           count = pos_count;
       }
       else{                                                     // stream direction is -ve
           trackers_l1[cpu][index].str_dir = 0;
           count = neg_count;
       }

   if(count > IPCP_LITE_NUM_GHB_ENTRIES/2)
   {                                // stream is detected
       trackers_l1[cpu][index].str_valid = 1;
       if(count >= (IPCP_LITE_NUM_GHB_ENTRIES*3)/4)              // stream is classified as strong
           trackers_l1[cpu][index].str_strength = 1;
   }
   else
   {
       if(trackers_l1[cpu][index].str_strength == 0)             // if identified as weak stream, we need to reset
           trackers_l1[cpu][index].str_valid = 0;
   }
}

/**************************Updating confidence for the CS class****************/
int IPCP_L1_LITE::update_conf(int stride, int pred_stride, int conf)
{
    if(stride == pred_stride){             // use 2-bit saturating counter for confidence
        conf++;
        if(conf > 3)
            conf = 3;
    } else {
        conf--;
        if(conf < 0)
            conf = 0;
    }

    return conf;
}

void IPCP_L1_LITE::invoke_prefetcher(uint64_t ip, uint64_t addr, uint8_t cache_hit, uint8_t type, std::vector<uint64_t> &pref_addr)
{
   uint32_t cpu = m_parent_cache->cpu;
   uint64_t curr_page = addr >> LOG2_PAGE_SIZE;
   uint64_t cl_addr = addr >> LOG2_BLOCK_SIZE;
   uint64_t cl_offset = (addr >> LOG2_BLOCK_SIZE) & 0x3F;
   uint16_t signature = 0, last_signature = 0;
   uint16_t signature_idx = 0, last_signature_idx = 0;
   int prefetch_degree = 0;
   int spec_nl_threshold = 0;
   int num_prefs = 0;
   uint32_t metadata=0;
   uint16_t ip_tag = (ip >> IPCP_LITE_NUM_IP_INDEX_BITS) & ((1 << IPCP_LITE_NUM_IP_TAG_BITS)-1);

   if(NUM_CPUS == 1){
       prefetch_degree = 3;
       spec_nl_threshold = 15;
   } else {                                    // tightening the degree and MPKC constraints for multi-core
       prefetch_degree = 2;
       spec_nl_threshold = 5;
   }

   // update miss counter
   if(cache_hit == 0)
       num_misses[cpu] += 1;

   // update spec nl bit when num misses crosses certain threshold
   if(num_misses[cpu] == 256){
       mpkc[cpu] = ((float) num_misses[cpu]/(current_core_cycle[cpu]-prev_cpu_cycle[cpu]))*1000;
       prev_cpu_cycle[cpu] = current_core_cycle[cpu];
       if(mpkc[cpu] > spec_nl_threshold)
           spec_nl[cpu] = 0;
       else
           spec_nl[cpu] = 1;
       num_misses[cpu] = 0;
   }

   // calculate the index bit
       int index = ip & ((1 << IPCP_LITE_NUM_IP_INDEX_BITS)-1);
       if(trackers_l1[cpu][index].ip_tag != ip_tag){               // new/conflict IP
           if(trackers_l1[cpu][index].ip_valid == 0){              // if valid bit is zero, update with latest IP info
           trackers_l1[cpu][index].ip_tag = ip_tag;
           trackers_l1[cpu][index].last_page = curr_page;
           trackers_l1[cpu][index].last_cl_offset = cl_offset;
           trackers_l1[cpu][index].last_stride = 0;
           trackers_l1[cpu][index].signature = 0;
           trackers_l1[cpu][index].conf = 0;
           trackers_l1[cpu][index].str_valid = 0;
           trackers_l1[cpu][index].str_strength = 0;
           trackers_l1[cpu][index].str_dir = 0;
           trackers_l1[cpu][index].ip_valid = 1;
       } else {                                                    // otherwise, reset valid bit and leave the previous IP as it is
           trackers_l1[cpu][index].ip_valid = 0;
       }

       // issue a next line prefetch upon encountering new IP
           uint64_t pf_address = ((addr>>LOG2_BLOCK_SIZE)+1) << LOG2_BLOCK_SIZE;
           metadata = encode_metadata(1, IPCP_LITE_NL_TYPE, spec_nl[cpu]);
           m_parent_cache->prefetch_line(ip, addr, pf_address, FILL_L1, metadata);
           return;
       }
       else {                                                     // if same IP encountered, set valid bit
           trackers_l1[cpu][index].ip_valid = 1;
       }


       // calculate the stride between the current address and the last address
       int64_t stride = 0;
       if (cl_offset > trackers_l1[cpu][index].last_cl_offset)
           stride = cl_offset - trackers_l1[cpu][index].last_cl_offset;
       else {
           stride = trackers_l1[cpu][index].last_cl_offset - cl_offset;
           stride *= -1;
       }

       // don't do anything if same address is seen twice in a row
       if (stride == 0)
           return;


   // page boundary learning
   if(curr_page != trackers_l1[cpu][index].last_page){
       if(stride < 0)
           stride += 64;
       else
           stride -= 64;
   }

   // update constant stride(CS) confidence
   trackers_l1[cpu][index].conf = update_conf(stride, trackers_l1[cpu][index].last_stride, trackers_l1[cpu][index].conf);

   // update CS only if confidence is zero
   if(trackers_l1[cpu][index].conf == 0)
       trackers_l1[cpu][index].last_stride = stride;

   last_signature = trackers_l1[cpu][index].signature;
   last_signature_idx = dpt_index(last_signature);
   // update complex stride(CPLX) confidence
   DPT_l1[cpu][last_signature_idx].conf = update_conf(stride, DPT_l1[cpu][last_signature_idx].delta, DPT_l1[cpu][last_signature_idx].conf);

   // update CPLX only if confidence is zero
   if(DPT_l1[cpu][last_signature_idx].conf == 0)
       DPT_l1[cpu][last_signature_idx].delta = stride;

   // calculate and update new signature in IP table
   signature = update_sig_l1(last_signature, stride);
   signature_idx = dpt_index(signature);
   trackers_l1[cpu][index].signature = signature;

   // check GHB for stream IP
   check_for_stream_l1(index, cl_addr, cpu);

   IPCP_LITE_DP(
   cout << ip << ", " << cache_hit << ", " << cl_addr << ", " << addr << ", " << stride << "; ";
   cout << last_signature<< ", "  << DPT_l1[cpu][last_signature_idx].delta<< ", "  << DPT_l1[cpu][last_signature_idx].conf << "; ";
   cout << trackers_l1[cpu][index].last_stride << ", " << stride << ", " << trackers_l1[cpu][index].conf << ", " << "; ";
   );

       if(trackers_l1[cpu][index].str_valid == 1){                         // stream IP
           // for stream, prefetch with twice the usual degree
               prefetch_degree = prefetch_degree*2;
           for (int i=0; i<prefetch_degree; i++) {
               uint64_t pf_address = 0;

               if(trackers_l1[cpu][index].str_dir == 1){                   // +ve stream
                   pf_address = (cl_addr + i + 1) << LOG2_BLOCK_SIZE;
                   metadata = encode_metadata(1, IPCP_LITE_S_TYPE, spec_nl[cpu]);
               }
               else{                                                       // -ve stream
                   pf_address = (cl_addr - i - 1) << LOG2_BLOCK_SIZE;
                   metadata = encode_metadata(-1, IPCP_LITE_S_TYPE, spec_nl[cpu]);
               }

               // Check if prefetch address is in same 4 KB page
               if ((pf_address >> LOG2_PAGE_SIZE) != (addr >> LOG2_PAGE_SIZE)){
                   break;
               }

               m_parent_cache->prefetch_line(ip, addr, pf_address, FILL_L1, metadata);
               num_prefs++;
               IPCP_LITE_DP(cout << "1, ");
               }

       } else if(trackers_l1[cpu][index].conf > 1 && trackers_l1[cpu][index].last_stride != 0){            // CS IP
           for (int i=0; i<prefetch_degree; i++) {
               uint64_t pf_address = (cl_addr + (trackers_l1[cpu][index].last_stride*(i+1))) << LOG2_BLOCK_SIZE;

               // Check if prefetch address is in same 4 KB page
               if ((pf_address >> LOG2_PAGE_SIZE) != (addr >> LOG2_PAGE_SIZE)){
                   break;
               }

               metadata = encode_metadata(trackers_l1[cpu][index].last_stride, IPCP_LITE_CS_TYPE, spec_nl[cpu]);
               m_parent_cache->prefetch_line(ip, addr, pf_address, FILL_L1, metadata);
               num_prefs++;
               IPCP_LITE_DP(cout << trackers_l1[cpu][index].last_stride << ", ");
           }
       } else if(DPT_l1[cpu][signature_idx].conf >= 0 && DPT_l1[cpu][signature_idx].delta != 0) {  // if conf>=0, continue looking for delta
           int pref_offset = 0,i=0;                                                        // CPLX IP
           for (i=0; i<prefetch_degree; i++) {
               int delta = DPT_l1[cpu][signature_idx].delta;
               int conf = DPT_l1[cpu][signature_idx].conf;
               pref_offset += delta;
               uint64_t pf_address = ((cl_addr + pref_offset) << LOG2_BLOCK_SIZE);

               // Check if prefetch address is in same 4 KB page
               if (((pf_address >> LOG2_PAGE_SIZE) != (addr >> LOG2_PAGE_SIZE)) ||
                       (conf == -1) ||
                       (delta == 0)){
                   // if new entry in DPT or delta is zero, break
                   break;
               }

               // we are not prefetching at L2 for CPLX type, so encode delta as 0
               metadata = encode_metadata(0, IPCP_LITE_CPLX_TYPE, spec_nl[cpu]);
               if(conf > 0){                                 // prefetch only when conf>0 for CPLX
                   m_parent_cache->prefetch_line(ip, addr, pf_address, FILL_L1, metadata);
                   num_prefs++;
                   IPCP_LITE_DP(cout << pref_offset << ", ");
               }
               signature = update_sig_l1(signature, delta);
               signature_idx = dpt_index(signature);
           }
       }

   // if no prefetches are issued till now, speculatively issue a next_line prefetch
   if(num_prefs == 0 && spec_nl[cpu] == 1){                                        // NL IP
       uint64_t pf_address = ((addr>>LOG2_BLOCK_SIZE)+1) << LOG2_BLOCK_SIZE;
       metadata = encode_metadata(1, IPCP_LITE_NL_TYPE, spec_nl[cpu]);
       m_parent_cache->prefetch_line(ip, addr, pf_address, FILL_L1, metadata);
       IPCP_LITE_DP(cout << "1, ");
   }

   IPCP_LITE_DP(cout << endl);

   // update the IP table entries
   trackers_l1[cpu][index].last_cl_offset = cl_offset;
   trackers_l1[cpu][index].last_page = curr_page;

   // update GHB
   // search for matching cl addr
   int ghb_index=0;
   for(ghb_index = 0; ghb_index < IPCP_LITE_NUM_GHB_ENTRIES; ghb_index++)
       if(cl_addr == ghb_l1[cpu][ghb_index])
           break;
   // only update the GHB upon finding a new cl address
   if(ghb_index == IPCP_LITE_NUM_GHB_ENTRIES){
   for(ghb_index=IPCP_LITE_NUM_GHB_ENTRIES-1; ghb_index>0; ghb_index--)
       ghb_l1[cpu][ghb_index] = ghb_l1[cpu][ghb_index-1];
   ghb_l1[cpu][0] = cl_addr;
   }

   return;
}

void IPCP_L1_LITE::cache_fill(uint64_t addr, uint32_t set, uint32_t way, uint8_t prefetch, uint64_t evicted_addr)
{

}

void IPCP_L1_LITE::dump_stats()
{

}
