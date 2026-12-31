#pragma once
#include <stdbool.h>
#include <stdint.h>
#include "driver/i2c_master.h"
typedef struct {
    bool light_ok,accel_ok,lift,rotate;
    int angle;
    int als,ps,ir,lux100,mg[3],pitch,roll,peak;
    uint16_t history[48];
    unsigned shakes,taps;
    uint32_t last_motion;
} SensorState;
void sensors_init(i2c_master_bus_handle_t bus);
bool sensors_take_lift(void);
bool sensors_poll(uint32_t now);
const SensorState *sensors(void);
void sensors_toggle_rotation(void);
void sensors_audio(unsigned peak);
void sensors_turn(int step);
