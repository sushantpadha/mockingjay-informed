# ChampSim

### try_hit
returns true on successful hit, else its considered a miss and handle_miss works on it

### handle_miss
NOTE: marks late prefetches (sitting MSHR) as useful!

three paths, none update LLC repl:
- either inflight miss (take into account for demand min calc),
- or, fresh miss (take into account for demand min calc + issue packets for a fill, though they might get delayed)
- or, MSHR/lower RQ full (retried next cycle, ignore entirely since it will ultimately be counted under fresh miss later)

we will note late prefetches

### handle_fill
- call find_victim
- (if not bypass) mark evicted prefetched lines as useless here
- call pf_cche_fill if not instr, regardless of bypass
- call repl_cache_fill, regardless of bypass
- (if not bypass) fill it in

we will note useless prefetches (any demand load wouldve promoted their type)

# Mockingjay

Code was public but for old (CRC2) ChampSim. I had to port it to the DPC4 config and update constants.

- Constants that depend on LLC size were scaled proportionally
- Constants that do not, were kept the same
  - explain in report
- Logic is unchanged
- Marked TODOs for potential improvmenet in ckpt 2

Notes on policy:
- 3 parts: training to update RDP per signature, prediction to get RDP value to decide whether to fill/bypass and to fill ETR, update ETR on hits and accesses
- training occurs only if access is in sampled set
- prediction occurs on any hit (ETR is refilled) or real fill
- update occurs on any or fill, bypassed or not
- tag lookup miss is not counted at all
- !!! clamped initial RDP value to INF_RDP currently... not there in previous code... might be causing problems or helping out
  - remember this code gave me 1.216 / 1.077 norm. IPC against LRU_NO and DRRIP_BASE
- see TODOs for potential areas of improvement found during code review :)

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
- Based on communication with the authors, these tweaks gave them the best performance hence going to test it out. Testing out TODO
- TODO sppam_og only adds original berti+/bingo+ setup not the #define tweaks; do that also.

## results

### MJ port

data/baseline1

