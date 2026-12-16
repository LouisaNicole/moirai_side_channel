#ifndef MOIRAI_EXP1_CHECKPOINT_STUB_H
#define MOIRAI_EXP1_CHECKPOINT_STUB_H
#include <cstdint>
#include <string>
#include <vector>
class MoiraiPrefetcher;
class CaPNet;
class MoiraiExp1 {
public:
    MoiraiExp1(const char*, const CaPNet&) {}
    void access(const MoiraiPrefetcher&, uint64_t, uint64_t, uint8_t, uint8_t) {}
    void sample(const MoiraiPrefetcher&, const std::vector<float>&, float, float) {}
    void event(const MoiraiPrefetcher&, const char*, int = 0, float = 0.0f) {}
    void save(const MoiraiPrefetcher&) {}
};
#endif
