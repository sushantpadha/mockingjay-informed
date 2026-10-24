#ifndef PREFETCHER_NO_PLUS_MINUS_H
#define PREFETCHER_NO_PLUS_MINUS_H

#include <cstdint>

#include "champsim.h"
#include "modules.h"

// an LLC "prefetcher" that never prefetches, only sends the LLC-eviction message that
// SPPAM (L2C) expects from the submission's bingo_plus, so SPPAM can keep its LLC region
// table up to date
// ! values from bingo/bingo_plus.h
namespace bingo_plus_module
{
static constexpr uint32_t BINGO_PROPORTION = 1;
static constexpr uint32_t BINGO_LLC_EVICT = 2;
} // namespace bingo_plus_module

class no_plus_minus : public champsim::modules::prefetcher
{
public:
  using prefetcher::prefetcher;

  uint32_t prefetcher_cache_operate(champsim::address addr, champsim::address ip, uint8_t cache_hit, bool useful_prefetch, access_type type,
                                    uint32_t metadata_in);
  uint32_t prefetcher_cache_fill(champsim::address addr, long set, long way, uint8_t prefetch, champsim::address evicted_addr, uint32_t metadata_in);
};

#endif
