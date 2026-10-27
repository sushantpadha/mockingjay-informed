#ifndef PF_SNAP_H
#define PF_SNAP_H

// add1 prefetcher snapshots shared between the L2 prefetcher and the LLC log.

#include <cstdint>
#include <cstdlib>
#include <string>
#include <unordered_map>
#include <utility>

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

} // namespace pf_snap

#endif
