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