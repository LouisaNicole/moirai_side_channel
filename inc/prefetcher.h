#ifndef PREFETCHER_H
#define PREFETCHER_H

#include <string>
#include <vector>
#include <cstdint>
class Prefetcher
{
protected:
	std::string type;

public:
	Prefetcher(std::string _type) {type = _type;}
	~Prefetcher(){}
	std::string get_type() {return type;}
	virtual void invoke_prefetcher(uint64_t pc, uint64_t address, uint8_t cache_hit, uint8_t type, std::vector<uint64_t> &pref_addr) = 0;
	virtual void dump_stats() = 0;
	virtual void print_config() = 0;
	
	virtual void cache_fill(uint64_t addr, uint32_t set, uint32_t way, uint8_t prefetch, uint64_t evicted_addr, uint32_t metadata_in) {};
	virtual void broadcast_bw(uint8_t bw_level) {};
	virtual void broadcast_ipc(uint8_t ipc) {};
	virtual void broadcast_acc(uint32_t acc_level) {};
};

#endif /* PREFETCHER_H */
