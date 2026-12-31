#pragma once
#include "weather.h"
#include "cJSON.h"
#include <stdio.h>
static void register_weather_tool(cJSON *tools){
    cJSON *tool=cJSON_CreateObject();
    cJSON_AddStringToObject(tool,"name","weather.get_forecast");
    cJSON_AddStringToObject(tool,"description","查询设备已设地点的实况、未来六小时及五日预报。问天气、温度、降雨、湿度或带伞时调用。按日期回答，旧数据需提醒。");
    cJSON *schema=cJSON_AddObjectToObject(tool,"inputSchema");
    cJSON_AddStringToObject(schema,"type","object");
    cJSON_AddObjectToObject(schema,"properties");
    cJSON_AddBoolToObject(schema,"additionalProperties",false);
    cJSON_AddItemToArray(tools,tool);
}
static void wx_field(cJSON *obj,const char *key,int v){
    if(v!=WX_MISSING)cJSON_AddNumberToObject(obj,key,v);
}
static void call_weather_tool(cJSON *rpc,cJSON *args,bool allowed){
    cJSON *res=cJSON_AddObjectToObject(rpc,"result");
    cJSON *content=cJSON_AddArrayToObject(res,"content");
    cJSON *item=cJSON_CreateObject();
    cJSON_AddItemToArray(content,item);
    cJSON_AddStringToObject(item,"type","text");
    const char *error=NULL;
    Forecast f;
    Weather w={0};
    if(!allowed)error="请先发起语音对话";
    else if(args&&(!cJSON_IsObject(args)||args->child))error="仅支持设备已设置的位置，不接受参数";
    else{
        w=weather_snapshot(&f);
        if(!w.configured)error="请先在手机控制台保存天气位置";
        else if(!w.valid||!f.count)error="设备暂无天气数据，请联网后稍后再试";
    }
    if(!error){
        cJSON *data=cJSON_CreateObject();
        cJSON_AddNumberToObject(data,"age_minutes",w.age/60);
        cJSON_AddBoolToObject(data,"stale",w.stale);
        cJSON_AddStringToObject(data,"condition",sky_name(w.code));
        wx_field(data,"temperature_C",w.temp);
        wx_field(data,"humidity_pct",f.humidity);
        int current=forecast_now(&f,time(NULL));
        if(current>=0 && f.hour_count){
            cJSON *hours=cJSON_AddArrayToObject(data,"next_hours_local");
            for(int i=current+1;i<=current+6 && i<f.count*24;i++){
                const ForecastHour *h=&f.hours[i];
                if(!h->present)continue;
                char stamp[24];
                snprintf(stamp,sizeof stamp,"%sT%02d:00",f.days[i/24].date,i%24);
                cJSON *hour=cJSON_CreateObject();
                cJSON_AddItemToArray(hours,hour);
                cJSON_AddStringToObject(hour,"time",stamp);
                if(h->code!=WX_MISSING)cJSON_AddStringToObject(hour,"condition",sky_name(h->code));
                wx_field(hour,"temperature_C",h->temp);
                wx_field(hour,"precipitation_probability_pct",h->rain);
            }
        }
        cJSON *days=cJSON_AddArrayToObject(data,"daily");
        for(int i=0;i<f.count;i++){
            ForecastDay *d=&f.days[i];
            cJSON *day=cJSON_CreateObject();
            cJSON_AddItemToArray(days,day);
            cJSON_AddStringToObject(day,"date",d->date);
            if(d->code!=WX_MISSING)cJSON_AddStringToObject(day,"condition",sky_name(d->code));
            wx_field(day,"low_C",d->low);wx_field(day,"high_C",d->high);
            wx_field(day,"max_precipitation_probability_pct",d->rain);
            wx_field(day,"mean_humidity_pct",d->humidity);
        }
        char *text=cJSON_PrintUnformatted(data);
        cJSON_Delete(data);
        if(text){cJSON_AddStringToObject(item,"text",text);cJSON_free(text);}
        else error="内存不足";
    }
    if(error)cJSON_AddStringToObject(item,"text",error);
    cJSON_AddBoolToObject(res,"isError",error!=NULL);
}
