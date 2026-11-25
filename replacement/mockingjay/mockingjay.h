#ifndef REPLACEMENT_MOCKINGJAY_H
#define REPLACEMENT_MOCKINGJAY_H

#include <vector>
#include <unordered_map>
#include <stdlib.h>
using namespace std;

#include "cache.h"
#include "modules.h"

struct mockingjay : public champsim::modules::replacement {
  const long NUM_SET, NUM_WAY;

  const int LOG2_LLC_SET;
  // const int LOG2_LLC_SIZE;
  const int LOG2_SAMPLED_SETS;

  const int HISTORY;
  const int GRANULARITY;

  const int INF_RD;
  const int INF_ETR;
  const int MAX_RD;

  const int SAMPLED_CACHE_WAYS;
  const int LOG2_SAMPLED_CACHE_SETS;
  const int SAMPLED_CACHE_TAG_BITS;
  const int PC_SIGNATURE_BITS;
  const int TIMESTAMP_BITS;

  const double TEMP_DIFFERENCE;
  const double FLEXMIN_PENALTY;

  vector<vector<int>> etr; // etr[set][way]
  vector<int> etr_clock; // etr_clock[set]

  unordered_map<uint32_t, int> rdp;

  // toggles (default off)
  static bool env_on(const char* name) { const char* e = std::getenv(name); return e != nullptr && *e != '0'; }
  const bool mj_llconly = env_on("MJ_LLCONLY"); // prefetch signature also hashes the request's LLC-only bit (intern_->llc_only)
  const bool mj_ip0 = env_on("MJ_IP0");         // prefetch signature uses a constant instead of the triggering PC
  const bool mj_clean = env_on("MJ_CLEAN");     // among lines tied for the largest |ETR|, evict a clean one first

  vector<int> current_timestamp; // current_timestamp[set]

  struct SampledCacheLine {
      bool valid;
      uint64_t tag;
      uint64_t signature;
      int timestamp;
  };
  unordered_map<uint32_t, SampledCacheLine* > sampled_cache;

  mockingjay(CACHE* cache);

  void initialize_replacement();
  long find_victim(uint32_t, uint64_t, long, const champsim::cache_block*, champsim::address,
                   champsim::address, access_type);
  void update_replacement_state(uint32_t, long, long, champsim::address, champsim::address, champsim::address,
                                access_type, uint8_t);
  void replacement_cache_fill(uint32_t, long, long, champsim::address, champsim::address, champsim::address,
                              access_type);
  void on_hit_or_fill(uint32_t, long, long, champsim::address, champsim::address, champsim::address,
                      access_type, uint8_t);

  // use this function to print out your own stats at the end of simulation
  void replacement_final_stats() {}

  // --- helpers ---
  // lower 6 == upper 6
  bool is_sampled_set(int set) {
    int mask_length = LOG2_LLC_SET-LOG2_SAMPLED_SETS; // 12-6=6
    int mask = (1 << mask_length) - 1;
    return (set & mask) == ((set >> (LOG2_LLC_SET - mask_length)) & mask);
  }

  // copy as it is
  uint64_t CRC_HASH(uint64_t _blockAddress) {
    static const unsigned long long crcPolynomial = 3988292384ULL;
    unsigned long long _returnVal = _blockAddress;
    for (unsigned int i = 0; i < 3; i++)
      _returnVal = ((_returnVal & 1) == 1) ? ((_returnVal >> 1) ^ crcPolynomial) : (_returnVal >> 1);
    return _returnVal;
  }

  // same as the original, plus MJ_IP0 / MJ_LLCONLY for prefetches
  uint64_t get_pc_signature(uint64_t pc, bool hit, bool prefetch, uint32_t core) {
    if (prefetch && mj_ip0)
      // murmurhash2's constant
      pc = 0x5bd1e995u ^ (mj_llconly && intern_->llc_only);
    else if (prefetch && mj_llconly)
      pc = (pc << 1) | intern_->llc_only;
    if (NUM_CPUS == 1) {
      pc = pc << 1;
      if (hit) {
        pc = pc | 1;
      }
      pc = pc << 1;
      if (prefetch) {
        pc = pc | 1;
      }
      pc = CRC_HASH(pc);
      pc = (pc << (64 - PC_SIGNATURE_BITS)) >> (64 - PC_SIGNATURE_BITS);
    } else {
      pc = pc << 1;
      if (prefetch) {
        pc = pc | 1;
      }
      pc = pc << 2;
      pc = pc | core;
      pc = CRC_HASH(pc);
      pc = (pc << (64 - PC_SIGNATURE_BITS)) >> (64 - PC_SIGNATURE_BITS);
    }
    return pc;
  }
  
  // copy as it is; returns set index in SC
  // extracts lower LOG2_SAMPLED_CACHE_SETS + LOG2_LLC_SET bits; fits in uint32
  uint32_t get_sampled_cache_index(uint64_t full_addr) {
    full_addr = full_addr >> LOG2_BLOCK_SIZE;
    full_addr = (full_addr << (64 - (LOG2_SAMPLED_CACHE_SETS + LOG2_LLC_SET))) >> (64 - (LOG2_SAMPLED_CACHE_SETS + LOG2_LLC_SET));
    return full_addr;
  }

  // copy as it is; returns tag in SC
  // extracts top SAMPLED_CACHE_TAG_BITS bits (10) after discarding indexing bits; fits in uint64
  uint64_t get_sampled_cache_tag(uint64_t x) {
    x >>= LOG2_LLC_SET + LOG2_BLOCK_SIZE + LOG2_SAMPLED_CACHE_SETS;
    x = (x << (64 - SAMPLED_CACHE_TAG_BITS)) >> (64 - SAMPLED_CACHE_TAG_BITS);
    return x;
  }
  
  // copy as it is; returns way if found else -1
  int search_sampled_cache(uint64_t blockAddress, uint32_t set) {
    SampledCacheLine* sampled_set = sampled_cache[set];
    for (int way = 0; way < SAMPLED_CACHE_WAYS; way++) {
      if (sampled_set[way].valid && (sampled_set[way].tag == blockAddress)) {
        return way;
      }
    }
    return -1;
  }

  // copy as it is; if SC[set][way] valid, train towards INF_RD; hardcodes present ? min(prev+1, INF_RD) : INF_RD and setinvalid
  // TODO POLICY: may change later
  void detrain(uint32_t set, int way) {
    SampledCacheLine temp = sampled_cache[set][way];
    if (!temp.valid) {
      return;
    }

    if (rdp.count(temp.signature)) {
      rdp[temp.signature] = min(rdp[temp.signature] + 1, INF_RD);
    } else {
      rdp[temp.signature] = INF_RD;
    }
    sampled_cache[set][way].valid = false;
  }

  // copy as it is
  int temporal_difference(int init, int sample) {
    if (sample > init) {
      int diff = sample - init;
      diff = diff * TEMP_DIFFERENCE;
      diff = min(1, diff);
      return min(init + diff, INF_RD);
    } else if (sample < init) {
      int diff = init - sample;
      diff = diff * TEMP_DIFFERENCE;
      diff = min(1, diff);
      return max(init - diff, 0);
    } else {
      return init;
    }
  }

  // copy as it is
  int increment_timestamp(int input) {
    return (input + 1) % (1 << TIMESTAMP_BITS);
  }

  // copy as it is
  // TODO POLICY: might change
  int time_elapsed(int global, int local)
  {
    if (global >= local)
      return global - local;
    // handle once wrap around
    // TODO LOG: this is a hack, might fix it for logging
    return global + (1 << TIMESTAMP_BITS) - local;
  }

};

#endif