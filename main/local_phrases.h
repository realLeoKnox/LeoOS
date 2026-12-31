#pragma once
#include <stddef.h>
#include "voice_command.h"

// MultiNet 7 Chinese expects space-separated, lower-case Pinyin.
// Only the explicit conversation phrases can authorize a new cloud connection.
typedef struct {const char *pinyin; int action,percent;} LocalPhrase;
enum { LOCAL_CHAT=VC_COUNT, LOCAL_CANCEL };
static const LocalPhrase local_phrases[]={
    {"da kai ke cheng biao",VC_TIMETABLE,0},
    {"da kai ke biao",VC_TIMETABLE,0},
    {"jin tian de ke biao",VC_TODAY,0},
    {"ming tian de ke biao",VC_TOMORROW,0},
    {"ben zhou ke biao",VC_WEEK,0},
    {"xia zhou ke biao",VC_NEXT_WEEK,0},
    {"fan hui zhuo mian",VC_DESKTOP,0},
    {"hui dao zhuo mian",VC_DESKTOP,0},
    {"tiao gao liang du",VC_BRIGHTER,0},
    {"zeng jia liang du",VC_BRIGHTER,0},
    {"liang yi dian",VC_BRIGHTER,0},
    {"tiao di liang du",VC_DIMMER,0},
    {"jiang di liang du",VC_DIMMER,0},
    {"an yi dian",VC_DIMMER,0},
    {"zui da liang du",VC_BRIGHTNESS,100},
    {"zui xiao liang du",VC_BRIGHTNESS,20},
    {"zi dong tiao guang",VC_AUTO,0},
    {"da kai zi dong tiao guang",VC_AUTO,0},
    {"xi ping",VC_SCREEN_OFF,0},
    {"guan bi ping mu",VC_SCREEN_OFF,0},
    {"guan ping",VC_SCREEN_OFF,0},
    {"liang ping",VC_SCREEN_ON,0},
    {"da kai ping mu",VC_SCREEN_ON,0},
    {"da kai huan jing jian ce",VC_ENV,0},
    {"da kai wang luo jian kong",VC_NETWORK,0},
    {"da kai xi tong she zhi",VC_SETTINGS,0},
    {"da kai xi tong xin xi",VC_SYSTEM,0},
    {"da kai zi tai jian ce",VC_MOTION,0},
    {"da kai wen jian liu lan",VC_FILES,0},
    {"liang du bai fen zhi er shi",VC_BRIGHTNESS,20},
    {"liang du bai fen zhi si shi",VC_BRIGHTNESS,40},
    {"liang du bai fen zhi liu shi",VC_BRIGHTNESS,60},
    {"liang du bai fen zhi ba shi",VC_BRIGHTNESS,80},
    {"liang du bai fen zhi yi bai",VC_BRIGHTNESS,100},
    {"da kai tian qi",VC_WEATHER,0},
    {"da kai tian qi yu bao",VC_WEATHER,0},
    {"qu xiao",LOCAL_CANCEL,0},
    {"kai shi liao tian",LOCAL_CHAT,0},
    {"jin ru dui hua",LOCAL_CHAT,0},
};
enum { LOCAL_COUNT=sizeof local_phrases/sizeof *local_phrases };
// Only examine DETECTED candidates. MN7 scores are not calibrated percentages.
static inline const LocalPhrase *local_match(int id,float score){
    if(id<1 || id>LOCAL_COUNT || !(score>=0.075f && score<=1.0f))return NULL;
    const LocalPhrase *p=&local_phrases[id-1];
    if(p->action==LOCAL_CHAT && score<0.125f)return NULL;
    return p;
}
