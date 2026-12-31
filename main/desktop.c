#include "desktop.h"
#include "lvgl.h"
#include "theme.h"
#include "launcher_assets.h"
#include <stdio.h>
#include <string.h>
#ifdef ESP_PLATFORM
#include "esp_heap_caps.h"
#endif
const AppSpec apps[APP_COUNT]={
    [APP_TABLE]={"timetable","课程表",ic_table},
    [APP_NET]={"network","网络监控",ic_net},
    [APP_FILES]={"files","文件浏览",ic_file},
    [APP_AI]={"ai","语音助手",ic_mic},
    [APP_SYSTEM]={"system","系统信息",ic_chip},
    [APP_SETTINGS]={"preferences","系统设置",ic_tune},
    [APP_ENV]={"environment","环境监测",ic_env},
    [APP_MOTION]={"motion","姿态监测",ic_motion},
    [APP_WEATHER]={"weather","天气预报",ic_weather}
};
static lv_disp_draw_buf_t buf;
static lv_disp_drv_t drv;
static lv_disp_t *disp;
static lv_obj_t *cards[APP_COUNT];
static uint16_t *output;
static int stride=320;
static void copy_pixels(lv_disp_drv_t *driver,const lv_area_t *a,lv_color_t *src){
    for(int y=a->y1;y<=a->y2;y++){
        memcpy(output+y*stride+a->x1,src,2*lv_area_get_width(a));
        src+=lv_area_get_width(a);
    }
    lv_disp_flush_ready(driver);
}
static bool init(void){
    enum { PIXELS=320*20 };
#ifdef ESP_PLATFORM
    lv_color_t *strip=heap_caps_malloc(PIXELS*sizeof(*strip),MALLOC_CAP_SPIRAM);
    if(!strip)return false;
#else
    static lv_color_t strip[PIXELS];
#endif
    lv_init();
    lv_disp_draw_buf_init(&buf,strip,NULL,PIXELS);
    lv_disp_drv_init(&drv);
    drv.hor_res=320;drv.ver_res=240;drv.draw_buf=&buf;drv.flush_cb=copy_pixels;
    disp=lv_disp_drv_register(&drv);
    if(!disp)return false;
    lv_obj_t *root=lv_scr_act();
    lv_obj_remove_style_all(root);
    lv_obj_set_style_bg_opa(root,LV_OPA_COVER,0);
    lv_obj_set_style_bg_color(root,lv_color_hex(UI_BG),0);
    lv_obj_clear_flag(root,LV_OBJ_FLAG_SCROLLABLE);
    for(int i=0;i<APP_COUNT;i++){
        lv_obj_t *c=cards[i]=lv_obj_create(root);
        lv_obj_remove_style_all(c);
        lv_obj_set_size(c,TILE_W,TILE_H);
        lv_obj_set_pos(c,TILE_X+(TILE_W+GAP)*(i%3),TILE_Y+(TILE_H+GAP)*(i/3));
        if(i>=APP_ENV){
            lv_obj_set_size(c,94,164);
            lv_obj_set_pos(c,11+102*(i-APP_ENV),36);
        }
        lv_obj_set_style_radius(c,TILE_R,0);
        lv_obj_set_style_border_opa(c,LV_OPA_COVER,0);
        lv_obj_set_style_bg_opa(c,LV_OPA_COVER,0);
    }
    return true;
}
static lv_color_t mix(uint32_t a,uint32_t b,int w){
    return lv_color_mix(lv_color_hex(b),lv_color_hex(a),(uint8_t)w);
}
static void mask(int x,int y,int w,int h,const uint8_t *src,lv_color_t ink){
    for(int j=0;j<h;j++)for(int i=0;i<w;i++){
        int k=j*w+i;
        unsigned alpha=(src[k/2]>>((k&1)?0:4))&15;
        if(!alpha || (unsigned)(x+i)>=stride || (unsigned)(y+j)>=(stride==240?320:240))continue;
        uint16_t *p=output+(y+j)*stride+x+i;
        lv_color_t bg={.full=*p};
        *p=alpha==15?ink.full:lv_color_mix(ink,bg,alpha*17).full;
    }
}
void app_icon(uint16_t *target,AppId id,int x,int y,int width,uint32_t tint){
    stride=width;
    output=target;mask(x,y,26,26,apps[id].icon,lv_color_hex(tint));
}
// The launcher font has only ASCII and three-byte CJK characters.
static void paint(int x,int y,const char *s,int w,int h,const char *chars,const uint8_t *data,lv_color_t ink){
    const int stride=(unsigned char)*chars<128?1:3;
    for(;*s;s+=stride,x+=w){
        const char *p=chars;
        while(*p && memcmp(p,s,stride))p+=stride;
        if(*p)mask(x,y,w,h,data+(p-chars)/stride*(w*h/2),ink);
    }
}
#define TYPE(x,y,str,w,h,font,col) paint(x,y,str,w,h,font##_chars,font,col)
static void box(int x,int y,int w,int h,lv_color_t c){
    for(int j=y;j<y+h;j++)for(int i=x;i<x+w;i++)output[j*stride+i]=c.full;
}
#include "weather_bar.inc"
static void status_bar(const DesktopState *s){
    static const uint8_t logo[5][7]={
        {16,16,16,16,16,16,31},{31,16,16,30,16,16,31},
        {14,17,17,17,17,17,14},{14,17,17,17,17,17,14},{15,16,16,14,1,1,30}};
    lv_color_t accent=lv_color_hex(UI_ACCENT),dim=lv_color_hex(UI_MUTED),white=lv_color_hex(UI_TEXT);
    for(int c=0;c<5;c++)for(int j=0;j<7;j++)for(int i=0;i<5;i++)
        if(logo[c][j]&(16>>i))box(13+c*13+i*2,11+j*2,2,2,c<3?white:accent);
    if(s->weather.configured)weather_bar(&s->weather);
    else if(!s->portrait)TYPE(85,10,"v0.4.0",8,16,meta,dim);
    lv_color_t signal=s->link==NET_UP?accent:s->link==NET_LOST?lv_color_hex(UI_ALERT):dim;
    int shift=s->portrait?80:0;
    bool compact=s->portrait && s->weather.configured;
    mask(compact?146:174-shift,9,18,18,ic_wifi,signal);
    if(!compact)TYPE(197-shift,10,s->link==NET_UP?"已连接":s->link==NET_WAIT?"连接中":"已断开",13,16,small,signal);
    box(247-shift,12,1,12,lv_color_hex(UI_SUBTLE));
    TYPE(260-shift,8,s->clock,10,20,clockface,white);
}
static void device_bar(const DesktopState *s){
    lv_color_t dim=lv_color_hex(UI_MUTED),accent=lv_color_hex(UI_ACCENT);
    lv_color_t ink=s->card==CARD_OK?dim:lv_color_hex(UI_ALERT);
    int dy=s->portrait?80:0;
    box(13,209+dy,stride-26,1,lv_color_hex(UI_EDGE));
    mask(12,217+dy,16,16,ic_sd,ink);
    char a[24];
    if(s->card==CARD_OK || s->card==CARD_LOW){
        snprintf(a,sizeof a,"%llu.%llu GiB",(unsigned long long)(s->available>>30),
                 (unsigned long long)((s->available*10>>30)%10));
        TYPE(34,217+dy,a,8,16,meta,ink);
        TYPE(40+8*strlen(a),217+dy,s->card==CARD_OK?"可用":"不足",13,16,small,ink);
    }else{
        TYPE(34,217+dy,"SD",8,16,meta,ink);
        TYPE(56,217+dy,s->card==CARD_MISSING?"未就绪":"异常",13,16,small,ink);
    }
    int x=146;
    for(int i=0;!s->portrait && i<APP_COUNT;i++){
        int width=i==s->focus?14:4;
        lv_color_t c=i==s->focus?accent:lv_color_hex(UI_SUBTLE);
        box(x,224,width,2,c);box(x+1,223,width-2,4,c);x+=width+6;
    }
    snprintf(a,sizeof a,"%02d / 09",s->focus+1);
    TYPE(stride-68,217+dy,a,8,16,meta,dim);
}
bool desktop_draw(uint16_t *target,const DesktopState *s){
    output=target;
    if(!disp && !init())return false;
    stride=s->portrait?240:320;
    if(drv.hor_res!=stride){
        drv.hor_res=stride;drv.ver_res=s->portrait?320:240;
        lv_disp_drv_update(disp,&drv);
        for(int i=0;i<APP_COUNT;i++){
            if(s->portrait){
                lv_obj_set_size(cards[i],i<APP_ENV?105:218,78);
                lv_obj_set_pos(cards[i],i<APP_ENV?11+113*(i%2):11,i<APP_ENV?36+85*(i/2):36+85*(i-APP_ENV));
            }else{
                lv_obj_set_size(cards[i],94,i<APP_ENV?78:164);
                lv_obj_set_pos(cards[i],i<APP_ENV?11+102*(i%3):11+102*(i-APP_ENV),i<APP_ENV?36+86*(i/3):36);
            }
        }
    }
    int weights[APP_COUNT]={0};
    weights[s->previous]=255-s->progress;
    weights[s->focus]=s->previous==s->focus || (s->previous>=APP_ENV)!=(s->focus>=APP_ENV)?255:s->progress;
    for(int i=0;i<APP_COUNT;i++){
        if((i>=APP_ENV)!=(s->focus>=APP_ENV)){
            lv_obj_add_flag(cards[i],LV_OBJ_FLAG_HIDDEN);continue;
        }
        lv_obj_clear_flag(cards[i],LV_OBJ_FLAG_HIDDEN);
        int a=weights[i];
        lv_obj_set_style_bg_color(cards[i],mix(UI_TILE,UI_FOCUS,a),0);
        lv_obj_set_style_border_width(cards[i],a>128?2:1,0);
        lv_obj_set_style_border_color(cards[i],mix(UI_EDGE,UI_ACCENT,a),0);
    }
    lv_obj_invalidate(lv_scr_act());
    lv_refr_now(disp);
    for(int i=0;i<APP_COUNT;i++){
        if((i>=APP_ENV)!=(s->focus>=APP_ENV))continue;
        if(i>=APP_ENV){
            int cx=s->portrait?120:58+102*(i-APP_ENV);
            int y=s->portrait?36+85*(i-APP_ENV):36;
            const char *chip=i==APP_ENV?"AP3216C":i==APP_MOTION?"QMA6100P":"5 DAYS";
            lv_color_t ink=lv_color_hex(weights[i]>=100?UI_INK:UI_TEXT);
            mask(s->portrait?30:cx-13,y+(s->portrait?26:32),26,26,apps[i].icon,ink);
            TYPE(s->portrait?70:cx-32,y+(s->portrait?30:75),apps[i].title,16,18,titles,ink);
            TYPE(s->portrait?213-8*(int)strlen(chip):cx-4*(int)strlen(chip),y+(s->portrait?31:106),chip,8,16,meta,lv_color_hex(weights[i]>=100?UI_INK:UI_MUTED));
            continue;
        }
        const int cx=s->portrait?63+113*(i%2):TILE_X+TILE_W/2+(i%3)*(TILE_W+GAP);
        const int y=s->portrait?36+85*(i/2):TILE_Y+(i/3)*(TILE_H+GAP);
        int a=weights[i];
        mask(cx-13,y+13-(a*2/255),26,26,apps[i].icon,lv_color_hex(a>=100?UI_INK:UI_ICON));
        int half=strlen(apps[i].title)/3*8;
        TYPE(cx-half,y+47,apps[i].title,16,18,titles,lv_color_hex(a>=100?UI_INK:UI_TEXT));
    }
    status_bar(s);device_bar(s);
    return true;
}
