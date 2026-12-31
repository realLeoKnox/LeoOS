"""Compile the firmware MCP handler and UI dispatcher against IDF cJSON.
No Wi-Fi, microphone, credentials or cloud access. Run with IDF_PATH set.
"""
from pathlib import Path
import os,subprocess,tempfile

d=Path(__file__).resolve().parents[1]/"main"
cj=Path(os.environ["IDF_PATH"])/"components/json/cJSON"
dialogue=(d/"dialogue.inc").read_text()
actions=(d/"voice_actions.inc").read_text()
voice=(d/"voice.c").read_text()
source=r'''
#include <assert.h>
#include <stdio.h>
#include <time.h>
#include <stdlib.h>
#include <string.h>
#include "desktop.h"
#include "voice_tool.h"
#include "weather_tool.h"
#include "forecast_parse.h"
static Weather sample;
static Forecast forecast;
Weather weather_snapshot(Forecast *f){*f=forecast;return sample;}
typedef int esp_transport_handle_t;
#define ESP_LOGI(...)
#define MALLOC_CAP_SPIRAM 0
#define heap_caps_calloc(n,m,c) calloc(n,m)
static char reply[8192];
static int sent;
static bool text_ws(int socket,char *p){
    assert(strlen(p)<sizeof reply);strcpy(reply,p);sent++;return true;
}
static int timetable_mcp_query(int day,bool week,char *s,int cap){
    return snprintf(s,cap,"schedule %d %d",day,week);
}
static bool allowed=true;
bool voice_session_active(void){return allowed;}
static bool local;
bool voice_local_active(void){return local;}
enum { HOME,DAY,WEEK };
static bool peek,ambient_sleep,asleep,dirty,voice_background,from_week;
static bool data_ready=true,sensor_ok=true,auto_light=true;
static int level=3,notice_at,manual_off,parent,interacted,last_input,page,off;
static AppId active=DESKTOP;
const AppSpec apps[APP_COUNT]={{0,"课表"},{0,"网络"},{0,"文件"},{0,"语音"},
    {0,"系统"},{0,"设置"},{0,"环境"},{0,"姿态"},{0,"天气"}};
static void launch(AppId id){active=id;}
static void set_awake(bool b,const char *why){asleep=!b;}
static void adjust(int step){auto_light=false;level+=step;if(level<1)level=1;if(level>5)level=5;}
static int monday(struct tm t){return -2;}
static void go(int p,int d){page=p;off=d;}
static unsigned stamp=100;
#define millis_now() stamp
#define xTaskGetTickCount() 1
typedef int QueueHandle_t;
static int wifi_row=-1,control_until;
static bool online=true;
#define NET_NORMAL 0
#define NET_PORTAL 1
static int phase;
#define net_phase() phase
#define net_cancel() (phase=0)
#define speaking() 1
''' + actions[:actions.index('VoiceAnswer leo_voice_submit')] + r'''
static VoiceReply result;
static VoiceRequest req;
static bool pending;
static unsigned delay_ms;
static int calls;
static int dequeue(int q,VoiceRequest *r,int timeout){
    if(!pending)return 0;
    *r=req;pending=false;return 1;
}
#define xQueueReceive dequeue
#define xQueueOverwrite(q,p) (result=*(p))
''' + actions[actions.index('static VoiceAnswer apply_voice_command'):] + r'''
VoiceAnswer leo_voice_submit(VoiceCommand cmd){
    req=(VoiceRequest){cmd,++calls,stamp,local};pending=true;
    stamp+=delay_ms;voice_requests=1;poll_voice_commands((struct tm){0});
    assert(result.id==calls);return result.answer;
}
''' + voice[voice.index('static const char *field'):voice.index('static void display')] + dialogue[dialogue.index('static void handle_mcp'):dialogue.index('static bool play_pcm')] + r'''
#define GET cJSON_GetObjectItemCaseSensitive
static cJSON *run(const char *method,const char *name,const char *args,bool recognized){
    char json[1024];
    snprintf(json,sizeof json,"{\"session_id\":\"sid\",\"payload\":{\"id\":7,\"method\":\"%s\",\"params\":{\"name\":\"%s\",\"arguments\":%s}}}",method,name,args);
    cJSON *j=cJSON_Parse(json);assert(j);sent=0;
    handle_mcp(0,"wrong",j,recognized);assert(!sent);
    handle_mcp(0,"sid",j,recognized);assert(sent==1);cJSON_Delete(j);
    cJSON *r=cJSON_Parse(reply);assert(r);
    cJSON *payload=GET(r,"payload");assert(GET(payload,"id")->valueint==7);
    cJSON *out=cJSON_DetachItemFromObjectCaseSensitive(payload,"result");cJSON_Delete(r);
    assert(out);return out;
}
static void check(const char *args,bool recognized,bool ok){
    cJSON *r=run("tools/call","leoos.control",args,recognized);
    assert(cJSON_IsBool(GET(r,"isError")) && cJSON_IsTrue(GET(r,"isError"))==!ok);
    cJSON_Delete(r);
}
int main(void){
    cJSON *r=run("tools/list","","{}",false);
    assert(cJSON_GetArraySize(GET(r,"tools"))==3);
    printf("MCP list %zu bytes\n",strlen(reply));cJSON_Delete(r);
    r=run("tools/call","timetable.get_schedule","{\"day_offset\":1}",true);
    assert(strstr(reply,"schedule 1 0"));cJSON_Delete(r);
    r=run("tools/call","weather.get_forecast","{}",true);
    assert(cJSON_IsTrue(GET(r,"isError")));cJSON_Delete(r);
    sample=(Weather){.configured=true,.valid=true,.temp=-3,.code=61,.stale=true,.age=4200};
    cJSON *test=cJSON_Parse("{\"current\":{\"relative_humidity_2m\":85},\"daily\":{\"time\":[\"2026-12-27\",\"2026-12-28\"],\"weather_code\":[2,61],\"precipitation_probability_max\":[0,92],\"relative_humidity_2m_mean\":[null,75],\"temperature_2m_min\":[-3.6,-2],\"temperature_2m_max\":[7,8]}}");
    forecast=parse_days(test);cJSON_Delete(test);
    assert(forecast.count==2 && forecast.days[0].humidity==WX_MISSING && forecast.days[0].rain==0 && forecast.days[0].low==-4);
    test=cJSON_Parse("{\"current\":{\"time\":\"2026-12-27T22:45\",\"precipitation\":0.3,\"interval\":900},\"hourly\":{\"time\":[\"2026-12-27T23:00\",\"2026-12-28T00:00\",\"2026-12-28T02:00\",\"2026-12-28T26:00\",\"invalid\"],\"temperature_2m\":[-1.5,0.4,2],\"precipitation_probability\":[0,87,null],\"weather_code\":[0,61,2]}}");
    parse_hours(test,&forecast);cJSON_Delete(test);
    assert(forecast.base_hour==22 && forecast.hour_count==3 && forecast.interval==900 && forecast.precip100==30);
    assert(forecast.hours[23].temp==-2 && forecast.hours[24].rain==87 && !forecast.hours[25].present);
    assert(forecast.hours[26].rain==WX_MISSING && forecast.hours[26].temp==2);
    forecast.has_offset=true;forecast.utc_offset=28800;
    assert(forecast_now(&forecast,1798389000)==24);
    forecast.has_offset=false;
    puts("PASS: local midnight, bad times, missing hours, zero vs unknown, interval");
    r=run("tools/call","weather.get_forecast","{}",true);
    assert(strstr(reply,"next_hours_local") && strstr(reply,"2026-12-28T00:00") && !strstr(reply,"2026-12-28T01:00"));
    assert(cJSON_IsFalse(GET(r,"isError"))&&strstr(reply,"2026-12-28")&&strstr(reply,"92")&&strstr(reply,"75")&&strstr(reply,"stale")&&!strstr(reply,"latitude"));cJSON_Delete(r);
    r=run("tools/call","weather.get_forecast","{}",false);
    assert(cJSON_IsTrue(GET(r,"isError")));cJSON_Delete(r);
    r=run("tools/call","weather.get_forecast","{\"city\":1}",true);
    assert(cJSON_IsTrue(GET(r,"isError")));cJSON_Delete(r);
    puts("PASS: forecast, missing values, stale, authorization and scope");
    const char *open="{\"action\":\"network\"}";
    check(open,false,false);allowed=false;check(open,true,false);allowed=true;
    check("{\"action\":\"wifi_password\"}",true,false);
    check("{\"action\":\"files\",\"path\":\"x\"}",true,false);
    check("{\"action\":\"files\",\"action\":\"desktop\"}",true,false);
    check("{\"action\":\"brightness\"}",true,false);
    check("{\"action\":\"brightness\",\"percent\":101}",true,false);
    check("{\"action\":\"brightness\",\"percent\":0.5}",true,false);
    check("{\"action\":\"brighter\",\"percent\":20}",true,false);
    assert(!calls);
    delay_ms=301;check(open,true,false);delay_ms=0;
    wifi_row=0;check(open,true,false);wifi_row=-1;assert(active==DESKTOP);
    for(int i=0;i<VC_COUNT;i++){
        char args[100];
        snprintf(args,sizeof args,"{\"action\":\"%s\"%s}",voice_actions[i],i==VC_BRIGHTNESS?",\"percent\":74":"");
        check(args,true,true);
        if(i==VC_WEATHER)assert(active==APP_WEATHER);
        if(i==VC_TOMORROW)assert(page==DAY && off==1);
        if(i==VC_NEXT_WEEK)assert(page==WEEK && off==5);
        if(i==VC_BRIGHTNESS)assert(level==4 && !auto_light);
        if(i==VC_AUTO)assert(auto_light);
        if(i==VC_BACKGROUND)assert(voice_background);
        if(i==VC_SCREEN_OFF)assert(asleep);
    }
    check(open,true,true);assert(active==APP_NET && !asleep);
    online=false;
    assert(!leo_voice_submit((VoiceCommand){VC_TIMETABLE}).ok);
    local=true;
    assert(leo_voice_submit((VoiceCommand){VC_TIMETABLE}).ok && active==APP_TABLE);
    level=2;
    assert(leo_voice_submit((VoiceCommand){VC_BRIGHTER}).ok && level==3);
    assert(leo_voice_submit((VoiceCommand){VC_SCREEN_OFF}).ok && asleep);
    assert(leo_voice_submit((VoiceCommand){VC_SCREEN_ON}).ok && !asleep);
    phase=NET_PORTAL;
    assert(!leo_voice_submit((VoiceCommand){VC_SCREEN_OFF}).ok && !asleep);
    boot_portal=true;
    assert(leo_voice_submit((VoiceCommand){VC_SCREEN_OFF}).ok && asleep && !phase);
    puts("PASS: offline local controls and offline cloud rejection");
    puts("PASS: 22 actions, schedule, session, inactive, stale, Wi-Fi, argument validation");
}
'''
with tempfile.TemporaryDirectory() as tmp:
    file=Path(tmp)/"test.c"
    file.write_text(source)
    binary=Path(tmp)/"test"
    subprocess.run(["cc","-I",str(d),"-I",str(cj),str(file),str(cj/"cJSON.c"),"-lm","-o",str(binary)],check=True)
    subprocess.run([str(binary)],check=True)
