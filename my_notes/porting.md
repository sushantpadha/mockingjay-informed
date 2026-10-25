# Mockingjay

Code was public but for old (CRC2) ChampSim. I had to port it to the DPC4 config and update constants.

- Constants that depend on LLC size were scaled proportionally
- Constants that do not, were kept the same
- Logic is unchanged
- Marked TODOs for potential improvmenet in ckpt 2

# SPPAM

Code is public on DPC4 repo. Some decisions had to be made:
- Original: It uses Berti+ which modifies the MICRO22 version by passing along a stream id (to help track streams across physical pages)
- Here: I chose to remove that and stick to baseline DPC3-Berti (that DPC4 uses) to keep comparison fair (not fully! see below)
  The goal is to see if SPPAM has truly good features for reuse orediction. If true, then the above would only be an improvement.
  Later, might run with MICRO22/Berti+ to get bigger picture.

- Original: It uses Bingo+ to act as a companion prefetcher
- Here: I chose to drop it. In the paper they mention the gains because of it are small and it doesn't affect project.

- Original: Berti+ gives info on when a stream crosses a page (when used in VA-prefetch mode) + Bingo+ gives info on LLC evictions
- Here: I am not using Berti+/Bingo+ but I implemented Berti+- and no+- that implement base/DPC3 Berti and the no prefetcher with just the pf_metadata changed to do what is intended.

## inconsistencies

This is after adding berti_plus_minus and no_plus_minus to feed good data into SPPAM from L1D and LLC prefetchers.
- `stream_id` and direction bit was being read incorrectly.
- shadow region map loops were actually not looping over shadow region, only access region
- current usefulness was wrongly defined
- DO_NEGATIVE was disabled; i guess because of the above; resetting it to true
  Author comment was: `originally ran with this disabled, could be issue, unsure`

## results

### MJ port

TODO add results for whether MJ port showed improvements

### SPPAM: Berti+- and No+-

a quick run showed that IPC actually fell on mcf (unlike what the paper says) and rose on xalancbmk although not nearly as much as claimed
1. they posted figures of BertiPlus+SPPAM[+BingoPlus] vs DPC-3 Berti Pythia which is not a direct comparison at L2
2. the IPCs improved after I made the above fixes
3. this is not really relevant to project goals

```c
         config                 trace             ipc  llc_demand_mpki       dram_traffic
       lru_base       605.mcf_s-1554B  0.4527 (0.654)    20.88 (2.961)  3,288,686 (2.459)
      lru_sppam       605.mcf_s-1554B  0.4427 (0.640)    22.22 (3.152)  2,506,531 (1.874)
  lru_sppam_new       605.mcf_s-1554B  0.4433 (0.641)    23.19 (3.290)  2,663,993 (1.992)
     drrip_base       605.mcf_s-1554B  0.6921 (1.000)     7.05 (1.000)  1,337,399 (1.000)
    drrip_sppam       605.mcf_s-1554B  0.6612 (0.955)    8.566 (1.215)  1,295,594 (0.969)
drrip_sppam_new       605.mcf_s-1554B  0.6764 (0.977)    8.643 (1.226)  1,358,344 (1.016)
        mj_base       605.mcf_s-1554B  0.6956 (1.005)    7.128 (1.011)  1,314,760 (0.983)
       mj_sppam       605.mcf_s-1554B  0.5978 (0.864)    9.341 (1.325)  1,357,779 (1.015)
   mj_sppam_new       605.mcf_s-1554B  0.6266 (0.905)     9.93 (1.409)  1,382,615 (1.034)

       lru_base  623.xalancbmk_s-165B   1.903 (0.975)   0.1278 (2.308)    108,529 (3.174)
      lru_sppam  623.xalancbmk_s-165B   1.954 (1.002)   0.1486 (2.682)    114,598 (3.352)
  lru_sppam_new  623.xalancbmk_s-165B   1.949 (0.999)   0.1669 (3.014)    116,732 (3.414)
     drrip_base  623.xalancbmk_s-165B   1.951 (1.000)   0.0554 (1.000)     34,192 (1.000)
    drrip_sppam  623.xalancbmk_s-165B   1.989 (1.019)  0.05505 (0.994)     33,670 (0.985)
drrip_sppam_new  623.xalancbmk_s-165B   1.989 (1.019)  0.05525 (0.997)     34,526 (1.010)
        mj_base  623.xalancbmk_s-165B   2.023 (1.037)   0.0336 (0.606)     23,847 (0.697)
       mj_sppam  623.xalancbmk_s-165B   2.033 (1.042)   0.0301 (0.543)     25,377 (0.742)
   mj_sppam_new  623.xalancbmk_s-165B   2.029 (1.040)   0.0295 (0.532)     26,293 (0.769)

       lru_base                   avg  0.9282 (0.799)    1.634 (2.614)    597,426 (2.794)
      lru_sppam                   avg  0.9301 (0.800)    1.817 (2.908)    535,951 (2.506)
  lru_sppam_new                   avg  0.9295 (0.800)    1.968 (3.149)    557,650 (2.608)
     drrip_base                   avg   1.162 (1.000)   0.6249 (1.000)    213,842 (1.000)
    drrip_sppam                   avg   1.147 (0.987)   0.6867 (1.099)    208,860 (0.977)
drrip_sppam_new                   avg    1.16 (0.998)    0.691 (1.106)    216,560 (1.013)
        mj_base                   avg   1.186 (1.021)   0.4894 (0.783)    177,068 (0.828)
       mj_sppam                   avg   1.102 (0.949)   0.5303 (0.848)    185,624 (0.868)
   mj_sppam_new                   avg   1.128 (0.970)   0.5412 (0.866)    190,665 (0.892)

  10M+20M instructions
  base aka baseline = DPC-3 Berti + Pythia      + no
  sppam             = Berti+-     + SPPAM(orig) + no+-
  sppam_new         = Berti+-     + SPPAM(new)  + no+-
```

