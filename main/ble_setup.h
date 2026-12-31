#pragma once
#include "esp_wifi.h"
#include "freertos/FreeRTOS.h"
#include "freertos/queue.h"
void ble_scan_snapshot(const wifi_ap_record_t *ap, size_t count);
bool ble_setup_start(const char *name,const char *pin,QueueHandle_t inbox);
void ble_setup_stop(void);
void ble_setup_saved(const wifi_ap_record_t *ap,uint32_t ipv4);
