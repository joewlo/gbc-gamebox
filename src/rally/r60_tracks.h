#ifndef R60_TRACKS_H
#define R60_TRACKS_H

#include <stdint.h>

#define R60_TRACKS_BANK     13
#define NUM_TRACK_SEGS      16
#define NUM_PACE_NOTES      19

typedef struct {
    uint8_t len;
    int8_t  curve;
    int8_t  hill;
    uint8_t prop;
    uint8_t pace;
} TrackSeg;

extern const char     stage_names[3][14];
extern const char     stage_subs[3][14];
extern const uint8_t  stage_start_secs[3];
extern const char     pace_note_str[19][11];
extern const TrackSeg stage_tracks[3][NUM_TRACK_SEGS];

#endif /* R60_TRACKS_H */