```c
    config                 trace            ipc llc_demand_mpki       dram_traffic
    lru_no        602.gcc_s-734B 0.4657 (0.253)  9.343 (26.764)  1,906,172 (0.936)
  drrip_no        602.gcc_s-734B 0.5343 (0.290)  7.811 (22.374)  1,594,001 (0.783)
  lru_base        602.gcc_s-734B  1.841 (1.000)  0.3491 (1.000)  2,036,069 (1.000)
   mj_base        602.gcc_s-734B  2.011 (1.092)  0.1835 (0.526)  1,785,811 (0.877)
drrip_base        602.gcc_s-734B  1.885 (1.024)  0.2866 (0.821)  1,738,987 (0.854)

    lru_no       605.mcf_s-1554B 0.2718 (0.583)   49.36 (2.533) 10,416,813 (0.307)
     mj_no       605.mcf_s-1554B 0.5869 (1.260)   10.85 (0.557)  2,714,490 (0.080)
  drrip_no       605.mcf_s-1554B 0.4418 (0.948)   18.67 (0.958)  4,277,750 (0.126)
  lru_base       605.mcf_s-1554B 0.4659 (1.000)   19.48 (1.000) 33,948,895 (1.000)
   mj_base       605.mcf_s-1554B 0.8285 (1.778)   3.375 (0.173) 10,070,721 (0.297)
drrip_base       605.mcf_s-1554B 0.7157 (1.536)   6.401 (0.329) 13,491,468 (0.397)

    lru_no       619.lbm_s-2676B 0.7932 (0.732)   26.65 (1.307)  9,337,809 (1.000)
     mj_no       619.lbm_s-2676B 0.8105 (0.748)   26.64 (1.307)  9,334,449 (1.000)
  drrip_no       619.lbm_s-2676B 0.7972 (0.736)   26.65 (1.307)  9,319,552 (0.998)
  lru_base       619.lbm_s-2676B  1.083 (1.000)   20.39 (1.000)  9,338,029 (1.000)
   mj_base       619.lbm_s-2676B  1.096 (1.011)   20.37 (0.999)  9,329,334 (0.999)
drrip_base       619.lbm_s-2676B   1.09 (1.006)   20.38 (1.000)  9,320,111 (0.998)

    lru_no    620.omnetpp_s-874B 0.5321 (0.984)   8.413 (1.451)  2,595,299 (0.550)
     mj_no    620.omnetpp_s-874B  0.583 (1.078)   7.789 (1.343)  2,316,782 (0.491)
  drrip_no    620.omnetpp_s-874B 0.5493 (1.016)   8.035 (1.386)  2,394,467 (0.507)
  lru_base    620.omnetpp_s-874B 0.5407 (1.000)   5.799 (1.000)  4,720,782 (1.000)
   mj_base    620.omnetpp_s-874B  0.644 (1.191)    4.81 (0.829)  4,227,988 (0.896)
drrip_base    620.omnetpp_s-874B 0.5891 (1.090)   5.158 (0.890)  4,342,236 (0.920)

    lru_no  623.xalancbmk_s-165B  1.043 (0.511)   3.26 (23.156)    653,225 (0.658)
     mj_no  623.xalancbmk_s-165B  1.315 (0.644)  0.8936 (6.347)    179,527 (0.181)
  drrip_no  623.xalancbmk_s-165B  1.314 (0.644)  0.9797 (6.958)    196,697 (0.198)
  lru_base  623.xalancbmk_s-165B  2.041 (1.000)  0.1408 (1.000)    992,009 (1.000)
   mj_base  623.xalancbmk_s-165B  2.138 (1.048) 0.03589 (0.255)    172,345 (0.174)
drrip_base  623.xalancbmk_s-165B  2.114 (1.036) 0.05798 (0.412)    312,160 (0.315)

    lru_no 649.fotonik3d_s-1176B 0.7182 (0.270)  8.769 (33.088)  3,511,128 (1.000)
     mj_no 649.fotonik3d_s-1176B 0.7126 (0.268)  8.768 (33.085)  3,508,833 (0.999)
  drrip_no 649.fotonik3d_s-1176B 0.7203 (0.271)  8.769 (33.088)  3,510,382 (1.000)
  lru_base 649.fotonik3d_s-1176B  2.656 (1.000)   0.265 (1.000)  3,510,606 (1.000)
   mj_base 649.fotonik3d_s-1176B  2.784 (1.048)  0.2646 (0.998)  3,509,940 (1.000)
drrip_base 649.fotonik3d_s-1176B  2.676 (1.008)  0.2644 (0.998)  3,494,747 (0.995)

    lru_no                  bc-0 0.1815 (0.995)   35.61 (0.965) 10,043,536 (0.336)
  drrip_no                  bc-0 0.2034 (1.115)   28.16 (0.763)  7,668,569 (0.257)
  lru_base                  bc-0 0.1824 (1.000)    36.9 (1.000) 29,863,307 (1.000)
   mj_base                  bc-0 0.2739 (1.501)   24.68 (0.669) 21,012,128 (0.704)
drrip_base                  bc-0 0.2159 (1.183)   27.07 (0.734) 22,989,705 (0.770)

    lru_no                  cc-5 0.3735 (0.826)   14.32 (1.262)  3,053,865 (0.418)
     mj_no                  cc-5  0.452 (1.000)    8.75 (0.771)  1,868,533 (0.256)
  drrip_no                  cc-5 0.4378 (0.969)   9.508 (0.838)  1,990,737 (0.272)
  lru_base                  cc-5 0.4519 (1.000)   11.34 (1.000)  7,308,061 (1.000)
   mj_base                  cc-5 0.5915 (1.309)   5.471 (0.482)  4,473,388 (0.612)
drrip_base                  cc-5 0.5527 (1.223)   6.659 (0.587)  4,784,706 (0.655)

    lru_no  llama2.c-llama2_7b.1 0.9245 (0.585)   35.56 (8.341)  7,129,688 (1.000)
     mj_no  llama2.c-llama2_7b.1 0.9375 (0.594)   35.56 (8.340)  7,128,925 (1.000)
  drrip_no  llama2.c-llama2_7b.1 0.9231 (0.585)   35.56 (8.339)  7,128,465 (1.000)
  lru_base  llama2.c-llama2_7b.1  1.579 (1.000)   4.264 (1.000)  7,131,104 (1.000)
   mj_base  llama2.c-llama2_7b.1  1.586 (1.004)   4.297 (1.008)  7,129,453 (1.000)
drrip_base  llama2.c-llama2_7b.1   1.58 (1.000)   4.264 (1.000)  7,129,465 (1.000)

    lru_no                sssp-3 0.4547 (0.775)    15.9 (1.445)  3,849,525 (0.411)
     mj_no                sssp-3 0.5638 (0.961)   10.34 (0.940)  2,496,330 (0.267)
  drrip_no                sssp-3 0.5367 (0.915)   11.23 (1.020)  2,620,711 (0.280)
  lru_base                sssp-3 0.5867 (1.000)      11 (1.000)  9,365,335 (1.000)
   mj_base                sssp-3 0.7713 (1.315)   5.408 (0.491)  5,722,500 (0.611)
drrip_base                sssp-3 0.7168 (1.222)   6.555 (0.596)  6,119,351 (0.653)

    lru_no                   avg 0.5078 (0.594)    15.6 (4.131)  3,951,894 (0.600)
     mj_no                   avg 0.7065 (0.750)   9.317 (2.436)  2,433,451 (0.385)
  drrip_no                   avg 0.5801 (0.679)   11.11 (2.942)  2,803,240 (0.425)
  lru_base                   avg 0.8547 (1.000)   3.776 (1.000)  6,590,836 (1.000)
   mj_base                   avg  1.033 (1.209)   2.117 (0.561)  4,184,396 (0.635)
drrip_base                   avg 0.9597 (1.123)   2.614 (0.692)  4,673,512 (0.709)

   50M+200M
```

