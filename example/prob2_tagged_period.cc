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

class PeriodPredictor {
    SaturatingCounter<4> m_period;
    SaturatingCounter<4> m_predicted_period;
    SaturatingCounter<3> m_correct;
    uint64_t m_tag;

   public:
    class Prediction {
        uint8_t m_value;
        bool m_has_value;

       public:
        Prediction() : m_value(0), m_has_value(false) {}
        Prediction(uint8_t value) : m_value(value), m_has_value(true) {}

        [[nodiscard]] uint8_t value() const {
            assert(m_has_value);
            return m_value;
        }
        [[nodiscard]] bool has_value() const { return m_has_value; }
    };

    void update(bool hit) {
        ++m_period;

        if (!hit) return;

        if (m_period == m_predicted_period) {
            ++m_correct;
        } else {
            m_correct = 0;
            m_predicted_period = m_period;
        }
        m_period = 0;
    }

    void update(bool hit, uint64_t tag) {
        if (tag != m_tag) {
            m_period = 0;
            m_predicted_period = 0;
            m_correct = 0;
            m_tag = tag;
            return;
        }
        update(hit);
    }

    Prediction predict(uint64_t tag) {
        if (m_correct != m_correct.max() ||
            m_predicted_period == m_predicted_period.min() ||
            m_predicted_period == m_predicted_period.max() || tag != m_tag)
            return {};
        return {m_predicted_period};
    }
};

#define ACCESS_PERIOD_PREDICTORS_SIZE 128
PeriodPredictor access_period_predictors[LLC_SETS]
                                        [ACCESS_PERIOD_PREDICTORS_SIZE];

#define PREFETCH_MISS_PREDICTORS_SIZE 4096
MissPredictor prefetch_miss_predictors[PREFETCH_MISS_PREDICTORS_SIZE];

uint32_t hash32(uint32_t h) {
    h ^= (h >> 16);
    h *= 0x85ebca6b;
    h ^= (h >> 13);
    h *= 0xc2b2ae35;
    h ^= (h >> 16);
    return h;
}

void SetLRUIndex(uint32_t set, uint32_t way, uint32_t index) {
    // need to create a gap at index
    // there is a gap at lru[set][way]
    // three cases:
    // 1. gap is too high. move everything between the old gap and the new gap
    // up.
    // 2. gap is too low. move everything between the old gap and the new gap
    // down.
    // 3. gap is correct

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

// bypassing: predict if block should be saved in cache (return 16)
// writeback: writeback must always be performed (type == WRITEBACK)
//
//

// if something is always missed, do not cache it
// if something is accessed every x, insert it so that it lasts exactly x
// if something is prefetched, the hit rate might be lower or higher
// if something is writeback, it might have long reuse latency
//
//
// no delta from prefetch seperation

// initialize replacement state
void InitReplacementState() {
    cout << "Initialize LRU replacement state" << endl;

    for (int i = 0; i < LLC_SETS; i++)
        for (int j = 0; j < LLC_WAYS; j++) lru[i][j] = j;

    for (int i = 0; i < PREFETCH_MISS_PREDICTORS_SIZE; ++i)
        prefetch_miss_predictors[i] = MissPredictor(3);
}

// find replacement victim
// victim block's lru counter is 15 (LLC_WAYS - 1).
// return value should be 0 ~ 15 or 16 (bypass)
uint32_t GetVictimInSet(uint32_t cpu, uint32_t set, const BLOCK* current_set,
                        uint64_t PC, uint64_t paddr, uint32_t type) {
    auto& miss_predictor =
        type == PREFETCH
            ? prefetch_miss_predictors[PC % PREFETCH_MISS_PREDICTORS_SIZE]
            : miss_predictors[PC % MISS_PREDICTORS_SIZE];
    // auto& miss_predictor = miss_predictors[PC % MISS_PREDICTORS_SIZE];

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
    // auto& miss_predictor = miss_predictors[PC % MISS_PREDICTORS_SIZE];
    auto& miss_predictor =
        type == PREFETCH
            ? prefetch_miss_predictors[PC % PREFETCH_MISS_PREDICTORS_SIZE]
            : miss_predictors[PC % MISS_PREDICTORS_SIZE];
    miss_predictor.update(hit);

    // Update access period.
    // NOTE: Block size is 64 bytes (8 words per block) so lower 6 bits are
    // index into a single block (2^6 = 64).
    auto tag = paddr >> 6;
    auto idx = tag % ACCESS_PERIOD_PREDICTORS_SIZE;
    auto& access_period_predictor = access_period_predictors[set][idx];
    // if (!hit)
    for (uint32_t i = 0; i < ACCESS_PERIOD_PREDICTORS_SIZE; ++i)
        if (i != idx) access_period_predictors[set][i].update(false);
    access_period_predictor.update(hit, tag);

    // Update replacement state.
    auto predicted_access_period = access_period_predictor.predict(tag);
    if (!predicted_access_period.has_value()) {
        SetLRUIndex(set, way, 0);
    } else {
        assert(LLC_WAYS - 1 >= predicted_access_period.value());
        SetLRUIndex(set, way, LLC_WAYS - predicted_access_period.value() - 1);
    }
}

// use this function to print out your own stats on every heartbeat
void PrintStats_Heartbeat() {}

// use this function to print out your own stats at the end of simulation
void PrintStats() {}
