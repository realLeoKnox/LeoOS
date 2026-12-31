#pragma once
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include "forecast.h"
typedef struct {
    bool configured,valid,stale,busy,failed;
    int temp,code;
    uint32_t age;
} Weather;
void weather_init(void);
Weather weather_read(void);
Weather weather_snapshot(Forecast *forecast);
int weather_configure(const char *body,size_t size);
bool weather_schedule(void);
void weather_fetch(void);
