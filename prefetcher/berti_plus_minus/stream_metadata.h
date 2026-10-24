#ifndef BERTI_PLUS_MINUS_STREAM_METADATA_H
#define BERTI_PLUS_MINUS_STREAM_METADATA_H

// pf_metadata layout shared with SPPAM (L2C). Same values as berti_plus_parameters.h!
//   [7:0]  stream id (changes whenever the triggering virtual page changes; 0 = none)
//   [8]    direction (1 = prefetch is ahead of the trigger)
//   [31:9] IP bits, only written by SPPAM itself for Bingo+
#define BERTI_STREAM_ID_MASK 0xff
#define BERTI_DIRECTION_BIT 8
#define BERTI_IP_ENCODING_OFFSET 9
#define BERTI_IP_MASK 0x7fffff

#endif
