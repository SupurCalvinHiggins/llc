#include <cassert>

#include "../inc/champsim_crc2.h"
#include "saturating_counter.h"

#define NUM_CORE 1
#define LLC_SETS NUM_CORE * 2048
#define LLC_WAYS 16

bool lru[LLC_SETS][LLC_WAYS];

// initialize replacement state
void InitReplacementState() {
    cout << "Initialize LRU replacement state" << endl;

    for (int i = 0; i < LLC_SETS; i++)
        for (int j = 0; j < LLC_WAYS; j++) lru[i][j] = false;

    srand(0);
}

// find replacement victim
// victim block's lru counter is 15 (LLC_WAYS - 1).
// return value should be 0 ~ 15 or 16 (bypass)
uint32_t GetVictimInSet(uint32_t cpu, uint32_t set, const BLOCK *current_set,
                        uint64_t PC, uint64_t paddr, uint32_t type) {
    uint8_t zeroes[LLC_WAYS];
    uint32_t size = 0;

    for (int i = 0; i < LLC_WAYS; ++i)
        if (lru[set][i] == false) zeroes[size++] = i;

    if (size == 0) {
        for (int i = 0; i < LLC_WAYS; ++i) lru[set][i] = false;  // Changed.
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

    // lru[set][way] = hit;
    lru[set][way] = true;  // Changed.
}

// use this function to print out your own stats on every heartbeat
void PrintStats_Heartbeat() {}

// use this function to print out your own stats at the end of simulation
void PrintStats() {}