TODO: analyze why MCF doesnt show gains on SPPAM as paper claims. 

### Prefetch triggering PC

This version of champsim has removed passing triggering ip in the prefetch field as well as from cache block. We add those back and also enable tracking "triggering PC" for the Berti (Berti logs burst prefetches for a page but issues them on a later access sometimes; in that triggering PC is the old one not the new one).

Reason MJ learns a signature based on (PC, hit?, prefetch?)... without triggering PC all prefetched lines hash to same signature which is bad for prediction. We expect the authors intended the code to pass triggering PC (the CRC-2 champsim did) so replicating that should improve performance on MJ.

Runs for this are still going. Some results:

```c
  10M+20M instructions
  base = DPC-3 Berti + Pythia + no
  sppam = Berti+- + SPPAM + no+-
  ip0 = ip set to 0 always (old behaviour)
  ipt = ip set to triggering ip (new behaviour)

      config                trace            ipc llc_demand_mpki      dram_traffic
 lru_base_ip0      605.mcf_s-1554B 0.4527 (1.000)   20.88 (1.000) 3,288,686 (1.000)
 lru_base_ipt      605.mcf_s-1554B 0.4511 (0.996)   19.47 (0.932) 3,302,070 (1.004)
  mj_base_ip0      605.mcf_s-1554B 0.8038 (1.776)   4.244 (0.203)   993,864 (0.302)
  mj_base_ipt      605.mcf_s-1554B 0.8166 (1.804)   4.204 (0.201)   985,168 (0.300)
lru_sppam_ip0      605.mcf_s-1554B 0.4433 (0.979)   23.19 (1.111) 2,663,993 (0.810)
lru_sppam_ipt      605.mcf_s-1554B 0.4433 (0.979)   23.19 (1.111) 2,663,993 (0.810)
 mj_sppam_ip0      605.mcf_s-1554B 0.7672 (1.695)    4.69 (0.225) 1,066,884 (0.324)
 mj_sppam_ipt      605.mcf_s-1554B 0.7755 (1.713)   5.091 (0.244) 1,066,590 (0.324)

 lru_base_ip0      619.lbm_s-2676B 0.6668 (1.000)   33.64 (1.000) 1,519,095 (1.000)
 lru_base_ipt      619.lbm_s-2676B 0.6684 (1.002)   33.57 (0.998) 1,518,881 (1.000)
  mj_base_ip0      619.lbm_s-2676B 0.6896 (1.034)   32.74 (0.973) 1,480,352 (0.974)
  mj_base_ipt      619.lbm_s-2676B 0.6953 (1.043)    32.6 (0.969) 1,477,880 (0.973)
lru_sppam_ip0      619.lbm_s-2676B 0.6748 (1.012)    33.3 (0.990) 1,519,369 (1.000)
lru_sppam_ipt      619.lbm_s-2676B 0.6748 (1.012)    33.3 (0.990) 1,519,369 (1.000)
 mj_sppam_ip0      619.lbm_s-2676B 0.7043 (1.056)   32.41 (0.964) 1,481,173 (0.975)
 mj_sppam_ipt      619.lbm_s-2676B  0.702 (1.053)   32.55 (0.968) 1,486,627 (0.979) <--- minor IPC dropped in ipt!

 lru_base_ip0 623.xalancbmk_s-165B  1.903 (1.000)  0.1278 (1.000)   108,529 (1.000)
 lru_base_ipt 623.xalancbmk_s-165B  1.897 (0.997)  0.1393 (1.090)   110,285 (1.016)
  mj_base_ip0 623.xalancbmk_s-165B  1.997 (1.049) 0.01665 (0.130)    19,493 (0.180)
  mj_base_ipt 623.xalancbmk_s-165B  1.983 (1.042) 0.02365 (0.185)    18,881 (0.174) <--- IPC dropped in ipt!
lru_sppam_ip0 623.xalancbmk_s-165B  1.949 (1.024)  0.1669 (1.306)   116,732 (1.076)
lru_sppam_ipt 623.xalancbmk_s-165B  1.949 (1.024)  0.1669 (1.306)   116,732 (1.076)
 mj_sppam_ip0 623.xalancbmk_s-165B  2.008 (1.055) 0.03295 (0.258)    22,248 (0.205)
 mj_sppam_ipt 623.xalancbmk_s-165B  2.004 (1.053)  0.0272 (0.213)    22,093 (0.204) <--- minor IPC dropped in ipt!

 lru_base_ip0               sssp-3 0.4286 (1.000)   9.899 (1.000) 1,102,697 (1.000)
 lru_base_ipt               sssp-3  0.428 (0.999)   9.902 (1.000) 1,106,379 (1.003)
  mj_base_ip0               sssp-3 0.5456 (1.273)   5.852 (0.591)   744,512 (0.675)
  mj_base_ipt               sssp-3 0.5428 (1.266)   6.021 (0.608)   739,738 (0.671) <--- IPC dropped in ipt!
lru_sppam_ip0               sssp-3  0.423 (0.987)   10.65 (1.076)   856,256 (0.777)
lru_sppam_ipt               sssp-3  0.423 (0.987)   10.65 (1.076)   856,256 (0.777)
 mj_sppam_ip0               sssp-3 0.5224 (1.219)   6.866 (0.694)   610,115 (0.553)
 mj_sppam_ipt               sssp-3 0.5053 (1.179)    7.31 (0.738)   636,676 (0.577) <--- IPC dropped in ipt!

 lru_base_ip0                  avg 0.9282 (1.000)   1.634 (1.000)   597,426 (1.000)
 lru_base_ipt                  avg 0.9251 (0.997)   1.647 (1.008)   603,464 (1.010)
  mj_base_ip0                  avg  1.267 (1.365)  0.2658 (0.163)   139,188 (0.233)
  mj_base_ipt                  avg  1.273 (1.371)  0.3153 (0.193)   136,385 (0.228)
lru_sppam_ip0                  avg 0.9295 (1.001)   1.968 (1.204)   557,650 (0.933)
lru_sppam_ipt                  avg 0.9295 (1.001)   1.968 (1.204)   557,650 (0.933)
 mj_sppam_ip0                  avg  1.241 (1.337)  0.3931 (0.241)   154,065 (0.258)
 mj_sppam_ipt                  avg  1.247 (1.343)  0.3721 (0.228)   153,506 (0.257)
```

