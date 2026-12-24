#ifndef R60_RALLY_H
#define R60_RALLY_H

#include <stdint.h>

#define R60_RALLY_BANK 8

#define R60_MAX_OBJS     8
#define R60_OBJ_NONE     0
#define R60_OBJ_TREE     1
#define R60_OBJ_CHEVRON  2
#define R60_OBJ_ROCK     3
#define R60_OBJ_GATE     4

typedef struct {
    uint8_t type;
    int8_t  lane;
    uint8_t z;
    uint8_t sub_z;
} R60RoadObj;

extern uint16_t   r60_car_speed_q4;
extern uint8_t    r60_car_kmh;
extern uint8_t    r60_car_gear;
extern int8_t     r60_car_x;
extern int8_t     r60_car_steer;
extern int8_t     r60_car_drift;
extern uint8_t    r60_car_air_y;
extern uint8_t    r60_car_braking;
extern uint8_t    r60_car_offroad;
extern uint8_t    r60_car_shake_tm;
extern uint8_t    r60_car_boost_tm;
extern uint8_t    r60_race_countdown;

extern uint16_t   r60_stage_time_f;
extern uint8_t    r60_stage_sec;
extern uint8_t    r60_stage_dec;
extern uint16_t   r60_elapsed_f;
extern uint16_t   r60_drift_score;
extern uint8_t    r60_new_record_flag;
extern uint8_t    r60_stage_seg_idx;
extern uint8_t    r60_stage_progress_64;
extern uint8_t    r60_pace_note_id;
extern uint8_t    r60_pace_flash_tm;
extern uint8_t    r60_checkpoint_tm;

extern uint8_t    r60_road_center_x[36];
extern uint8_t    r60_horizon_ly;
extern uint8_t    r60_cur_road_bands;
extern R60RoadObj r60_road_objs[R60_MAX_OBJS];

void r60_rally_start_stage(uint8_t stage_id);
void r60_rally_update(uint8_t joy, uint8_t joy_pressed);

#endif /* R60_RALLY_H */
