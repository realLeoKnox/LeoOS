#pragma once
#include <math.h>
#include "cJSON.h"
#include "forecast.h"
#include <stdbool.h>
#include <string.h>
static int metric(const cJSON *obj,const char *field,int index,int low,int high){
    cJSON *v=cJSON_GetObjectItemCaseSensitive(obj,field);
    if(index>=0)v=cJSON_IsArray(v)?cJSON_GetArrayItem(v,index):NULL;
    return cJSON_IsNumber(v)&&v->valuedouble>=low&&v->valuedouble<=high?(int)round(v->valuedouble):WX_MISSING;
}
static bool iso_day(const char *s){
    if(!s||strlen(s)!=10)return false;
    for(int i=0;i<10;i++)if((i==4||i==7)?s[i]!='-':(s[i]<'0'||s[i]>'9'))return false;
    int m=(s[5]-'0')*10+s[6]-'0',d=(s[8]-'0')*10+s[9]-'0';
    return m>0&&m<=12&&d>0&&d<=31;
}
static Forecast parse_days(const cJSON *json){
    const cJSON *daily=cJSON_GetObjectItemCaseSensitive(json,"daily");
    cJSON *dates=cJSON_GetObjectItemCaseSensitive(daily,"time");
    Forecast f={.humidity=metric(cJSON_GetObjectItemCaseSensitive(json,"current"),"relative_humidity_2m",-1,0,100)};
    for(int i=0;cJSON_IsArray(dates)&&i<FORECAST_DAYS;i++){
        cJSON *date=cJSON_GetArrayItem(dates,i);
        if(!cJSON_IsString(date)||!iso_day(date->valuestring))break;
        ForecastDay *d=&f.days[i];
        if(i&&strcmp(f.days[i-1].date,date->valuestring)>=0)break;
        memcpy(d->date,date->valuestring,11);
        d->code=metric(daily,"weather_code",i,0,99);
        d->rain=metric(daily,"precipitation_probability_max",i,0,100);
        d->humidity=metric(daily,"relative_humidity_2m_mean",i,0,100);
        d->low=metric(daily,"temperature_2m_min",i,-99,99);
        d->high=metric(daily,"temperature_2m_max",i,-99,99);
        f.count++;
    }
    return f;
}

// Match the service's local timestamps to the daily dates. Missing hours stay
// absent rather than shifting every subsequent temperature into the wrong slot.
static int local_slot(const Forecast *f,const char *stamp){
    if(!stamp||strlen(stamp)!=16||stamp[10]!='T'||stamp[13]!=':'||
       stamp[11]<'0'||stamp[11]>'2'||stamp[12]<'0'||stamp[12]>'9'||
       stamp[14]<'0'||stamp[14]>'5'||stamp[15]<'0'||stamp[15]>'9')return -1;
    int hour=10*(stamp[11]-'0')+stamp[12]-'0';
    if(hour>23)return -1;
    for(int i=0;i<f->count;i++)if(!memcmp(f->days[i].date,stamp,10))return i*24+hour;
    return -1;
}
static void parse_hours(const cJSON *json,Forecast *f){
    const cJSON *current=cJSON_GetObjectItemCaseSensitive(json,"current");
    const cJSON *now=cJSON_GetObjectItemCaseSensitive(current,"time");
    f->base_hour=local_slot(f,cJSON_IsString(now)?now->valuestring:NULL);
    const cJSON *rain=cJSON_GetObjectItemCaseSensitive(current,"precipitation");
    f->precip100=cJSON_IsNumber(rain)&&rain->valuedouble>=0&&rain->valuedouble<600?
        (int)round(rain->valuedouble*100):-1;
    f->interval=metric(current,"interval",-1,60,3600);
    cJSON *offset=cJSON_GetObjectItemCaseSensitive(json,"utc_offset_seconds");
    if(cJSON_IsNumber(offset)&&offset->valueint>=-43200&&offset->valueint<=50400){
        f->utc_offset=offset->valueint;f->has_offset=true;
    }
    const cJSON *h=cJSON_GetObjectItemCaseSensitive(json,"hourly");
    const cJSON *times=cJSON_GetObjectItemCaseSensitive(h,"time");
    if(!cJSON_IsArray(times))return;
    int i=0;
    const cJSON *t;
    cJSON_ArrayForEach(t,times){
        if(i>=FORECAST_HOURS+2)break;
        int slot=local_slot(f,cJSON_IsString(t)?t->valuestring:NULL);
        if(slot>=0 && !f->hours[slot].present){
            ForecastHour *p=&f->hours[slot];
            p->temp=metric(h,"temperature_2m",i,-99,99);
            p->rain=metric(h,"precipitation_probability",i,0,100);
            p->code=metric(h,"weather_code",i,0,99);
            p->present=true;
            f->hour_count++;
        }
        i++;
    }
}
