#pragma once
#include <stdint.h>
#include "weather.h"
#include <stdbool.h>
typedef enum { APP_TABLE, APP_NET, APP_FILES, APP_AI, APP_SYSTEM, APP_SETTINGS, APP_ENV, APP_MOTION, APP_WEATHER, APP_COUNT, DESKTOP } AppId;
typedef struct { const char *id,*title; const uint8_t *icon; } AppSpec;
extern const AppSpec apps[APP_COUNT];
typedef enum { NET_WAIT, NET_UP, NET_LOST } LinkState;
typedef enum { CARD_OK, CARD_MISSING, CARD_ERROR, CARD_LOW } CardState;
typedef struct {
    int focus,previous,progress; // progress in [0, 255]
    char clock[8];
    bool portrait;
    LinkState link;
    CardState card;
    Weather weather;
    uint64_t available;
} DesktopState;
void app_icon(uint16_t *target,AppId id,int x,int y,int width,uint32_t tint);
bool desktop_draw(uint16_t *target,const DesktopState *state);
