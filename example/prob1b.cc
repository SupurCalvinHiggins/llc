#include <cassert>

#include "../inc/champsim_crc2.h"
#include "saturating_counter.h"

#define NUM_CORE 1
#define LLC_SETS NUM_CORE * 2048
#define LLC_WAYS 16

uint32_t lru[LLC_SETS][LLC_WAYS];

#define BYPASS_ENTRIES 4096
SaturatingCounter<3> bypass[BYPASS_ENTRIES];

// bypassing: predict if block should be saved in cache (return 16)
// writeback: writeback must always be performed (type == WRITEBACK)
//

// initialize replacement state
void InitReplacementState() {
    cout << "Initialize LRU replacement state" << endl;

    for (int i = 0; i < LLC_SETS; i++)
        for (int j = 0; j < LLC_WAYS; j++) lru[i][j] = j;

    srand(0);
}

// find replacement victim
// victim block's lru counter is 15 (LLC_WAYS - 1).
// return value should be 0 ~ 15 or 16 (bypass)
uint32_t GetVictimInSet(uint32_t cpu, uint32_t set, const BLOCK *current_set,
                        uint64_t PC, uint64_t paddr, uint32_t type) {
    const auto bypass_idx = PC % BYPASS_ENTRIES;
    if (type != WRITEBACK && bypass[bypass_idx] >= 5) {
        const auto r = rand() % 10;
        if ((bypass[bypass_idx] == 5 && r < 3) ||
            (bypass[bypass_idx] == 6 && r < 8) || bypass[bypass_idx] == 7)
            return 16;
    }

    for (int i = 0; i < LLC_WAYS; i++)
        if (lru[set][i] == (LLC_WAYS - 1)) return i;

    return 0;
}

// called on every cache hit and cache fill
void UpdateReplacementState(uint32_t cpu, uint32_t set, uint32_t way,
                            uint64_t paddr, uint64_t PC, uint64_t victim_addr,
                            uint32_t type, uint8_t hit) {
    if (way == 16) return;

    const auto bypass_idx = PC % BYPASS_ENTRIES;
    if (hit)
        --bypass[bypass_idx];
    else
        ++bypass[bypass_idx];

    assert(way >= 0 && way < 16 && "invalid way");

    // update lru replacement state
    for (uint32_t i = 0; i < LLC_WAYS; i++) {
        if (lru[set][i] < lru[set][way]) {
            lru[set][i]++;

            if (lru[set][i] == LLC_WAYS) assert(0);
        }
    }
    lru[set][way] = 0;  // promote to the MRU position
}

// use this function to print out your own stats on every heartbeat
void PrintStats_Heartbeat() {}

// use this function to print out your own stats at the end of simulation
void PrintStats() {}
