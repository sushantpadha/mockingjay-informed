#include "mockingjay.h"

#include <algorithm>
#include <cassert>
#include <cstdio>
#include <cstdlib>
#include <random>
#include <set>
#include <utility>

#include "champsim.h"
#include "pf_snap.h"

// ! diag MJ_DIAG=1 (environment) prints per-access-type counters at exit (after warmup)
static const bool mj_diag = [] {
  const char* env = std::getenv("MJ_DIAG");
  return env != nullptr && *env != '0';
}();

struct mj_diag_counters {
  uint64_t hits[4]{}, fills[4]{}, bypasses[4]{}, unknown_sig_fills[4]{}; // by access type: LOAD, RFO, PREFETCH, WRITE
  std::set<uint64_t> signatures[4];
  size_t rdp_entries = 0;

  ~mj_diag_counters()
  {
    if (!mj_diag)
      return;
    const char* names[4] = {"LOAD", "RFO", "PREFETCH", "WRITE"};
    for (int t = 0; t < 4; t++)
      fprintf(stderr, "MJDIAG %-8s hits=%lu fills=%lu bypass=%lu unknown_sig_fills=%lu distinct_sigs=%zu\n", names[t], hits[t], fills[t], bypasses[t],
              unknown_sig_fills[t], signatures[t].size());
    fprintf(stderr, "MJDIAG rdp_entries=%zu\n", rdp_entries);
  }
};
static mj_diag_counters diag;

// ! 3MB, 12-way, 4096-set LLC for DPC4
// ! nwd = not well defined in DPC4 LLC
// ! hc  = i hard coded based on the numbers above / paper

mockingjay::mockingjay(CACHE* cache) : replacement(cache),
 NUM_SET(cache->NUM_SET),
 NUM_WAY(cache->NUM_WAY),
 LOG2_LLC_SET(log2(NUM_SET)),  // 12
//  LOG2_LLC_SIZE(LOG2_LLC_SET + log2(NUM_WAY) + LOG2_BLOCK_SIZE), // ! nwd
 LOG2_SAMPLED_SETS(6), // ! hc : in original its 5 or 1/64 of all sets; same fraction kept
 HISTORY(8),
 GRANULARITY(8),
 INF_RD(NUM_WAY * HISTORY - 1), // ! becomes 12*8-1 = 95 here (was 127)
 INF_ETR((NUM_WAY * HISTORY / GRANULARITY) - 1), // ! becomes 11 here (was 15)
 MAX_RD(79),     // ! hc 95-16 = 79 here (was 127-22 = 105 ; same ratio)
 SAMPLED_CACHE_WAYS(5),
 LOG2_SAMPLED_CACHE_SETS(4),
 SAMPLED_CACHE_TAG_BITS(10),  // ! hc same as paper
 PC_SIGNATURE_BITS(11), // ! hc same as paper
 TIMESTAMP_BITS(8),
 TEMP_DIFFERENCE(1.0/16.0), 
 FLEXMIN_PENALTY(2.0 - log2(NUM_CPUS)/4.0)
{
  etr.assign(NUM_SET, vector<int>(NUM_WAY));
  etr_clock.assign(NUM_SET, GRANULARITY);
  current_timestamp.assign(NUM_SET, 0);
  
  for(uint32_t set = 0; set < NUM_SET; set++) {
    if (is_sampled_set(set)) {
      int modifier = 1 << LOG2_LLC_SET;
      int limit = 1 << LOG2_SAMPLED_CACHE_SETS;
      for (int i = 0; i < limit; i++) {
        sampled_cache[set + modifier*i] = new SampledCacheLine[SAMPLED_CACHE_WAYS]();
      }
    }
  }
  
  // open log path+ heaer
  if (pf_snap::on()) {
    log = fopen(pf_snap::path, "w");
    if (!log)
      throw std::runtime_error{std::string{"cannot open MJ_LOG file "} + pf_snap::path};
    log_t.assign(NUM_SET, 0);
    fmt::print(log, "kind,cycle,t,set,way,line_addr,type,hit,pc,victim_addr,mj_sig,mj_rdp,mj_etr_assigned,pf_snap,pf_issue_snap\n");
  }
}

// called on every cache tag lookup
// old: uint32_t cpu, uint64_t instr_id, uint32_t set, const BLOCK* current_set
//      uint64_t pc, uint64_t full_addr, uint32_t type
// new: uint32_t triggering_cpu, long set, long way, champsim::address full_addr, champsim::address ip
//      champsim::address victim_addr, access_type type, uint8_t hit

// ChampSim calls this on every lookup, hits and misses (because replacement_cache_fill exists)
void mockingjay::update_replacement_state(uint32_t triggering_cpu, long set, long way, champsim::address full_addr, champsim::address ip, champsim::address victim_addr, access_type type, uint8_t hit)
{
  // TODO POLICY : can I avoid filling MSHR/RQ for obviously bypassed fills?
  if (hit)
    on_hit_or_fill(triggering_cpu, set, way, full_addr, ip, victim_addr, type, 1);
  log_row('A', triggering_cpu, set, way, full_addr, ip, victim_addr, type, hit); // add4
}

