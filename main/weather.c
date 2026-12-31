#include "weather.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>
#include "esp_timer.h"
#include "esp_heap_caps.h"
#include "esp_log.h"
#include "esp_http_client.h"
#include "esp_crt_bundle.h"
#include "nvs.h"
#include "cJSON.h"
#include "forecast_parse.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"

typedef struct {int16_t lat,lon;} Location; // signed hundredths of a degree
static Location point;
static Weather state;
static Forecast outlook;
static uint32_t revision;
static int64_t last,due;
static portMUX_TYPE lock=portMUX_INITIALIZER_UNLOCKED;
#define SECOND_US 1000000LL
static bool valid(int lat,int lon){
    return lat>=-9000 && lat<=9000 && lon>=-18000 && lon<=18000;
}
void weather_init(void){
    nvs_handle_t h;
    if(nvs_open("leo_weather",NVS_READONLY,&h)!=ESP_OK)return;
    size_t len=sizeof point;
    if(nvs_get_blob(h,"point",&point,&len)==ESP_OK && len==sizeof point && valid(point.lat,point.lon)){
        state.configured=true;
        ESP_LOGI("weather","location restored");
    }
    nvs_close(h);
}
Weather weather_read(void){return weather_snapshot(NULL);}
Weather weather_snapshot(Forecast *forecast){
    int64_t now=esp_timer_get_time();
    portENTER_CRITICAL(&lock);
    Weather w=state;
    if(forecast)*forecast=outlook;
    int64_t stamp=last;
    portEXIT_CRITICAL(&lock);
    w.age=w.valid && now>stamp?(now-stamp)/SECOND_US:0;
    w.stale=w.valid && (w.failed || w.age>=3600);
    return w;
}
// Called only by the authenticated HTTP server, which serializes writers.
int weather_configure(const char *body,size_t size){
    bool clear=size==5 && !memcmp(body,"clear",5);
    Location next={0};
    if(!clear){
        if(!size || size>12)return 400;
        char buf[13],*mid,*end;
        memcpy(buf,body,size);buf[size]=0;
        long a=strtol(buf,&mid,10);
        if(mid==buf || *mid!=',')return 400;
        long b=strtol(mid+1,&end,10);
        if(end==mid+1 || end!=buf+size || !valid(a,b))return 400;
        next=(Location){a,b};
    }
    portENTER_CRITICAL(&lock);
    bool same=clear?!state.configured:state.configured && point.lat==next.lat && point.lon==next.lon;
    portEXIT_CRITICAL(&lock);
    if(same)return 200;
    nvs_handle_t h;
    if(nvs_open("leo_weather",NVS_READWRITE,&h)!=ESP_OK)return 500;
    esp_err_t err=clear?nvs_erase_key(h,"point"):nvs_set_blob(h,"point",&next,sizeof next);
    if(err==ESP_OK)err=nvs_commit(h);
    nvs_close(h);
    if(err!=ESP_OK)return 500;
    portENTER_CRITICAL(&lock);
    revision++;point=next;outlook=(Forecast){0};state=(Weather){.configured=!clear};last=due=0;
    portEXIT_CRITICAL(&lock);
    ESP_LOGI("weather","location %s",clear?"cleared":"saved");
    return 200;
}
bool weather_schedule(void){
    int64_t now=esp_timer_get_time();
    portENTER_CRITICAL(&lock);
    bool start=state.configured && !state.busy && now>=due;
    if(start)state.busy=true;
    portEXIT_CRITICAL(&lock);
    return start;
}
typedef struct {char data[8192];size_t used;bool overflow;} Reply;
static esp_err_t receive(esp_http_client_event_t *e){
    if(e->event_id==HTTP_EVENT_ON_DATA && e->data_len>0){
        Reply *r=e->user_data;
        if(r->used+e->data_len>=sizeof r->data)r->overflow=true;
        else{memcpy(r->data+r->used,e->data,e->data_len);r->used+=e->data_len;}
    }
    return ESP_OK;
}
void weather_fetch(void){
    portENTER_CRITICAL(&lock);
    Location loc=point;
    uint32_t id=revision;
    bool run=state.busy;
    portEXIT_CRITICAL(&lock);
    if(!run)return;
    Forecast parsed={0};
    char url[448];
    snprintf(url,sizeof url,"https://api.open-meteo.com/v1/forecast?latitude=%.2f&longitude=%.2f&current=temperature_2m,weather_code,relative_humidity_2m,precipitation&hourly=temperature_2m,precipitation_probability,weather_code&daily=weather_code,temperature_2m_max,temperature_2m_min,precipitation_probability_max,relative_humidity_2m_mean&timezone=auto&forecast_days=5",loc.lat/100.0,loc.lon/100.0);
    Reply *r=heap_caps_calloc(1,sizeof *r,MALLOC_CAP_SPIRAM);
    esp_http_client_config_t cfg={.url=url,.crt_bundle_attach=esp_crt_bundle_attach,
        .event_handler=receive,.user_data=r,.timeout_ms=8000,.buffer_size=2048,.disable_auto_redirect=true};
    esp_http_client_handle_t client=r?esp_http_client_init(&cfg):NULL;
    esp_err_t err=ESP_ERR_NO_MEM;
    int status=0,temp=0,code=0;
    bool ok=false;
    if(client){
        err=esp_http_client_perform(client);
        status=esp_http_client_get_status_code(client);
        esp_http_client_cleanup(client);
        if(err==ESP_OK && status==200 && !r->overflow){
            cJSON *json=cJSON_Parse(r->data);
            cJSON *current=cJSON_GetObjectItemCaseSensitive(json,"current");
            cJSON *t=cJSON_GetObjectItemCaseSensitive(current,"temperature_2m");
            cJSON *c=cJSON_GetObjectItemCaseSensitive(current,"weather_code");
            if(cJSON_IsNumber(t)&&t->valuedouble>=-99 && t->valuedouble<=99 &&
               cJSON_IsNumber(c)&&c->valuedouble==c->valueint && c->valueint>=0 && c->valueint<=99){
                temp=(int)round(t->valuedouble);code=c->valueint;parsed=parse_days(json);
                parse_hours(json,&parsed);
                ok=parsed.count>0 && parsed.base_hour>=0 && parsed.hour_count>0;
            }
            cJSON_Delete(json);
        }
    }
    free(r);
    int64_t now=esp_timer_get_time();
    portENTER_CRITICAL(&lock);
    bool current=id==revision;
    if(current){
        state.busy=false;state.failed=!ok;
        if(ok){outlook=parsed;state.valid=true;state.temp=temp;state.code=code;last=now;}
        due=now+(ok?1800:300)*SECOND_US;
    }
    portEXIT_CRITICAL(&lock);
    if(current)ESP_LOGI("weather","update ok=%d http=%d err=%s next=%ds days=%d hours=%d stack=%u",ok,status,esp_err_to_name(err),ok?1800:300,parsed.count,parsed.hour_count,(unsigned)uxTaskGetStackHighWaterMark(NULL));
}
