# Does a feature help predict the KEEP label beyond Mockingjay's PC signature?
# Score of an access = KEEP rate of its (signature, feature) group, learned on the first half of the trae
# AUC on the second half = chance a kept access scores higher than a dropped one (0.5 = no information)
# Usage: python3 auc.py <log.csv>
import sys

import numpy as np
import pandas as pd

import optimum


# standard formula
def auc(y, score):
    r = score.rank()
    pos = y == 1
    n1, n0 = pos.sum(), (~pos).sum()
    if n1 == 0 or n0 == 0:
        return float("nan")
    return (r[pos].sum() - n1 * (n1 + 1) / 2) / (n1 * n0)


MIN_CLASS = 500  # fewer positives or negatives than this in the test half: gain is n/a (NaN), too few to trust


# train on first half, test on second half
def gain(d, feature, y="keep"):
    half = len(d) // 2
    train, test = d.iloc[:half], d.iloc[half:]
    if min(test[y].sum(), (test[y] == 0).sum()) < MIN_CLASS:
        return float("nan"), float("nan")
    out = []
    for keys in (["mj_sig"], ["mj_sig", feature]):
        rate = train.groupby(keys)[y].mean().rename("score")
        s = test.join(rate, on=keys)["score"].fillna(train[y].mean())
        out.append(auc(test[y], s))
    return out[1] - out[0], out[0]


# accesses to the same set until the line is touched again at LLC (inf = never)
def reuse_distance(d):
    out = np.full(len(d), np.inf)
    count, last = {}, {}
    for i, (s, a) in enumerate(zip(d.set, d.line_addr)):
        t = count.get(s, 0)
        if a in last:
            out[last[a][0]] = t - last[a][1]
        last[a] = (i, t)
        count[s] = t + 1
    return out


# load a log, add the Flex-MIN keep label, drop writebacks, add rd / near / far
def prepare(path):
    d = optimum.load(path)
    optimum.label(d, "flex", 16)
    d = d[d.type != "W"].reset_index(drop=True)  # writebacks only take space; score reads and prefetches
    d["rd"] = reuse_distance(d)
    # ! setting 4 and 95 as near and far use thresholds
    d["near"] = (d.rd <= 4).astype(int)
    d["far"] = (d.rd <= 95).astype(int)
    return d


if __name__ == "__main__":
    d = prepare(sys.argv[1])
    d["random"] = np.random.default_rng(0).integers(0, 4, len(d))
    pf = d[~d.demand].reset_index(drop=True)
    rest = pf[pf.near == 0].reset_index(drop=True)
    print(f"prefetch accesses {len(pf)}, avg keep rate {pf.keep.mean():.2f}")
    # ! bucket reuse distance of prefetch accesses
    # bins = pd.cut(pf.rd, [0, 4, 16, 95, np.inf], labels=["1-4", "5-16", "17-95", ">95"])
    bins = pd.cut(pf.rd, [0, 4, 95, np.inf], labels=["1-4", "5-95", ">95"])
    print("rd bucket share:", bins.value_counts(normalize=True, sort=False).round(3).to_dict())
    print("feature     keep    near    far")
    for f in ["llconly", "page", "random"]:
        print(f"{f:10s} {gain(pf, f)[0]:+.3f}  {gain(pf, f, 'near')[0]:+.3f}  {gain(rest, f, 'far')[0]:+.3f}")


# y = pd.Series([1, 1, 0, 0]); print(auc(y, pd.Series([0.9, 0.8, 0.2, 0.1])))  # 1.0: perfect
# print(auc(y, pd.Series([0.5, 0.5, 0.5, 0.5])))                               # 0.5: no information
# print(auc(y, pd.Series([0.1, 0.2, 0.8, 0.9])))                               # 0.0: exactly wrong
# print(pf[["mj_sig", "llconly", "keep", "near", "far"]].head(10))
# print(pf.groupby("llconly")[["keep", "near"]].mean())    # KEEP / near rate of staged vs other prefetches
# print(pf.groupby(["mj_sig", "llconly"]).keep.agg(["mean", "size"]).sort_values("size").tail(10))  # the score table
# print(pd.Series(rd).replace(np.inf, -1).describe())       # reuse distances (-1 = never reused)