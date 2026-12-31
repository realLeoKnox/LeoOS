"""Exercise firmware weather scheduling with fake time, NVS and HTTP transport."""
from pathlib import Path
import subprocess, tempfile
root=Path(__file__).resolve().parents[1]
src=(root/'main/weather.c').read_text()
src=src[src.index('typedef struct {int16_t'):]
fake=r'''
#include "weather.h"
#include <assert.h>
#include <stdlib.h>
#include <string.h>
#include <stdio.h>
#include <math.h>
typedef int nvs_handle_t,portMUX_TYPE,esp_err_t;
#define ESP_OK 0
#define ESP_ERR_NO_MEM -1
#define NVS_READONLY 0
#define NVS_READWRITE 1
#define portMUX_INITIALIZER_UNLOCKED 0
#define portENTER_CRITICAL(x)
#define portEXIT_CRITICAL(x)
#define ESP_LOGI(...)
static int64_t tick;
static int64_t esp_timer_get_time(void){return tick;}
#define nvs_open(...) 0
#define nvs_get_blob(...) 1
#define nvs_close(...)
#define nvs_set_blob(...) 0
#define nvs_commit(...) 0
#define nvs_erase_key(...) 0
typedef struct{int event_id,data_len;void *user_data,*data;} esp_http_client_event_t;
typedef struct{char *url;void *user_data;int timeout_ms,buffer_size,disable_auto_redirect;
 int (*event_handler)(esp_http_client_event_t*);int crt_bundle_attach;} esp_http_client_config_t;
typedef void *esp_http_client_handle_t;
#define esp_crt_bundle_attach 1
#define HTTP_EVENT_ON_DATA 1
#define esp_http_client_init(x) ((void *)1)
#define esp_http_client_cleanup(x)
static int mock_status,change;
static int esp_http_client_perform(void *x){
 if(change)assert(weather_configure("12,34",5)==200);
 return ESP_OK;
}
#define esp_http_client_get_status_code(x) mock_status
typedef struct {int valueint;double valuedouble;} cJSON;
static cJSON value={1,1};
#define heap_caps_calloc(n,s,cap) calloc(n,s)
static void parse_hours(cJSON *j,Forecast *f){f->hour_count=120;}
static Forecast parse_days(cJSON *j){return (Forecast){.count=5};}
#define cJSON_Parse(x) (&value)
#define cJSON_GetObjectItemCaseSensitive(x,k) (&value)
#define cJSON_IsNumber(x) 1
#define cJSON_Delete(x)
'''
checks=r'''
int main(void){
 assert(!weather_schedule());
 assert(weather_configure("-9000,-18000",12)==200);
 assert(weather_configure("9001,0",6)==400);
 assert(weather_schedule()&&!weather_schedule());
 mock_status=200;weather_fetch();
 assert(weather_read().valid&&!weather_read().failed);
 tick=1799*SECOND_US;assert(!weather_schedule());
 tick+=SECOND_US;assert(weather_schedule());
 mock_status=503;weather_fetch();
 assert(weather_read().stale&&weather_read().valid&&weather_read().failed);
 tick+=299*SECOND_US;assert(!weather_schedule());
 tick+=SECOND_US;assert(weather_schedule());
 change=1;mock_status=200;weather_fetch();
 assert(!weather_read().valid&&weather_schedule());
 assert(weather_configure("clear",5)==200);
 weather_fetch();assert(!weather_read().configured&&!weather_schedule());
 puts("PASS: 30 min refresh, 5 min retry, stale reading, changed and cleared location");
}
'''
with tempfile.TemporaryDirectory() as d:
    subprocess.run(['cc','-std=gnu11','-I'+str(root/'main'),'-x','c','-','-o',d+'/test','-lm'],input=fake+src+checks,text=True,check=True)
    subprocess.run([d+'/test'],check=True)