We found some discrepancies, on `xalancbmk` with `mj_base`, `ipt` caused a 0.6% drop and 0.2% on `mj_sppam`. It is a bigger on `sssp` though, IPC dropped by 3.8% in `mj_sppam` on added PC-tracking.

Minor changes can be attributed to variance in a short run such as 10M+50M, but some of them are quite high (>3%). We need to investigate further.

#### tests on why ipt loses IPC on MJ runs

! TODO: analyze why MCF does better!

Observations (sssp-3, xalancbmk; 10M+20M):
- With ip0, every prefetch shares one Mockingjay signature, so it learns one reuse
  distance for all prefetched lines. With ipt, prefetches spread over ~40-130 per-PC signatures
- Cold signatures, though fill with ETR 0, but they are not the cause: fills with an unknown signature are <1.5%
- On sssp-3, per-PC signatures make Mockingjay keep more prefetches: the prefetch bypass rate
  falls from ~60% to ~50%. More prefetched lines are installed, demand hits fall, and demand
  misses rise
- On xalancbmk, the LLC sees only a few hundred demand misses, so the IPC effect is negligible

Takeaway: a finer, per-PC key for prefetched lines made Mockingjay's reuse predictions for them
worse on sssp. The PC that triggered a prefetch is a weak predictor of whether that line will be
reused, which motivates keying on prefetcher state instead.

