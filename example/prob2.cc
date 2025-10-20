#include <cassert>

#include "../inc/champsim_crc2.h"
#include "saturating_counter.h"

#define NUM_CORE 1
#define LLC_SETS NUM_CORE * 2048
#define LLC_WAYS 16

#define LRU_MERGED 2
uint16_t lru[LLC_SETS];

class MissPredictor {
    SaturatingCounter<3> m_misses;

   public:
    MissPredictor() : m_misses(0) {}
    MissPredictor(uint8_t misses) : m_misses(misses) {}

    void update(bool hit) noexcept {
        if (hit)
            --m_misses;
        else
            ++m_misses;
    }

    [[nodiscard]] bool predict() const noexcept {
        const auto r = rand() % 10;
        return (m_misses == 5 && r < 1) || (m_misses == 6 && r < 3) ||
               m_misses == 7;
    }
};

#define MISS_PREDICTORS_SIZE 682
MissPredictor miss_predictors[MISS_PREDICTORS_SIZE];

// initialize replacement state
void InitReplacementState() {
    cout << "Initialize LRU replacement state" << endl;

    for (int i = 0; i < LLC_SETS; i++) lru[i] = 0;

    srand(0);
}

// find replacement victim
// victim block's lru counter is 15 (LLC_WAYS - 1).
// return value should be 0 ~ 15 or 16 (bypass)
uint32_t GetVictimInSet(uint32_t cpu, uint32_t set, const BLOCK* current_set,
                        uint64_t PC, uint64_t paddr, uint32_t type) {
    const auto& miss_predictor = miss_predictors[PC % MISS_PREDICTORS_SIZE];
    if (type != WRITEBACK && miss_predictor.predict()) return 16;

    uint8_t zeroes[LLC_WAYS];
    uint32_t size = 0;

    for (int i = 0; i < LLC_WAYS - LRU_MERGED; ++i)
        if ((lru[set] & (1 << i)) == 0) zeroes[size++] = i;

    for (int i = LLC_WAYS - LRU_MERGED; i < LLC_WAYS; i += 2) {
        if ((lru[set] & (1 << i)) == 0) {
            zeroes[size++] = i;
            zeroes[size++] = i + 1;
        }
    }

    if (size == 0) {
        lru[set] = 0;
        return rand() % 16;
    }

    return zeroes[rand() % size];
}

// called on every cache hit and cache fill
void UpdateReplacementState(uint32_t cpu, uint32_t set, uint32_t way,
                            uint64_t paddr, uint64_t PC, uint64_t victim_addr,
                            uint32_t type, uint8_t hit) {
    if (way == 16) return;
    assert(way >= 0 && way < 16 && "invalid way");

    auto& miss_predictor = miss_predictors[PC % MISS_PREDICTORS_SIZE];
    miss_predictor.update(hit);

    if (way < LLC_WAYS - LRU_MERGED) {
        lru[set] |= 1 << way;
    } else {
        uint32_t offset = (way - (LLC_WAYS - LRU_MERGED)) / 2;
        lru[set] |= 1 << (LLC_WAYS - LRU_MERGED + offset);
    }
}

// use this function to print out your own stats on every heartbeat
void PrintStats_Heartbeat() {}

// use this function to print out your own stats at the end of simulation
void PrintStats() {}
