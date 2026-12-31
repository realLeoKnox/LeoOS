#pragma once
#include <stdbool.h>
#include "freertos/FreeRTOS.h"
#include "freertos/queue.h"

enum { POWER=0x45, UP=0x46, MENU=0x47, PREV=0x44, KEY_OK=0x40, NEXT=0x43,
       MINUS=7, DOWN=0x15, PLUS=9, BACK=0x4a, ZERO=0x42 };
typedef struct { int key; bool held; } KeyEvent;
enum { K_DESK=300,K_TABLE,K_NET,K_FILES,K_AI,K_SYS,K_PREF,K_ENV,K_MOTION,K_WEATHER,K_AUTO };
void control_poll(QueueHandle_t keys,bool online,int page,int level,bool asleep,bool automatic,bool ready,bool syncing,const char *app,int focus,int saved_count,int wifi_row,bool confirming);
void control_stop(void);
const char *control_address(void);
const char *control_pin(void);
bool control_online(void);
// Transport adapters authenticate first. Decode only, no device side effects.
bool control_decode_key(const char *body,size_t n,KeyEvent *event);
int control_status_json(char *out,size_t capacity);
