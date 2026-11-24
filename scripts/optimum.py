# Offline replacement on a logged LLC stream (one set at a time, 12 ways).
# For every access: was the line kept until its next access? (1 = keep, 0 = drop)
#   min    : evict the line used furthest in the future
#   flex   : same, but a line whose next access is a prefetch >= T accesses away goes first
#   demand : a line whose next access is a prefetch always goes first (Demand-MIN)
import pandas as pd

WAYS = 12
NEVER = 10**9


def load(path):
    d = pd.read_csv(path, dtype={"line_addr": str})
    d = d[d.kind.isin(["H", "M", "G"])]  # lookups; writebacks stay, they take space in the LLC
    d = d.reset_index(drop=True)
    d["demand"] = ~d.type.isin(["P", "W"])
    # ! comment if not defined
    d["llconly"] = pd.to_numeric(d.llconly, errors="coerce").fillna(0).astype(int)
    d["page"] = d.line_addr.map(lambda a: (int(a, 16) // 64) % 4)
    return d


def next_use(lines, types):
    nxt, nxt_dem, seen = [NEVER] * len(lines), [True] * len(lines), {}
    for i in range(len(lines) - 1, -1, -1):
        if lines[i] in seen:
            j = seen[lines[i]]
            if types[j] != "W":  # a writeback brings its own data, set nxt to NEVER
                nxt[i], nxt_dem[i] = j, types[j] != "P"
        seen[lines[i]] = i
    return nxt, nxt_dem


def run_set(lines, types, policy, T=16):
    nxt, nxt_dem = next_use(lines, types)
    keep = [0] * len(lines)
    cache = {}  # line -> index of its last access
    dmiss = 0
    for i, a in enumerate(lines):
        if a in cache:
            keep[cache[a]] = 1
        else:
            dmiss += types[i] not in ("P", "W")
        cache[a] = i
        if len(cache) <= WAYS:
            continue

        def cost(line):  # bigger = evict first
            j = cache[line]
            if nxt[j] == NEVER:
                return (2, 0)
            cheap = not nxt_dem[j] and (policy == "demand" or (policy == "flex" and nxt[j] - i >= T))
            return (1 if cheap else 0, nxt[j])

        del cache[max(cache, key=cost)]
    return keep, dmiss


# adds a 'keep' column based on offline policy; returns the offline policy's demand misses
def label(d, policy, T=16):
    d["keep"] = 0
    total = 0
    for _, g in d.groupby("set"):
        keep, dmiss = run_set(list(g.line_addr), list(g.type), policy, T)
        d.loc[g.index, "keep"] = keep
        total += dmiss
    return total


# WAYS = 2
# lines = ["a", "b", "c", "a", "b", "c", "a"]       # 2-way set, works on paper
# types = ["L"] * 7
# print(next_use(lines, types))         # ([3, 4, 5, 6, never, never, never], ...): next index of each access
# print(run_set(lines, types, "min"))   # ([1, 1, 0, 1, 0, 0, 0], 4): at "c", MIN drops c (used furthest away)
# types[3] = "P"                        # now a's next access (index 3) is a prefetch
# print(run_set(lines, types, "demand"))  # ([0, 1, 1, 0, 0, 0, 0], 4): Demand-MIN drops a instead, keeps c
# types[3] = "W"                        # a's next access is a writeback: a is dead until then
# print(next_use(lines, types)[0][0])   # never
# d = load("llclogs/mj_spp/sssp.csv.gz")
# print(d[["kind", "set", "line_addr", "type", "demand", "llconly", "page", "mj_sig"]].head(10))
# print(d.groupby("set").size().describe())          # accesses per sampled set (64 sets)
# print(label(d, "flex"), d.keep.mean())             # Flex-MIN demand misses, and KEEP rate
# print(d[d.set == d.set.iloc[0]][["line_addr", "type", "keep"]].head(20))  # one set, in order