| config | trace | flag | IPC | LLC demand misses |
|---|---|---|---|---|
| mj_base  | sssp-3 | ip0 | 0.5456 | 117,046 |
| mj_base  | sssp-3 | ipt | 0.5428 | 120,422 |
| mj_sppam | sssp-3 | ip0 | 0.5224 | 137,319 |
| mj_sppam | sssp-3 | ipt | 0.5053 | 146,202 |
| mj_base  | xalancbmk | ip0 | 1.997 | 333 |
| mj_base  | xalancbmk | ipt | 1.983 | 473 |
| mj_sppam | xalancbmk | ip0 | 2.008 | 659 |
| mj_sppam | xalancbmk | ipt | 2.004 | 544 |
| mj_base  | mcf | ip0 | 0.8038 | 84,876 |
| mj_base  | mcf | ipt | 0.8166 | 84,076 |
| mj_sppam | mcf | ip0 | 0.7672 | 93,808 |
| mj_sppam | mcf | ipt | 0.7755 | 101,817 |

Mockingjay counters per access type (hits / fills / bypassed fills / fills with unknown signature / distinct signatures):

| config | trace | flag | LOAD | PREFETCH | RDP entries |
|---|---|---|---|---|---|
| mj_base  | sssp-3 | ip0 | 216,406 / 72,793 / 19,072 / 572 / 91 | 598,902 / 178,940 / 311,750 / 0 / 1 | 83 |
| mj_base  | sssp-3 | ipt | 212,390 / 76,875 / 18,830 / 709 / 91 | 627,627 / 233,945 / 235,243 / 1,881 / 131 | 154 |
| mj_sppam | sssp-3 | ip0 | 199,549 / 85,682 / 28,083 / 701 / 94 | 345,567 / 137,659 / 202,266 / 0 / 1 | 74 |
| mj_sppam | sssp-3 | ipt | 190,586 / 92,483 / 31,038 / 602 / 83 | 338,387 / 173,472 / 168,138 / 2,280 / 123 | 176 |
| mj_base  | xalancbmk | ip0 | 7,199 / 190 / 136 / 114 / 27 | 289,054 / 19,009 / 84 / 0 / 1 | 21 |
| mj_base  | xalancbmk | ipt | 7,376 / 254 / 213 / 90 / 28 | 289,534 / 10,326 / 8,043 / 219 / 39 | 52 |
| mj_sppam | xalancbmk | ip0 | 8,112 / 654 / 4 / 95 / 32 | 293,338 / 21,497 / 26 / 0 / 1 | 30 |
| mj_sppam | xalancbmk | ipt | 8,227 / 542 / 1 / 78 / 28 | 293,243 / 18,031 / 3,458 / 918 / 47 | 63 |
| mj_base  | mcf | ip0 | 563,162 / 20,527 / 5,835 / 188 / 18 | 2,765,440 / 138,170 / 696,550 / 0 / 1 | 32 |
| mj_base  | mcf | ipt | 541,280 / 22,299 / 3,344 / 198 / 18 | 2,795,893 / 132,005 / 695,787 / 399 / 29 | 54 |
| mj_sppam | mcf | ip0 | 543,067 / 29,312 / 6,071 / 200 / 25 | 3,003,951 / 157,630 / 741,782 / 0 / 1 | 30 |
| mj_sppam | mcf | ipt | 505,464 / 37,012 / 6,417 / 153 / 21 | 3,080,505 / 180,036 / 711,114 / 1,014 / 33 | 65 |

Prefetch bypass rate (bypassed / (fills + bypassed)):

| config | trace | ip0 | ipt |
|---|---|---|---|
| mj_base  | sssp-3 | 64% | 50% |
| mj_sppam | sssp-3 | 60% | 49% |
| mj_base  | xalancbmk | 0.4% | 44% |
| mj_sppam | xalancbmk | 0.1% | 16% |
| mj_base  | mcf | 83% | 84% |
| mj_sppam | mcf | 82% | 80% |
