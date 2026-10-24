#include "no_plus_minus.h"

// mimic bingo_plus behavior
// bingo_plus returns 0 on a miss and a core fraction message on a hit used for multi-core fairness dropping so im sending nothing
uint32_t no_plus_minus::prefetcher_cache_operate(champsim::address addr, champsim::address ip, uint8_t cache_hit, bool useful_prefetch, access_type type,
                                                 uint32_t metadata_in)
{
  return 0;
}

// same format as bingo_plus: eviction flag plus the evicted block number (bottom 30 bits)
uint32_t no_plus_minus::prefetcher_cache_fill(champsim::address addr, long set, long way, uint8_t prefetch, champsim::address evicted_addr,
                                              uint32_t metadata_in)
{
  if (evicted_addr == champsim::address{})
    return 0;
  return bingo_plus_module::BINGO_LLC_EVICT | static_cast<uint32_t>(champsim::block_number{evicted_addr}.to<uint64_t>() << 2);
}