### SPPAM: Berti+- and No+-

a quick run showed that IPC actually fell on mcf (unlike what the paper says) and rose on xalancbmk although not nearly as much as claimed
1. they posted figures of BertiPlus+SPPAM[+BingoPlus] vs DPC-3 Berti Pythia which is not a direct comparison at L2
2. the IPCs improved after I made the above fixes
3. below compares my sppam (with berti+-, no+-) against og sppam (with berti+, bingo+)

Focus on drrip_base vs drrip_sppam_og, mj_base vs mj_sppam_og. Should reflect paper.
Then focus on how much *_sppam achieves in mj (can see drrip also).
LRU is kept for reference.

```c
        config                trace            ipc llc_demand_mpki      dram_traffic
      lru_base       602.gcc_s-734B  1.979 (0.999)  0.2774 (1.008)   173,937 (1.009)
    drrip_base       602.gcc_s-734B  1.981 (1.000)  0.2753 (1.000)   172,465 (1.000)
       mj_base       602.gcc_s-734B  1.991 (1.005)  0.2702 (0.981)   171,143 (0.992)
     lru_sppam       602.gcc_s-734B  2.086 (1.053)   0.244 (0.886)   192,300 (1.115)
   drrip_sppam       602.gcc_s-734B  2.093 (1.056)  0.2381 (0.865)   190,190 (1.103) <--- same for drrip sppam
      mj_sppam       602.gcc_s-734B  2.097 (1.059)  0.2371 (0.861)   189,608 (1.099) <--- MJ sppam reaches 1/4th of OGs improvement
drrip_sppam_og       602.gcc_s-734B  2.449 (1.236)  0.1189 (0.432)   209,596 (1.215)
  lru_sppam_og       602.gcc_s-734B  2.443 (1.233)  0.1229 (0.446)   211,878 (1.229)
   mj_sppam_og       602.gcc_s-734B   2.44 (1.232)   0.123 (0.447)   210,868 (1.223) <--- MJ sees slightly lesser gain from OG SPPAM

      lru_base      605.mcf_s-1554B 0.4527 (0.650)   20.88 (3.063) 3,288,686 (2.447)
    drrip_base      605.mcf_s-1554B  0.696 (1.000)   6.817 (1.000) 1,343,756 (1.000)
       mj_base      605.mcf_s-1554B 0.6956 (0.999)   7.128 (1.046) 1,314,760 (0.978)
     lru_sppam      605.mcf_s-1554B 0.4433 (0.637)   23.19 (3.402) 2,663,993 (1.982)
   drrip_sppam      605.mcf_s-1554B 0.6764 (0.972)   8.643 (1.268) 1,358,344 (1.011)
      mj_sppam      605.mcf_s-1554B 0.6266 (0.900)    9.93 (1.457) 1,382,615 (1.029) <--- MJ sppam slows down by 10%!!!
drrip_sppam_og      605.mcf_s-1554B 0.8745 (1.256)    4.29 (0.629) 1,568,704 (1.167)
   mj_sppam_og      605.mcf_s-1554B 0.9529 (1.369)   3.895 (0.571) 1,296,875 (0.965)  <--- MJ sees slightly greater gain from OG SPPAM!

      lru_base 623.xalancbmk_s-165B  1.903 (0.969)  0.1278 (2.644)   108,529 (3.183)
    drrip_base 623.xalancbmk_s-165B  1.963 (1.000) 0.04835 (1.000)    34,100 (1.000)
       mj_base 623.xalancbmk_s-165B  2.023 (1.031)  0.0336 (0.695)    23,847 (0.699)
     lru_sppam 623.xalancbmk_s-165B  1.949 (0.993)  0.1669 (3.453)   116,732 (3.423)
   drrip_sppam 623.xalancbmk_s-165B  1.989 (1.013) 0.05525 (1.143)    34,526 (1.012)
      mj_sppam 623.xalancbmk_s-165B  2.029 (1.033)  0.0295 (0.610)    26,293 (0.771) <--- MJ sppam reaches 1/2 of OGs improvement
drrip_sppam_og 623.xalancbmk_s-165B  2.126 (1.083) 0.00905 (0.187)    27,228 (0.798)
  lru_sppam_og 623.xalancbmk_s-165B  2.112 (1.076) 0.01295 (0.268)    99,437 (2.916)
   mj_sppam_og 623.xalancbmk_s-165B   2.13 (1.085)  0.0039 (0.081)    15,993 (0.469)  <--- MJ sees slightly greater gain from OG SPPAM!

      lru_base               sssp-3  0.428 (0.795)   9.902 (1.576) 1,106,379 (1.538)
    drrip_base               sssp-3 0.5384 (1.000)   6.284 (1.000)   719,402 (1.000)
       mj_base               sssp-3 0.5428 (1.008)   6.021 (0.958)   739,738 (1.028)
     lru_sppam               sssp-3  0.423 (0.786)   10.65 (1.695)   856,256 (1.190)
   drrip_sppam               sssp-3 0.5287 (0.982)   6.837 (1.088)   573,365 (0.797)
      mj_sppam               sssp-3 0.5053 (0.939)    7.31 (1.163)   636,676 (0.885) <--- MJ sppam sees worse slowdown still
drrip_sppam_og               sssp-3 0.5635 (1.047)   6.242 (0.993)   526,173 (0.731)
  lru_sppam_og               sssp-3 0.4527 (0.841)   9.919 (1.578)   785,966 (1.093)
   mj_sppam_og               sssp-3 0.5194 (0.965)   7.382 (1.175)   610,577 (0.849) <--- MJ sees 5% decrease from baseline on OG SPPAM! wow

      lru_base                  avg 0.9243 (0.841)   1.646 (1.894)   511,936 (1.864)
    drrip_base                  avg  1.099 (1.000)   0.869 (1.000)   274,591 (1.000)
       mj_base                  avg   1.11 (1.011)  0.7901 (0.909)   251,003 (0.914)
     lru_sppam                  avg 0.9344 (0.850)   1.781 (2.050)   475,693 (1.732)
   drrip_sppam                  avg  1.105 (1.005)   0.939 (1.081)   267,420 (0.974)
      mj_sppam                  avg  1.077 (0.980)  0.8441 (0.971)   257,383 (0.937)
drrip_sppam_og                  avg  1.266 (1.152)  0.4121 (0.474)   261,979 (0.954)
  lru_sppam_og                  avg  1.327 (1.037)  0.2509 (0.574)   254,886 (1.576)
   mj_sppam_og                  avg  1.266 (1.153)  0.3427 (0.394)   227,324 (0.828)

  10M+20M instructions
  base aka baseline = DPC-3 Berti + Pythia      + no
  sppam             = Berti+-     + SPPAM       + no+-
  sppam_og          = BertiPlus   + SPPAM       + BingoPlus
```

TODO: analyze why MCF doesnt show gains on SPPAM as paper claims; why is SSSP terrible.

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
