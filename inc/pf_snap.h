#ifndef PF_SNAP_H
#define PF_SNAP_H

#include <algorithm>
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

using table = std::unordered_map<uint64_t, std::pair<uint64_t, std::string>>; // line -> (cycle written, fields)

inline table snap;  // state seen by an L2 miss (keep first)
inline table issue; // issue-time values of a prefetch (keep latest)

inline constexpr uint64_t MAX_AGE = 10000; // cycles

inline bool stale(uint64_t written, uint64_t now) { return now > written && now - written > MAX_AGE; }

template <typename C>
uint64_t cycle(const C* c)
{
  return static_cast<uint64_t>(c->current_time.time_since_epoch() / c->clock_period);
}

// prune old entries to keep table size bounded
inline void put(table& t, uint64_t line, uint64_t now, std::string fields, bool overwrite)
{
  if (t.size() > 65536) {
    for (auto it = t.begin(); it != t.end();)
      it = stale(it->second.first, now) ? t.erase(it) : std::next(it);
  }
  auto it = t.find(line);
  if (it != t.end() && !overwrite && !stale(it->second.first, now))
    return;
  t[line] = {now, std::move(fields)};
}

// return entry if not stale; this assumes LLC and L2C clocks are aligned
inline std::string pop(table& t, uint64_t line, uint64_t now)
{
  auto it = t.find(line);
  if (it == t.end())
    return "none";
  auto fields = std::move(it->second.second);
  bool old = stale(it->second.first, now);
  t.erase(it);
  return old ? "none" : fields;
}

// same sampling as mockingjay::is_sampled_set, on a line address
// ! hardcoded
inline bool sampled(uint64_t blk)
{
  constexpr int LOG2_LLC_SET = 12, LOG2_SAMPLED_SETS = 6, mask_length = LOG2_LLC_SET - LOG2_SAMPLED_SETS;
  
  constexpr uint64_t mask = (1u << mask_length) - 1;
  const uint64_t set = blk & ((1u << LOG2_LLC_SET) - 1);
  return (set & mask) == ((set >> mask_length) & mask);
}

// call back to get LLC replacement policy state (for mJ only)
// ! called after the replacement update/fill, so it sees updated state
inline std::function<std::string(uint32_t cpu, long set, long way, uint64_t pc, access_type type, bool hit)> repl_cols;

inline FILE* log = nullptr;
inline std::vector<uint64_t> log_t; // per-set access index (does not wrap around like MJ's timer)

// kind: H hit, M miss (new MSHR), G merge into MSHR, F fill, B bypassed fill
// way: -1 if none (M, G, B); victim: line address, 0 if none
// flag: G = in-flight entry is a prefetch (late prefetch), else 0
template <typename C>
void row(const C* c, char kind, uint32_t cpu, long set, long way, uint64_t line, access_type type, uint64_t pc, uint64_t victim, bool flag)
{
  if (!on() || c->warmup || c->NAME != "LLC" || !sampled(line))
    return;
  if (!log) {
    log = std::fopen(path, "w");
    if (!log)
      throw std::runtime_error{std::string{"cannot open MJ_LOG file "} + path};
    log_t.assign(c->NUM_SET, 0);
    fmt::print(log, "kind,cycle,t,set,way,line_addr,type,pc,victim_addr,flag,mj_sig,mj_rdp,mj_etr,pf_snap,pf_issue_snap\n");
  }
  const bool access = (kind == 'H' || kind == 'M' || kind == 'G');
  const uint64_t t = access ? ++log_t[set] : log_t[set];
  const uint64_t now = cycle(c);
  std::string snap_s = (access && type != access_type::WRITE) ? pop(snap, line, now) : "";
  std::string issue_s = (access && type == access_type::PREFETCH) ? pop(issue, line, now) : "";
  std::string repl_s = repl_cols ? repl_cols(cpu, set, way, pc, type, kind == 'H') : ",,";
  fmt::print(log, "{},{},{},{},{},{:x},{},{:x},{},{:d},{},{},{}\n", kind, now, t, set, way < 0 ? "" : std::to_string(way), line,
             "LRPWT"[std::min(static_cast<unsigned>(type), 4u)], pc, victim ? fmt::format("{:x}", victim) : "", flag, repl_s, snap_s, issue_s);
}

} // namespace pf_snap

#endif
