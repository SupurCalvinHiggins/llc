#include <array>
#include <cassert>
#include <cstdint>
#include <limits>

#include "../inc/champsim_crc2.h"
#include "saturating_counter.h"

#define NUM_CORE 1
#define LLC_SETS NUM_CORE * 2048
#define LLC_WAYS 16

uint32_t lru[LLC_SETS][LLC_WAYS];

class MissPredictor {
    SaturatingCounter<3> m_misses;

   public:
    MissPredictor() : m_misses(0) {}
    MissPredictor(uint8_t misses) : m_misses(misses) {}
    void update(bool hit) {
        if (hit)
            --m_misses;
        else
            ++m_misses;
    }
    bool predict() { return m_misses >= 6; }
};

#define MISS_PREDICTORS_SIZE 4096
MissPredictor miss_predictors[MISS_PREDICTORS_SIZE];

class LRUPolicyPredictor {
    SaturatingCounter<10> m_lru_better{1 << 9};
    SaturatingCounter<5> m_random_mru{0};

    static constexpr std::array<uint16_t, 32> MRU{
        4,    12,   64,   166,  179,  259,  315,  366,  439,  500,  549,
        582,  599,  674,  741,  806,  903,  1106, 1141, 1223, 1304, 1350,
        1367, 1459, 1605, 1644, 1645, 1663, 1740, 1828, 1892, 1912};

    static constexpr std::array<uint16_t, 32> LRU{
        116,  136,  145,  157,  242,  409,  465,  515,  527,  544, 724,
        727,  757,  821,  843,  849,  866,  866,  884,  916,  928, 1175,
        1195, 1316, 1327, 1436, 1473, 1507, 1799, 1830, 1831, 1852};

    static bool is_mru_set(uint32_t set) {
        for (uint32_t i = 0; i < 32; ++i)
            if (MRU[i] == set) return true;
        return false;
    }

    static bool is_lru_set(uint32_t set) {
        for (uint32_t i = 0; i < 32; ++i)
            if (LRU[i] == set) return true;
        return false;
    }

   public:
    void update(bool hit, uint32_t set) {
        if (is_lru_set(set) && !hit) --m_lru_better;
        if (is_mru_set(set) && !hit) ++m_lru_better;
        if (!hit) {
            if (m_random_mru == m_random_mru.max()) {
                m_random_mru = 0;
            } else {
                ++m_random_mru;
            }
        }
    }
    bool predict(uint32_t set) const {
        if (is_lru_set(set)) return true;
        if (is_mru_set(set)) return false;
        if (m_random_mru == 0) return false;
        return m_lru_better >= 1 << 9;
    }
};

constexpr std::array<uint16_t, 32> LRUPolicyPredictor::MRU;
constexpr std::array<uint16_t, 32> LRUPolicyPredictor::LRU;

LRUPolicyPredictor lru_policy_predictor;

uint32_t hash32(uint32_t h) {
    h ^= (h >> 16);
    h *= 0x85ebca6b;
    h ^= (h >> 13);
    h *= 0xc2b2ae35;
    h ^= (h >> 16);
    return h;
}

void SetLRUIndex(uint32_t set, uint32_t way, uint32_t index) {
    assert(index < 16);
    auto old_gap = lru[set][way];
    auto new_gap = index;

    if (old_gap > new_gap) {
        for (uint32_t i = 0; i < LLC_WAYS; ++i)
            if (lru[set][i] < old_gap && lru[set][i] >= new_gap) lru[set][i]++;
    } else if (old_gap < new_gap) {
        for (uint32_t i = 0; i < LLC_WAYS; ++i)
            if (lru[set][i] > old_gap && lru[set][i] <= new_gap) lru[set][i]--;
    }

    lru[set][way] = index;

    uint16_t s = 0;
    for (uint32_t i = 0; i < LLC_WAYS; ++i) {
        assert(lru[set][i] < 16);
        s |= 1 << lru[set][i];
    }
    assert(s == std::numeric_limits<uint16_t>::max());
}

// initialize replacement state
void InitReplacementState() {
    cout << "Initialize LRU replacement state" << endl;

    for (int i = 0; i < LLC_SETS; i++) {
        for (int j = 0; j < LLC_WAYS; j++) {
            lru[i][j] = j;
        }
    }
}

// find replacement victim
// victim block's lru counter is 15 (LLC_WAYS - 1).
// return value should be 0 ~ 15 or 16 (bypass)
uint32_t GetVictimInSet(uint32_t cpu, uint32_t set, const BLOCK* current_set,
                        uint64_t PC, uint64_t paddr, uint32_t type) {
    auto& miss_predictor = miss_predictors[PC % MISS_PREDICTORS_SIZE];

    if (type != WRITEBACK && miss_predictor.predict()) return 16;

    for (int i = 0; i < LLC_WAYS; i++)
        if (lru[set][i] == (LLC_WAYS - 1)) return i;

    assert(false);
    return 0;
}

// called on every cache hit and cache fill
void UpdateReplacementState(uint32_t cpu, uint32_t set, uint32_t way,
                            uint64_t paddr, uint64_t PC, uint64_t victim_addr,
                            uint32_t type, uint8_t hit) {
    if (way == 16) return;
    assert(way >= 0 && way < 16 && "invalid way");

    // Update miss predictor.
    auto& miss_predictor = miss_predictors[PC % MISS_PREDICTORS_SIZE];
    miss_predictor.update(hit);

    // Update LRU state.
    lru_policy_predictor.update(hit, set);
    if (hit) {
        SetLRUIndex(set, way, 0);
    } else {
        SetLRUIndex(set, way, lru_policy_predictor.predict(set) ? 15 : 0);
    }
}

// use this function to print out your own stats on every heartbeat
void PrintStats_Heartbeat() {}

// use this function to print out your own stats at the end of simulation
void PrintStats() {}