// ! this is needed to track fills
void mockingjay::replacement_cache_fill(uint32_t triggering_cpu, long set, long way, champsim::address full_addr, champsim::address ip, champsim::address victim_addr, access_type type)
{
  on_hit_or_fill(triggering_cpu, set, way, full_addr, ip, victim_addr, type, 0);
  log_row('F', triggering_cpu, set, way, full_addr, ip, victim_addr, type, 0); // add4
}

// add4 one a row per LLC lookup (A) or fill (F)
void mockingjay::log_row(char kind, uint32_t cpu, long set, long way, champsim::address full_addr, champsim::address ip, champsim::address victim_addr,
                         access_type type, uint8_t hit)
{
  if (!pf_snap::on() || intern_->warmup || !is_sampled_set(set))
    return;
  const bool a = (kind == 'A');
  const bool wb = (type == access_type::WRITE);
  const bool pf = (type == access_type::PREFETCH);
  const bool in_set = (way < NUM_WAY); // false on an A miss or a bypassed fill
  const auto line = champsim::block_number{full_addr}.to<uint64_t>();
  const auto pc = ip.to<uint64_t>();

  const uint64_t t = a ? ++log_t[set] : log_t[set];
  // hit: way, miss: "", fill: way, bypassedfill: -1
  std::string way_s = a ? (hit ? std::to_string(way) : "") : std::to_string(in_set ? way : -1);
  std::string victim_s = (!a && in_set && victim_addr != champsim::address{}) ? fmt::format("{:x}", champsim::block_number{victim_addr}.to<uint64_t>()) : "";

  std::string sig_s, rdp_s, etr_s; // meaningless for writebacks, left blank
  if (!wb) {
    const auto sig = get_pc_signature(pc, hit, pf, cpu);
    auto it = rdp.find(sig); // ! find, not []
    sig_s = std::to_string(sig);
    rdp_s = std::to_string(it == rdp.end() ? -1 : it->second);
    if (in_set)
      etr_s = std::to_string(etr[set][way]);
  }

  const uint64_t now = pf_snap::cycle(intern_);
  std::string snap_s = (a && !wb) ? pf_snap::pop(pf_snap::snap, line, now) : "";
  std::string issue_s = (a && pf) ? pf_snap::pop(pf_snap::issue, line, now) : "";

  fmt::print(log, "{},{},{},{},{},{:x},{},{},{:x},{},{},{},{},{},{}\n", kind, now, t, set, way_s, line, "LRPWT"[std::min(static_cast<unsigned>(type), 4u)],
             a ? std::to_string(hit) : "", pc, victim_s, sig_s, rdp_s, etr_s, snap_s, issue_s);
}

