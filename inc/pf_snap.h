#ifndef PF_SNAP_H
#define PF_SNAP_H

#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <functional>
#include <stdexcept>
#include <string>
#include <unordered_map>
#include <utility>
#include <vector>

#include <fmt/core.h>

#include "access_type.h"

namespace pf_snap
{
inline const char* const path = std::getenv("MJ_LOG");
inline bool on() { return path != nullptr; }
inline const bool log_all = std::getenv("MJ_LOG_ALL") != nullptr; // log every LLC set, for exact checks against the stats

// MJ_LOG_MODE: full (default) or pfrd (reuse distance of LLC prefetch fills, by llconly; writebacks left out)
inline const std::string mode = std::getenv("MJ_LOG_MODE") != nullptr ? std::getenv("MJ_LOG_MODE") : "full";

using table = std::unordered_map<uint64_t, std::pair<uint64_t, std::string>>; // line -> (cycle written, fields)

inline table snap;  // state seen by an L2 miss (keep first)
inline table issue; // issue-time values of a prefetch (keep latest)

inline constexpr uint64_t MAX_AGE = 10000; // cycles

inline bool stale(uint64_t written, uint64_t now)
{
  if (now <= written)
    return false;
  return now - written > MAX_AGE;
}

template <typename C>
uint64_t cycle(const C* c)
{
  return static_cast<uint64_t>(c->current_time.time_since_epoch() / c->clock_period);
}

// prune old entries to keep table size bounded
inline void put(table& t, uint64_t line, uint64_t now, std::string fields, bool overwrite)
{
  if (t.size() > 65536) {
    auto it = t.begin();
    while (it != t.end()) {
      if (stale(it->second.first, now))
        it = t.erase(it);
      else
        ++it;
    }
  }

  auto it = t.find(line);
  if (it != t.end() && !overwrite && !stale(it->second.first, now))
    return;
  t[line] = {now, fields};
}

// return entry if not stale; this assumes LLC and L2C clocks are aligned
inline std::string pop(table& t, uint64_t line, uint64_t now)
{
  auto it = t.find(line);
  if (it == t.end())
    return "none";

  std::string fields = it->second.second;
  bool old = stale(it->second.first, now);
  t.erase(it);

  if (old)
    return "none";
  return fields;
}

// same sampling as mockingjay::is_sampled_set, on a line address
// ! hardcoded
inline bool sampled(uint64_t blk)
{
  if (log_all)
    return true;

  const int LOG2_LLC_SET = 12;
  const int LOG2_SAMPLED_SETS = 6;
  const int mask_length = LOG2_LLC_SET - LOG2_SAMPLED_SETS;

  const uint64_t mask = (1u << mask_length) - 1;
  const uint64_t set = blk & ((1u << LOG2_LLC_SET) - 1);
  return (set & mask) == ((set >> mask_length) & mask);
}

// call back to get LLC replacement policy state (for mJ only)
// ! called after the replacement update/fill, so it sees updated state
inline std::function<std::string(uint32_t cpu, long set, long way, uint64_t pc, access_type type, bool hit)> repl_cols;

inline FILE* log = nullptr;
inline std::vector<uint64_t> log_t; // per-set access index (does not wrap around like MJ's timer)

// pfrd state
inline std::vector<uint64_t> llc_n(4096);                              // lookups per LLC set (! hardcoded 4096 sets, like sampled())
inline std::unordered_map<uint64_t, std::pair<bool, uint64_t>> pf_fill; // line -> (llconly, llc_n at the fill)

inline char type_letter(access_type type)
{
  switch (type) {
  case access_type::LOAD:
    return 'L';
  case access_type::RFO:
    return 'R';
  case access_type::PREFETCH:
    return 'P';
  case access_type::WRITE:
    return 'W';
  default:
    return 'T';
  }
}

// row of a pfrd log
template <typename C>
void pfrd_row(const C* c, char kind, long set, long way, uint64_t line, access_type type, bool llc_only)
{
  const bool lookup = (kind == 'H' || kind == 'M' || kind == 'G') && type != access_type::WRITE;
  const std::string ids = fmt::format("{},{},{},{},{:x},{}", kind, cycle(c), set, way >= 0 ? std::to_string(way) : "", line, type_letter(type));

  if (lookup) {
    if (auto it = pf_fill.find(line); it != pf_fill.end()) {
      fmt::print(log, "{},R,{:d},{}\n", ids, it->second.first, llc_n[set] - it->second.second + 1); // counts this lookup too
      pf_fill.erase(it);
    }
    llc_n[set]++;
  }
  if ((kind == 'F' || kind == 'B') && type == access_type::PREFETCH) {
    pf_fill[line] = {llc_only, llc_n[set]};
    fmt::print(log, "{},F,{:d},\n", ids, llc_only);
  }
}

// kind: H hit, M miss (new MSHR), G merge into MSHR, F fill, B bypassed fill
// way: -1 if none (M, G, B); victim: line address, 0 if none
// flag: G = in-flight entry is a prefetch (late prefetch), else 0
// llc_only: 1 = LLC-only request, no upstream cache waits for the data
template <typename C>
void row(const C* c, char kind, uint32_t cpu, long set, long way, uint64_t line, access_type type, uint64_t pc, uint64_t victim, bool flag,
         bool llc_only)
{
  if (!on() || c->warmup || c->NAME != "LLC" || !sampled(line))
    return;

  if (log == nullptr) {
    log = std::fopen(path, "w");
    if (log == nullptr)
      throw std::runtime_error{std::string{"cannot open MJ_LOG file "} + path};
    log_t.assign(c->NUM_SET, 0);
    // pfrd: current LLC row (kind H/M/G/F/B, cycle, set, way, line, type L/R/P/W/T), then
    //       event F = prefetch fill (rd empty) or R = next lookup of that line (rd = set lookups since the fill, incl. this one)
    if (mode == "pfrd")
      fmt::print(log, "kind,cycle,set,way,line_addr,type,event,llconly,rd\n");
    // full: one row per LLC lookup and fill; t = per-set lookup index, mj_* = Mockingjay state, pf_* = prefetcher snapshots
    else
      fmt::print(log, "kind,cycle,t,set,way,line_addr,type,pc,victim_addr,flag,mj_sig,mj_rdp,mj_etr,pf_snap,pf_issue_snap,llconly\n");
  }

  if (mode == "pfrd") {
    pfrd_row(c, kind, set, way, line, type, llc_only);
    return;
  }

  bool is_access = (kind == 'H' || kind == 'M' || kind == 'G');
  if (is_access)
    log_t[set]++;
  uint64_t t = log_t[set];
  uint64_t now = cycle(c);

  std::string snap_s = "";
  std::string issue_s = "";
  if (is_access && type != access_type::WRITE)
    snap_s = pop(snap, line, now);
  if (is_access && type == access_type::PREFETCH)
    issue_s = pop(issue, line, now);

  std::string repl_s = ",,";
  if (repl_cols)
    repl_s = repl_cols(cpu, set, way, pc, type, kind == 'H');

  std::string way_s = "";
  if (way >= 0)
    way_s = std::to_string(way);

  std::string victim_s = "";
  if (victim != 0)
    victim_s = fmt::format("{:x}", victim);

  fmt::print(log, "{},{},{},{},{},{:x},{},{:x},{},{:d},{},{},{},{:d}\n", kind, now, t, set, way_s, line, type_letter(type), pc, victim_s, flag, repl_s,
             snap_s, issue_s, llc_only);
}

} // namespace pf_snap

#endif
