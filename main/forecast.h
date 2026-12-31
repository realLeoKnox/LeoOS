#pragma once
#include <stdint.h>
#include <stdbool.h>
#include <time.h>
#include <string.h>
#define FORECAST_DAYS 5
#define WX_MISSING -127
typedef struct {
    char date[11];
    int8_t code,low,high,rain,humidity;
} ForecastDay;
#define FORECAST_HOURS (24*FORECAST_DAYS)
typedef struct { int8_t temp,rain,code; bool present; } ForecastHour;
typedef struct {
    ForecastHour hours[FORECAST_HOURS];
    int base_hour,hour_count,utc_offset,precip100,interval;
    bool has_offset;
    ForecastDay days[FORECAST_DAYS];
    int count,humidity;
} Forecast;
// Use the saved location's wall clock rather than the device's time zone.
static inline int forecast_now(const Forecast *f,time_t utc){
    if(!f->has_offset||utc<1600000000)return f->base_hour;
    time_t local=utc+f->utc_offset;
    struct tm t;
    char day[12];
    if(!gmtime_r(&local,&t)||!strftime(day,sizeof day,"%Y-%m-%d",&t))return -1;
    for(int i=0;i<f->count;i++)if(!strcmp(f->days[i].date,day))return i*24+t.tm_hour;
    return -1;
}
static inline const char *sky_name(int code){
    if(code<0)return "--";
    if(code==0)return "晴";
    if(code<=2)return "多云";
    if(code==3)return "阴";
    if(code<=48)return "雾";
    if(code>=95)return "雷雨";
    if(code==85||code==86)return "阵雪";
    if(code>=80)return "阵雨";
    if(code>=71)return "雪";
    if(code==56||code==57||code==66||code==67)return "冻雨";
    return code<=55?"小雨":"雨";
}