void mockingjay::on_hit_or_fill(uint32_t triggering_cpu, long set, long way, champsim::address _full_addr, champsim::address ip, champsim::address victim_addr, access_type type, uint8_t hit)
  {
    const auto full_addr = _full_addr.to<uint64_t>();
    const auto pc = ip.to<uint64_t>();
    const auto cpu = triggering_cpu;

    if (mj_diag && !intern_->warmup) {
      const int t = std::min(static_cast<int>(type), 3);
      if (hit) {
        diag.hits[t]++;
      } else if (way == NUM_WAY) {
        diag.bypasses[t]++;
      } else {
        diag.fills[t]++;
        if (type != access_type::WRITE) {
          const auto sig = get_pc_signature(pc, false, type == access_type::PREFETCH, cpu);
          diag.signatures[t].insert(sig);
          diag.unknown_sig_fills[t] += !rdp.count(sig);
        }
      }
      diag.rdp_entries = rdp.size();
    }

    // dirty line always set to least caching priority
    if (type == access_type::WRITE) {
      if (!hit) {
        etr[set][way] = -INF_ETR;
      }
      return;
    }

    const auto pc_signature = get_pc_signature(pc, hit, type == access_type::PREFETCH, cpu);

    // update Sampled Cache
    if (is_sampled_set(set)) {
      // derive way SC index, tag using full addr
      uint32_t sampled_cache_index = get_sampled_cache_index(full_addr);
      uint64_t sampled_cache_tag = get_sampled_cache_tag(full_addr);
      int sampled_cache_way = search_sampled_cache(sampled_cache_tag, sampled_cache_index);

      // found line in SC
      if (sampled_cache_way > -1) {
        uint64_t last_signature = sampled_cache[sampled_cache_index][sampled_cache_way].signature;
        uint64_t last_timestamp = sampled_cache[sampled_cache_index][sampled_cache_way].timestamp;
        int sample = time_elapsed(current_timestamp[set], last_timestamp);

        // reuse observed: update; for sample > INF_RD later loop detrains them anyway
        if (sample <= INF_RD) {
          // upweight for prefetch entries to FLEXMIN approx
          // TODO POLICY: for matching demand min when prefetch info comes in
          if (type == access_type::PREFETCH) {
            sample = sample * FLEXMIN_PENALTY;
          }
          // update RDP
          if (rdp.count(last_signature)) {
            int init = rdp[last_signature];
            rdp[last_signature] = temporal_difference(init, sample);
          } else {
#ifdef CHANGE_MJ_01
            rdp[last_signature] = std::clamp(sample, 0, INF_RD);
#else
            rdp[last_signature] = sample;
#endif
          }

          // invalidate sc
          sampled_cache[sampled_cache_index][sampled_cache_way].valid = false;
        }
      }

      // choose an SC way to reuse + do detraining of stale entries
      int lru_way = -1;
      int lru_rd = -1;
      for (int w = 0; w < SAMPLED_CACHE_WAYS; w++) {
        if (sampled_cache[sampled_cache_index][w].valid == false) {
          lru_way = w;
          lru_rd = INF_RD + 1;
          continue;
        }

        uint64_t last_timestamp = sampled_cache[sampled_cache_index][w].timestamp;
        int sample = time_elapsed(current_timestamp[set], last_timestamp);
        if (sample > INF_RD) {
          lru_way = w;
          lru_rd = INF_RD + 1;
          detrain(sampled_cache_index, w);
        } else if (sample > lru_rd) {
          lru_way = w;
          lru_rd = sample;
          // TODO POLICY: even if sample<=INF_RD, we detrain the same way... is it good?
        }
      }
      detrain(sampled_cache_index, lru_way);

      // save new prediction in SC
      for (int w = 0; w < SAMPLED_CACHE_WAYS; w++) {
        if (sampled_cache[sampled_cache_index][w].valid == false) {
          sampled_cache[sampled_cache_index][w].valid = true;
          sampled_cache[sampled_cache_index][w].signature = pc_signature;
          sampled_cache[sampled_cache_index][w].tag = sampled_cache_tag;
          sampled_cache[sampled_cache_index][w].timestamp = current_timestamp[set];
          break;
        }
      }

      current_timestamp[set] = increment_timestamp(current_timestamp[set]);
    }

    // update everyone's ETR clocks
    if (etr_clock[set] == GRANULARITY) {
      for (int w = 0; w < NUM_WAY; w++) {
        // age all except current one and those with ETR == INF_ETR (no reuse predicted) or -INF_ETR (reuse prediction overdue the longest)
        if ((uint32_t)w != way && abs(etr[set][w]) < INF_ETR) {
          etr[set][w]--;
        }
      }
      etr_clock[set] = 0; // reset granularity counter
    }
    etr_clock[set]++; // ensures period = GRANULARITY; to remove this make above check == GRAN-1

    if (way < NUM_WAY) {
      // if no rdp entry, set ETR = single_core ? 0 : INF
      // TODO POLICY: might edit later to help streaming
      // else set to rdp>MAX_RD ? INF_ETR : rdp / GRANULARITY
      if (!rdp.count(pc_signature)) {
        if (NUM_CPUS == 1) {
          etr[set][way] = 0;
        } else {
          etr[set][way] = INF_ETR;
        }
      } else {
        if (rdp[pc_signature] > MAX_RD) {
          etr[set][way] = INF_ETR;
        } else {
          etr[set][way] = rdp[pc_signature] / GRANULARITY;
        }
      }
    }
  }

// find replacement victim
long mockingjay::find_victim(uint32_t triggering_cpu, uint64_t instr_id, long set, const champsim::cache_block* current_set, champsim::address ip,
                        champsim::address _full_addr, access_type type)
{

    // const auto full_addr = _full_addr.to<uint64_t>();
    const auto pc = ip.to<uint64_t>();
    const auto cpu = triggering_cpu;

  /* don't modify this code or put anything above it;
   * if there's an invalid block, we don't need to evict any valid ones */
  for (int way = 0; way < NUM_WAY; way++) {
    if (current_set[way].valid == false) {
      return way;
    }
  }
  
  // pick way with maximum etr, break ties by negative > positive
  int max_etr = 0;
  int victim_way = 0;
  for (int way = 0; way < NUM_WAY; way++) {
    if (abs(etr[set][way]) > max_etr || (abs(etr[set][way]) == max_etr && etr[set][way] < 0)) {
      max_etr = abs(etr[set][way]);
      victim_way = way;
    }
  }

  uint64_t pc_signature = get_pc_signature(pc, false, type == access_type::PREFETCH, cpu);
  
  // bypass if incoming line is clean and has (rdp > max_rd || etr > max_etr)
  if (type != access_type::WRITE
      && rdp.count(pc_signature)
      && (rdp[pc_signature] > MAX_RD || rdp[pc_signature] / GRANULARITY > max_etr)) {
    return NUM_WAY;
  }

  return victim_way;
}
