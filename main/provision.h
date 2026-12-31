#pragma once
#include <stdbool.h>
#include <stdint.h>
typedef enum { NET_NORMAL, NET_PORTAL, NET_SUBMIT, NET_VERIFY, NET_SAVED, NET_ERROR } net_phase_t;
void net_init(void);
bool net_online(void);
void net_open(void);
void net_cancel(void);
bool net_poll(void);
net_phase_t net_phase(void);
const char *net_name(void);
const char *net_pin(void);
int net_remaining(void);

bool net_ble(void);
enum { NET_MAX_SAVED=6 };
int net_saved_count(void);
void net_saved_name(int index,char out[33]);
int net_connected_index(void);
bool net_select(int index);
