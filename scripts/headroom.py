# How many of Mockingjay's demand misses could an offline policy avoid, and where do they come from?
# Usage: python3 headroom.py <log.csv>
import sys

import pandas as pd

import optimum


# for each demand miss: what last happened to its line (evicted, bypassed, first touch)
def miss_sources(path):
    d = pd.read_csv(path, dtype={"line_addr": str, "victim_addr": str})
    last, inflight, count = {}, {}, {}
    for k, a, t, v in zip(d.kind, d.line_addr, d.type, d.victim_addr):
        if k in ("M", "G") and t != "W":
            if k == "M" and t != "P":  # a G row waits for a fill already in flight; in offline policy it is a hit
                why = last.get(a, "first touch")
                count[why] = count.get(why, 0) + 1
            inflight.setdefault(a, t)
        elif k == "F":
            last[a] = "in cache"
            inflight.pop(a, None)
            if isinstance(v, str):
                last[v] = "evicted"
        elif k == "B":
            last[a] = "bypassed prefetch" if inflight.pop(a, None) == "P" else "bypassed demand"
    return count


if __name__ == "__main__":
    path = sys.argv[1]
    count = miss_sources(path)
    actual = sum(count.values())
    print(f"Mockingjay demand misses: {actual}")
    for why, n in sorted(count.items(), key=lambda x: -x[1]):
        print(f"  {why:18s} {n / actual:5.1%}")
    d = optimum.load(path)
    for policy in ["min", "flex", "demand"]:
        m = optimum.label(d, policy)
        print(f"{policy:7s} demand misses {m:6d}  ({1 - m / actual:.0%} fewer)")
