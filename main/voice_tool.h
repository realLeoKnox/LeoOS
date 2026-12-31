#pragma once
#include <string.h>
#include "cJSON.h"
#include "voice_command.h"

static const char *const voice_actions[]={
    "desktop","timetable","today","tomorrow","week","next_week",
    "network","files","voice","system","settings","environment","motion",
    "brighter","dimmer","brightness","auto_light","overlay","background",
    "screen_on","screen_off","weather"
};
_Static_assert(sizeof voice_actions/sizeof *voice_actions==VC_COUNT,"voice action count");

static bool parse_voice_command(const cJSON *args,VoiceCommand *command){
    if(!cJSON_IsObject(args))return false;
    const cJSON *action=NULL,*value=NULL,*item;
    cJSON_ArrayForEach(item,args){
        if(!item->string)return false;
        if(!action && !strcmp(item->string,"action"))action=item;
        else if(!value && !strcmp(item->string,"percent"))value=item;
        else return false;
    }
    if(!cJSON_IsString(action))return false;
    int i=0;
    while(i<VC_COUNT && strcmp(action->valuestring,voice_actions[i]))i++;
    if(i==VC_COUNT || (i==VC_BRIGHTNESS)!=(value!=NULL))return false;
    if(value && (!cJSON_IsNumber(value) || !(value->valuedouble>=1 && value->valuedouble<=100) ||
                 value->valuedouble!=value->valueint))return false;
    *command=(VoiceCommand){.action=(VoiceAction)i,.percent=value?value->valueint:0};
    return true;
}
static void register_voice_tool(cJSON *tools){
    cJSON *tool=cJSON_CreateObject();
    if(!tool)return;
    cJSON_AddItemToArray(tools,tool);
    cJSON_AddStringToObject(tool,"name","leoos.control");
    cJSON_AddStringToObject(tool,"description",
        "仅当用户明确要求操作当前设备时调用。打开桌面或应用，切换今天、明天、本周、下周课表，调屏幕亮度、自动调光、亮灭屏或小智悬浮窗和后台模式。只问课程内容时用 timetable.get_schedule。");
    cJSON *schema=cJSON_AddObjectToObject(tool,"inputSchema");
    cJSON_AddStringToObject(schema,"type","object");
    cJSON_AddBoolToObject(schema,"additionalProperties",false);
    cJSON *properties=cJSON_AddObjectToObject(schema,"properties");
    cJSON *action=cJSON_AddObjectToObject(properties,"action");
    cJSON_AddStringToObject(action,"type","string");
    cJSON_AddStringToObject(action,"description","network 网络监控，environment 环境监测，motion 姿态监测，system 系统信息，overlay 悬浮窗，background 后台。");
    cJSON *values=cJSON_AddArrayToObject(action,"enum");
    for(int i=0;i<VC_COUNT;i++)cJSON_AddItemToArray(values,cJSON_CreateString(voice_actions[i]));
    cJSON *percent=cJSON_AddObjectToObject(properties,"percent");
    cJSON_AddStringToObject(percent,"type","integer");
    cJSON_AddStringToObject(percent,"description","仅 brightness 必填，按最近的 20% 档位设置。");
    cJSON_AddNumberToObject(percent,"minimum",1);
    cJSON_AddNumberToObject(percent,"maximum",100);
    cJSON_AddItemToArray(cJSON_AddArrayToObject(schema,"required"),cJSON_CreateString("action"));
}
static void call_voice_tool(cJSON *rpc,const cJSON *args,bool recognized){
    VoiceCommand command;
    VoiceAnswer answer={false,"需要当前轮明确的语音指令"};
    if(recognized){
        if(parse_voice_command(args,&command))answer=leo_voice_submit(command);
        else answer=(VoiceAnswer){false,"不支持此操作或参数无效"};
    }
    cJSON *result=cJSON_AddObjectToObject(rpc,"result");
    cJSON *content=cJSON_AddArrayToObject(result,"content");
    cJSON *entry=cJSON_CreateObject();
    cJSON_AddItemToArray(content,entry);
    cJSON_AddStringToObject(entry,"type","text");
    cJSON_AddStringToObject(entry,"text",answer.text);
    cJSON_AddBoolToObject(result,"isError",!answer.ok);
}
