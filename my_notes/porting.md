# Mockingjay

Code was public but for old (CRC2) ChampSim. I had to port it to the DPC4 config and update constants.

- Constants that depend on LLC size were scaled proportionally
- Constants that do not, were kept the same
- Logic is unchanged
- Marked TODOs for potential improvmenet in ckpt 2

# SPPAM

Code is public on DPC4 repo. Some decisions had to be made:
- Original: It uses Berti+ which modifies the MICRO22 version by passing along a stream id (to help track streams across physical pages)
- Here: I chose to remove that and stick to baseline DPC3-Berti (that DPC4 uses) to keep comparison fair
  The goal is to see if SPPAM has truly good features for reuse orediction. If true, then the above would only be an improvement.
  Later, might run with MICRO22/Berti+ to get bigger picture.

- Original: It uses Bingo+ to act as a companion prefetcher
- Here: I chose to drop it. In the paper they mention the gains because of it are small and it doesn't affect project.

- Original: Berti+ gives info on when a stream crosses a page (when used in VA-prefetch mode) + Bingo+ gives info on LLC evictions
- Here: I am not using Berti+/Bingo+ but I implemented Berti+- and no+- that implement base/DPC3 Berti and the no prefetcher with just the pf_metadata changed to do what is intended.