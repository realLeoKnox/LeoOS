/*
 * Desktop timetable display for Alientek DNESP32S3 (ESP32-S3R8)
 * + ATK-MD0240 2.4" SPI TFT LCD (ST7789, native 240x320, used landscape 320x240).
 *
 * Data: HTTPS GET (CONFIG_TIMETABLE_URL). NTP sync, Asia/Shanghai (CST-8).
 *
 * Pin map (see README for sources):
 *   LCD MOSI=IO11  SCK=IO12  MISO=IO13(SD), SD CS=IO2  CS=IO21
 *   LCD DC=IO40 (P5 jumper cap IO_SET <-> LCD_DC must be fitted)
 *   LCD RST = XL9555 P1_2, LCD PWR(backlight) = XL9555 P1_3
 *   XL9555 I2C: SDA=IO41 SCL=IO42 addr=0x20
 */
#include <string.h>
#include <stdlib.h>
#include <time.h>
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "freertos/event_groups.h"
#include "esp_log.h"
#include "esp_wifi.h"
#include "esp_event.h"
#include "esp_netif.h"
#include "esp_netif_sntp.h"
#include "esp_http_client.h"
#include "esp_crt_bundle.h"
#include "esp_heap_caps.h"
#include "nvs_flash.h"
#include "driver/gpio.h"
#include "driver/spi_master.h"
#include "driver/i2c_master.h"
#include "esp_lcd_panel_io.h"
#include "esp_lcd_panel_vendor.h"
#include "esp_lcd_panel_ops.h"
#include "cJSON.h"
#include "font16.h"
#include "board_input.h"
#include "voice.h"
#include "sense.h"
#include "esp_timer.h"
#include "control.h"
#include "weather.h"
#include "desktop.h"
#include "motion.h"
#include "storage.h"
#include "freertos/semphr.h"

static const char *TAG = "timetable";

/* ---------------- board pins ---------------- */
#define LCD_MOSI 11
#define LCD_SCLK 12
#define LCD_MISO 13
#define LCD_CS   21
#define LCD_DC   40
#define I2C_SDA  41
#define I2C_SCL  42
#define XL9555_ADDR 0x20
#define XL_LCD_RST_BIT 2   /* P1_2 */
#define XL_LCD_PWR_BIT 3   /* P1_3 */

#ifndef CONFIG_LCD_INVERT_COLOR
#define CONFIG_LCD_INVERT_COLOR 0
#endif
#ifndef CONFIG_LCD_MIRROR_X
#define CONFIG_LCD_MIRROR_X 0
#endif
#ifndef CONFIG_LCD_MIRROR_Y
#define CONFIG_LCD_MIRROR_Y 0
#endif
#define LCD_W 320
#define LCD_H 240

/* ---------------- framebuffer ---------------- */
static int screen_angle;

#define PORTRAIT (screen_angle&1)
#define WIDTH (PORTRAIT?240:320)
#define HEIGHT (PORTRAIT?320:240)
static uint16_t *fb; /* RGB565, in PSRAM */
#define RGB565(r,g,b) ((uint16_t)(((r)&0xF8)<<8 | ((g)&0xFC)<<3 | ((b)>>3)))
#define COLOR(c) RGB565((c)>>16,((c)>>8)&255,(c)&255)
#define C_BG COLOR(UI_BG)
#define C_CARD COLOR(UI_TILE)
#define C_TEXT COLOR(UI_TEXT)
#define C_DIM COLOR(UI_MUTED)
#define C_ACC COLOR(UI_ACCENT)
#define C_WARN COLOR(UI_ALERT)
#define C_INK COLOR(UI_INK)
static uint16_t blend565(uint16_t b,uint16_t f,unsigned a){
    if(a==15)return f;
    unsigned k=15-a;
    return ((((f>>11)*a+(b>>11)*k+7)/15)<<11) |
           (((((f>>5)&63)*a+((b>>5)&63)*k+7)/15)<<5) |
           (((f&31)*a+(b&31)*k+7)/15);
}

static void fb_fill(uint16_t c){ for(int i=0;i<LCD_W*LCD_H;i++) fb[i]=c; }
static void fb_rect(int x,int y,int w,int h,uint16_t c){
    for(int j=y;j<y+h;j++){ if(j<0||j>=HEIGHT) continue;
        for(int i=x;i<x+w;i++){ if(i<0||i>=WIDTH) continue; fb[j*WIDTH+i]=c; } }
}
static const font16_glyph_t *glyph(uint32_t cp){
    int lo=0, hi=FONT16_COUNT-1;
    while(lo<=hi){ int m=(lo+hi)/2;
        if(font16_glyphs[m].cp==cp) return &font16_glyphs[m];
        if(font16_glyphs[m].cp<cp) lo=m+1; else hi=m-1; }
    return NULL;
}
/* decode one UTF-8 char, return bytes consumed */
static int utf8_next(const char *s, uint32_t *cp){
    unsigned char c=(unsigned char)s[0];
    if(c<0x80){ *cp=c; return 1; }
    if((c&0xE0)==0xC0 && s[1]){ *cp=((c&0x1F)<<6)|((unsigned char)s[1]&0x3F); return 2; }
    if((c&0xF0)==0xE0 && s[1] && s[2]){ *cp=((c&0x0F)<<12)|(((unsigned char)s[1]&0x3F)<<6)|((unsigned char)s[2]&0x3F); return 3; }
    if((c&0xF8)==0xF0 && s[1] && s[2] && s[3]){ *cp=((c&0x07)<<18)|(((unsigned char)s[1]&0x3F)<<12)|(((unsigned char)s[2]&0x3F)<<6)|((unsigned char)s[3]&0x3F); return 4; }
    *cp='?'; return 1;
}
static int text_width(const char *s,int scale){
    int w=0; while(*s){ uint32_t cp; int n=utf8_next(s,&cp);
        const font16_glyph_t *g=glyph(cp); w += (g?g->adv:16)*scale; s+=n; }
    return w;
}
/* draw UTF-8 text, scale 1 or 2; returns x after text. Unknown glyph = hollow box. */
static int draw_text(int x,int y,const char *s,uint16_t color,int scale){
    while(*s){ uint32_t cp; int n=utf8_next(s,&cp); s+=n;
        const font16_glyph_t *g=glyph(cp);
        int adv=(g?g->adv:16)*scale;
        if(g){
            for(int row=0;row<16;row++)for(int col=0;col<g->adv;col++){
                int idx=row*g->adv+col;
                unsigned a=(g->bits[idx/2]>>((idx&1)?0:4))&15;
                if(!a)continue;
                for(int dy=0;dy<scale;dy++)for(int dx=0;dx<scale;dx++){
                    int px=x+col*scale+dx,py=y+row*scale+dy;
                    if((unsigned)px>=WIDTH || (unsigned)py>=HEIGHT)continue;
                    uint16_t *v=fb+py*WIDTH+px;
                    *v=blend565(*v,color,a);
                }
            }
        } else { /* unknown char box */
            fb_rect(x,y,adv,scale,color); fb_rect(x,y+15*scale,adv,scale,color);
            fb_rect(x,y,scale,16*scale,color); fb_rect(x+adv-scale,y,scale,16*scale,color);
        }
        x+=adv;
        if(x>=WIDTH) break;
    }
    return x;
}
static void draw_text_clip(int x,int y,const char *s,uint16_t color,int max_x){
    char buf[160]; size_t len=strlen(s); if(len>=sizeof(buf)) len=sizeof(buf)-1;
    memcpy(buf,s,len); buf[len]=0;
    while(len>0 && x+text_width(buf,1)>max_x){ /* trim last utf8 char */
        len--; while(len>0 && ((unsigned char)buf[len]&0xC0)==0x80) len--; buf[len]=0;
    }
    draw_text(x,y,buf,color,1);
}

/* ---------------- XL9555 (LCD RST/PWR) ---------------- */
static i2c_master_dev_handle_t xl_dev;
static uint8_t xl_out1 = 0x00;
static esp_err_t xl_write_reg(uint8_t reg,uint8_t val){
    uint8_t buf[2]={reg,val};
    return i2c_master_transmit(xl_dev,buf,2,1000);
}
static i2c_master_bus_handle_t bus;
static esp_err_t xl9555_init(void){
    i2c_master_bus_config_t bus_cfg={ .i2c_port=I2C_NUM_0,.sda_io_num=I2C_SDA,.scl_io_num=I2C_SCL,
        .clk_source=I2C_CLK_SRC_DEFAULT,.glitch_ignore_cnt=7,
        .flags={.enable_internal_pullup=true} };

    ESP_ERROR_CHECK(i2c_new_master_bus(&bus_cfg,&bus));
    i2c_device_config_t dev_cfg={ .dev_addr_length=I2C_ADDR_BIT_LEN_7,
        .device_address=XL9555_ADDR,.scl_speed_hz=400000 };
    esp_err_t err=i2c_master_bus_add_device(bus,&dev_cfg,&xl_dev);
    if(err!=ESP_OK) return err;
    /* config regs: 0x06=port0, 0x07=port1; 1=input 0=output.
       Only P1_2 (RST) and P1_3 (PWR) become outputs; everything else stays input. */
    err=xl_write_reg(0x06,0xFF); if(err) return err;
    err=xl_write_reg(0x07,(uint8_t)~((1<<XL_LCD_RST_BIT)|(1<<XL_LCD_PWR_BIT)));
    if(err==ESP_OK) board_input_init(bus,xl_dev);
    return err;
}
static void xl_lcd_pin(int bit,int level){
    if(level) xl_out1|=(1<<bit); else xl_out1&=~(1<<bit);
    xl_write_reg(0x03,xl_out1); /* output port1 */
}

/* ---------------- LCD ---------------- */
static esp_lcd_panel_handle_t panel;
#define STRIPE_ROWS 16
static uint16_t *stripe;
static SemaphoreHandle_t drawn;
static bool done_cb(esp_lcd_panel_io_handle_t io,esp_lcd_panel_io_event_data_t *ev,void *ctx){
    BaseType_t wake=pdFALSE;
    xSemaphoreGiveFromISR(drawn,&wake);
    return wake==pdTRUE;
}
static void lcd_init(void){
    stripe=heap_caps_malloc(LCD_W*STRIPE_ROWS*sizeof(uint16_t),MALLOC_CAP_DMA|MALLOC_CAP_INTERNAL);
    ESP_ERROR_CHECK(stripe?ESP_OK:ESP_ERR_NO_MEM);
    drawn=xSemaphoreCreateBinary();
    ESP_ERROR_CHECK(drawn?ESP_OK:ESP_ERR_NO_MEM);
    spi_bus_config_t bus={ .mosi_io_num=LCD_MOSI,.miso_io_num=LCD_MISO,.sclk_io_num=LCD_SCLK,
        .quadwp_io_num=-1,.quadhd_io_num=-1,.max_transfer_sz=LCD_W*STRIPE_ROWS*2 };
    ESP_ERROR_CHECK(spi_bus_initialize(SPI2_HOST,&bus,SPI_DMA_CH_AUTO));
    ESP_ERROR_CHECK(gpio_set_level(LCD_CS,1));
    ESP_ERROR_CHECK(gpio_set_direction(LCD_CS,GPIO_MODE_OUTPUT));
    storage_mount();
    esp_lcd_panel_io_handle_t io=NULL;
    esp_lcd_panel_io_spi_config_t io_cfg={ .dc_gpio_num=LCD_DC,.cs_gpio_num=LCD_CS,
        .pclk_hz=40*1000*1000,.lcd_cmd_bits=8,.lcd_param_bits=8,.spi_mode=0,.trans_queue_depth=7,.on_color_trans_done=done_cb };
    ESP_ERROR_CHECK(esp_lcd_new_panel_io_spi((esp_lcd_spi_bus_handle_t)SPI2_HOST,&io_cfg,&io));
    esp_lcd_panel_dev_config_t pcfg={ .reset_gpio_num=-1,
        .rgb_ele_order=LCD_RGB_ELEMENT_ORDER_RGB,.bits_per_pixel=16,
        /* SPI sends the low byte first from the ESP32-S3 uint16_t framebuffer. */
        .data_endian=LCD_RGB_DATA_ENDIAN_LITTLE };
    ESP_ERROR_CHECK(esp_lcd_new_panel_st7789(io,&pcfg,&panel));
    /* hardware reset via XL9555, then backlight on */
    xl_lcd_pin(XL_LCD_RST_BIT,0); vTaskDelay(pdMS_TO_TICKS(20));
    xl_lcd_pin(XL_LCD_RST_BIT,1); vTaskDelay(pdMS_TO_TICKS(120));
    ESP_ERROR_CHECK(esp_lcd_panel_init(panel));
    ESP_ERROR_CHECK(esp_lcd_panel_invert_color(panel, CONFIG_LCD_INVERT_COLOR));
    ESP_ERROR_CHECK(esp_lcd_panel_swap_xy(panel,true));
    ESP_ERROR_CHECK(esp_lcd_panel_mirror(panel,CONFIG_LCD_MIRROR_X,CONFIG_LCD_MIRROR_Y));
    ESP_ERROR_CHECK(esp_lcd_panel_disp_on_off(panel,true));
    xl_lcd_pin(XL_LCD_PWR_BIT,1);
}
#include "sensor_manager.h"
#include "presenter.inc"

/* ---------------- timetable data ---------------- */
#define MAX_COURSES 64
typedef struct {
    char name[64]; char teacher[32]; char location[64];
    char start[8]; char end[8];
    int weekday;              /* 1=Mon .. 7=Sun */
    uint32_t weeks_mask;      /* bit w set => course runs in teaching week w */
} course_t;
static struct {int course,week; char place[96];} changes[128];
static int change_count;
static course_t courses[MAX_COURSES];
static int course_count=0;
static char semester_start[16]="2026-09-14";
static int total_weeks=17;
static char class_label[120]="";
static bool data_ready=false;
static char last_fetch_str[32]="";
static SemaphoreHandle_t data_lock;

static void copy_str(char *dst,size_t n,const cJSON *obj,const char *key){
    const cJSON *v=cJSON_GetObjectItemCaseSensitive(obj,key);
    if(cJSON_IsString(v) && v->valuestring) strlcpy(dst,v->valuestring,n);
}
static bool parse_timetable(const char *json){
    cJSON *root=cJSON_Parse(json);
    if(!root){ ESP_LOGE(TAG,"JSON parse failed"); return false; }
    cJSON *data=cJSON_GetObjectItemCaseSensitive(root,"data");
    cJSON *settings=data?cJSON_GetObjectItemCaseSensitive(data,"settings"):NULL;
    cJSON *arr=data?cJSON_GetObjectItemCaseSensitive(data,"courses"):NULL;
    if(!settings || !cJSON_IsArray(arr) || !cJSON_GetArraySize(arr) || cJSON_IsFalse(cJSON_GetObjectItem(root,"ok")) || cJSON_GetArraySize(arr)>MAX_COURSES){ cJSON_Delete(root); return false; }
    if(data_lock) xSemaphoreTake(data_lock,portMAX_DELAY);
    copy_str(semester_start,sizeof(semester_start),settings,"semester_start_date");
    cJSON *tw=cJSON_GetObjectItemCaseSensitive(settings,"total_weeks");
    if(cJSON_IsNumber(tw)) total_weeks=tw->valueint;
    cJSON *ctx=cJSON_GetObjectItemCaseSensitive(data,"context");
    cJSON *scope=ctx?cJSON_GetObjectItemCaseSensitive(ctx,"effective_scope"):NULL;
    if(scope){
        char major[48]="",grade[48]="",cls[24]="";
        copy_str(major,sizeof(major),scope,"major");
        copy_str(grade,sizeof(grade),scope,"grade");
        copy_str(cls,sizeof(cls),scope,"class_name");
        snprintf(class_label,sizeof(class_label),"%s %s%s",major,grade,cls);
    }
    course_count=0;
    change_count=0;
    cJSON *it;
    cJSON_ArrayForEach(it,arr){
        if(course_count>=MAX_COURSES) break;
        course_t *c=&courses[course_count]; memset(c,0,sizeof(*c));
        copy_str(c->name,sizeof(c->name),it,"course_name");
        copy_str(c->teacher,sizeof(c->teacher),it,"teacher");
        copy_str(c->location,sizeof(c->location),it,"location");
        copy_str(c->start,sizeof(c->start),it,"start_time");
        copy_str(c->end,sizeof(c->end),it,"end_time");
        cJSON *wd=cJSON_GetObjectItemCaseSensitive(it,"weekday");
        c->weekday=cJSON_IsNumber(wd)?wd->valueint:0;
        cJSON *weeks=cJSON_GetObjectItemCaseSensitive(it,"weeks");
        if(cJSON_IsArray(weeks)){ cJSON *w;
            cJSON_ArrayForEach(w,weeks) if(cJSON_IsNumber(w)&&w->valueint>=1&&w->valueint<=31)
                c->weeks_mask|=(1u<<w->valueint);
        }
        cJSON *change;
        cJSON_ArrayForEach(change,cJSON_GetObjectItemCaseSensitive(it,"changes")){
            cJSON *week=cJSON_GetObjectItemCaseSensitive(change,"week");
            cJSON *place=cJSON_GetObjectItemCaseSensitive(change,"location");
            if(change_count<128 && cJSON_IsNumber(week) && cJSON_IsString(place) && place->valuestring[0]){
                changes[change_count].course=course_count;
                changes[change_count].week=week->valueint;
                strlcpy(changes[change_count++].place,place->valuestring,96);
            }
        }
        course_count++;
    }
    cJSON_Delete(root);
    data_ready=course_count>0;
    int parsed=course_count;
    if(data_lock) xSemaphoreGive(data_lock);
    ESP_LOGI(TAG,"parsed %d courses, semester_start=%s",parsed,semester_start);
    return parsed>0;
}

/* days since civil epoch (Howard Hinnant algorithm) */
static long days_from_civil(int y,int m,int d){
    y-=m<=2; long era=(y>=0?y:y-399)/400;
    unsigned yoe=(unsigned)(y-era*400);
    unsigned doy=(153*(m+(m>2?-3:9))+2)/5+d-1;
    unsigned doe=yoe*365+yoe/4-yoe/100+doy;
    return era*146097+(long)doe-719468;
}
static int teaching_week(const struct tm *now){
    int y,m,d;
    if(sscanf(semester_start,"%d-%d-%d",&y,&m,&d)!=3) return 0;
    long diff=days_from_civil(now->tm_year+1900,now->tm_mon+1,now->tm_mday)-days_from_civil(y,m,d);
    if(diff<0) return 0;
    return (int)(diff/7)+1;
}
static int cmp_course_start(const void *a,const void *b){
    course_t *const *left=a, *const *right=b;
    return strcmp((*left)->start,(*right)->start);
}
/* collect courses for a given date offset (0=today); returns count, sorted */
static int courses_on(int day_offset,const struct tm *now,course_t **out,int max){
    struct tm tmp=*now;
    time_t t=mktime(&tmp)+day_offset*86400;
    struct tm dt; localtime_r(&t,&dt);
    int week=teaching_week(&dt);
    int wd=dt.tm_wday==0?7:dt.tm_wday; /* 1=Mon..7=Sun */
    int n=0;
    for(int i=0;i<course_count && n<max;i++){
        course_t *c=&courses[i];
        if(c->weekday==wd && week>=1 && week<=total_weeks && week<=31 && (c->weeks_mask&(1u<<week)))
            out[n++]=c;
    }
    qsort(out,n,sizeof(course_t*),cmp_course_start);
    return n;
}

/* ---------------- WiFi + NTP + HTTP ---------------- */
#include "provision.h"
static bool time_synced(void){ return time(NULL)>1700000000; }
static void ntp_sync(void){
    setenv("TZ","CST-8",1); tzset();
    esp_sntp_config_t cfg=ESP_NETIF_SNTP_DEFAULT_CONFIG_MULTIPLE(2,
        ESP_SNTP_SERVER_LIST("cn.pool.ntp.org","pool.ntp.org"));
    esp_netif_sntp_init(&cfg);

}

static bool overflow;
static char *http_buf; static int http_len;
static esp_err_t http_event(esp_http_client_event_t *e){
    if(e->event_id==HTTP_EVENT_ON_DATA){
        if(http_len+e->data_len<65536){
            memcpy(http_buf+http_len,e->data,e->data_len);
            http_len+=e->data_len; http_buf[http_len]=0;
        }else overflow=true;
    }
    return ESP_OK;
}
static bool fetch_timetable(void){
    if(!http_buf) http_buf=heap_caps_malloc(65536,MALLOC_CAP_SPIRAM);
    if(!http_buf) return false;
    overflow=false; http_len=0; http_buf[0]=0;
    esp_http_client_config_t cfg={ .url=CONFIG_TIMETABLE_URL,
        .event_handler=http_event,.crt_bundle_attach=esp_crt_bundle_attach,
        .timeout_ms=20000,.buffer_size=4096 };
    esp_http_client_handle_t client=esp_http_client_init(&cfg);
    if(!client) return false;
    esp_err_t err=esp_http_client_perform(client);
    int status=esp_http_client_get_status_code(client);
    esp_http_client_cleanup(client);
    if(overflow || err!=ESP_OK || status!=200){
        ESP_LOGE(TAG,"fetch failed err=%s status=%d",esp_err_to_name(err),status);
        return false;
    }
    return true;
}
#include "ui.h"
int timetable_mcp_query(int day_offset,bool full_week,char *out,int cap){
    if(cap<=0) return 0;
    out[0]=0;
    if(day_offset<-60) day_offset=-60;
    if(day_offset>60) day_offset=60;
    time_t now_ts=time(NULL);
    struct tm t; localtime_r(&now_ts,&t);
    if(data_lock) xSemaphoreTake(data_lock,portMAX_DELAY);
    if(!data_ready){
        if(data_lock) xSemaphoreGive(data_lock);
        return snprintf(out,cap,"课表数据尚未同步完成。");
    }
    int pos=0;
    int cur_w=teaching_week(&t);
    pos+=snprintf(out+pos,pos<cap?cap-pos:0,"当前时间: %04d-%02d-%02d %02d:%02d 周%s (第%d/%d教学周)%s%s\n",
        t.tm_year+1900,t.tm_mon+1,t.tm_mday,t.tm_hour,t.tm_min,wd[t.tm_wday],
        cur_w,total_weeks,class_label[0]?" 班级: ":"",class_label);
    course_t *a[MAX_COURSES];
    int start_off=full_week?first_day(t,day_offset):day_offset;
    int days=full_week?7:1;
    for(int d=0;d<days && pos<cap-64;d++){
        int cur_off=start_off+d;
        struct tm dt=at(t,cur_off);
        int w=teaching_week(&dt);
        int n=courses_on(cur_off,&t,a,MAX_COURSES);
        pos+=snprintf(out+pos,pos<cap?cap-pos:0,"%04d-%02d-%02d 周%s (第%d周): %d节课\n",
            dt.tm_year+1900,dt.tm_mon+1,dt.tm_mday,wd[dt.tm_wday],w,n);
        for(int i=0;i<n && pos<cap-64;i++){
            course_t *c=a[i];
            pos+=snprintf(out+pos,pos<cap?cap-pos:0,"  %d. %s-%s %s | 教室:%s | 教师:%s\n",
                i+1,c->start,c->end,c->name,room(c,w),c->teacher);
        }
    }
    if(!full_week && day_offset==0 && pos<cap-96){
        int now_m=t.tm_hour*60+t.tm_min, n0=courses_on(0,&t,a,MAX_COURSES), focus=0, d=0;
        while(focus<n0 && minutes(a[focus]->end)<=now_m) focus++;
        bool live=focus<n0 && minutes(a[focus]->start)<=now_m;
        course_t *next_c=live?a[focus]:upcoming(t,&d);
        if(next_c){
            struct tm ndt=at(t,d);
            pos+=snprintf(out+pos,pos<cap?cap-pos:0,"%s: %02d-%02d 周%s %s-%s %s (%s)\n",
                live?"正在上课":"下一节课",ndt.tm_mon+1,ndt.tm_mday,wd[ndt.tm_wday],
                next_c->start,next_c->end,next_c->name,room(next_c,teaching_week(&ndt)));
        }
    }
    if(data_lock) xSemaphoreGive(data_lock);
    return pos;
}
enum { FETCH_TABLE=1,FETCH_WEATHER=2 };
static TaskHandle_t worker;
static QueueHandle_t results;
static void download(void *ctx){
    for(;;){
        uint32_t jobs=0;
        xTaskNotifyWait(0,UINT32_MAX,&jobs,portMAX_DELAY);
        if(jobs&FETCH_TABLE){
            bool ok=fetch_timetable();
            xQueueSend(results,&ok,portMAX_DELAY);
        }
        if(jobs&FETCH_WEATHER)weather_fetch();
    }
}
static uint32_t millis_now(void);
static VoiceUI voice;
static int64_t hide_until;
static bool speaking(void){return voice.mode>=V_OPEN;}
#include "voice_command.h"
#include "voice_layer.inc"
static TickType_t interacted,notice_at;
static int64_t control_until;
static bool dirty=true,ambient_sleep,peek;
static uint32_t last_input,manual_off;
static uint32_t millis_now(void){return (uint32_t)(esp_timer_get_time()/1000);}
static void set_awake(bool awake,const char *reason){
    asleep=!awake;
    xl_lcd_pin(XL_LCD_PWR_BIT,awake);
    dirty=true;
    ESP_LOGI("sense","screen %s %s",awake?"on":"off",reason);
}
#include "leo.inc"
#include "companion.inc"
#include "voice_actions.inc"
static void execute(int key,bool held,struct tm t){
    if(speaking() && (key==POWER || key==BACK || key==KEY_OK || key==ZERO || key==MENU)){
        voice_cancel();return;
    }
    if(voice.mode==V_BIND && esp_timer_get_time()>hide_until && net_phase()==NET_NORMAL){
        voice_cancel();hide_until=esp_timer_get_time()+60000000;dirty=true;
        if(key==BACK) return;
    }
    if(!asleep && net_phase()!=NET_NORMAL){
        if(key==BACK || key==ZERO){
            net_cancel();go(HOME,0);dirty=true;
        }
        return;
    }
    if(asleep && key!=POWER){
        set_awake(true,"input");
        if(key<K_DESK){last_input=millis_now();peek=ambient_sleep=false;return;}
    }
    peek=ambient_sleep=false;last_input=millis_now();
    interacted=xTaskGetTickCount();dirty=true;
    if(held && key==KEY_OK && active==APP_WEATHER && wifi_row<0){
        weather_overview=!weather_overview;weather_slot=0;return;
    }
    if(held && key==MENU){if(data_ready)refresh=true;return;}
    if(key==K_AUTO){auto_light=true;return;}
    if(shell_input(key))return;
    if((held && key==ZERO) || (!data_ready && key==MENU) ||
       (active==APP_TABLE && page==SETTINGS && option==5 && key==KEY_OK)){
        setup_start();return;
    }
    if(!data_ready && key!=POWER && key!=PLUS && key!=MINUS)return;
    bool dark=asleep;
    peek=false;ambient_sleep=false;
    last_input=millis_now();
    action(key,held,t);
    if(dark!=asleep){
        manual_off=last_input;
        set_awake(!asleep,"key");
    }
    notice_at=interacted=xTaskGetTickCount();
    dirty=true;
    ESP_LOGI(TAG,"key=%02x held=%d page=%d day=%d row=%d level=%d dark=%d",key,held,page,off,row,level,asleep);
}
static void local_controls(struct tm t){
    static Sense sense;
    static Button boot_btn;
    static uint32_t logged;
    static int last_ps, last_als;
    uint32_t now=millis_now();
    int bk=key_sample(&boot_btn,gpio_get_level(GPIO_NUM_0)==0?1:0,now);
    if(bk){
        ESP_LOGI("sense","BOOT %s",bk>4?"long":"short");
        last_input=now;peek=false;ambient_sleep=false;
        if(speaking()) voice_cancel();
        else if(net_phase()==NET_NORMAL){
            if(asleep) set_awake(true,"boot");
            if(bk>4){
                show_pin=!(control_until && show_pin);
                control_until=show_pin?esp_timer_get_time()+20000000:0;
                dirty=true;
            }else voice_click();
        }
    }
    int k=board_button(now);
    if(k){
        bool held=k>4;
        if(control_until){control_until=0;dirty=true;return;}
        int id=(k-1)%4;
        int code=id==0?PREV:id==1?NEXT:id==2?KEY_OK:BACK;
        if(asleep){code=POWER;held=false;}
        else if(id>=2 && held && !(id==2 && active==APP_WEATHER && wifi_row<0)){
            code=id==2?MENU:POWER;held=false;
        }
        else if(id<2 && !held && active==APP_TABLE && (page==SETTINGS || page==DETAIL || page==WEEK))
            code=id==0?UP:DOWN;
        execute(code,held,t);
    }
    int angle=sensors()->angle;
    bool sample=sensors_poll(now);
    if(angle!=sensors()->angle)dirty=true;
    if(sensors_take_lift() && asleep && now-manual_off>=1200 && net_phase()==NET_NORMAL && !speaking()){
        peek=true;last_input=now;ambient_sleep=false;set_awake(true,"lift");
    }
    if(!sample && sensor_ok==sensors()->light_ok){
        if(!sensor_ok && peek && now-last_input>=30000){peek=false;set_awake(false,"peek timeout");}
        return;
    }
    sensor_ok=sensors()->light_ok;
    const SensorState *v=sensors();
    if(!sensor_ok){
        sense=(Sense){0};
        if(auto_light) level=5;
        if(ambient_sleep) set_awake(true,"sensor offline");
        ambient_sleep=false;dirty=true;return;
    }
    bool wave=sense_update(&sense,v->als,v->ps,now);
    if(now-logged>=10000 || abs(last_ps-v->ps)>30 || abs(last_als-v->als)>50 || wave){
        ESP_LOGI("sense","ALS=%d PS=%d base=%d level=%d wave=%d",v->als,v->ps,sense.baseline,sense.target,wave);
        logged=now;last_ps=v->ps;last_als=v->als;
    }
    if(auto_light && level!=sense.target){
        level=sense.target;dirty=true;
        ESP_LOGI("sense","brightness=%d",level);
    }
    if(net_phase()!=NET_NORMAL || speaking()){last_input=now;return;}
    if(peek && wave) last_input=now;
    if(asleep){
        if(wave && now-manual_off>=1200){
            peek=true;last_input=now;ambient_sleep=false;
            set_awake(true,"wave");
        }else if(ambient_sleep && (!auto_light || sense.bright_samples>=20)){
            ambient_sleep=false;last_input=now;set_awake(true,"daylight");
        }
    }else if(data_ready && auto_light && sense.low &&
             now-sense.since_low>=60000 && now-last_input>=60000){
        ambient_sleep=true;peek=false;set_awake(false,"dark");
    }else if(peek && now-last_input>=30000){
        peek=false;ambient_sleep=auto_light && sense.low;
        set_awake(false,"peek timeout");
    }
}
static void setup_screen(void){
    char b[48];
    fb_fill(C_BG);
    label(14,12,"WiFi 配网",C_ACC);
    if(net_phase()==NET_PORTAL){
        int sec=net_remaining();
        snprintf(b,sizeof b,"%d:%02d",sec/60,sec%60);
        right(WIDTH-14,12,b,AMBER);
        label(14,44,"1  手机连接热点",C_DIM);
        label(22,69,net_name(),C_TEXT);
        block(12,93,WIDTH-24,43,C_CARD);
        draw_text(22,100,net_pin(),C_TEXT,2);
        right(WIDTH-20,107,"密码",C_ACC);
        label(14,150,"2  浏览器打开",C_DIM);
        label(22,175,"http://192.168.4.1",C_TEXT);
        if(net_ble()) snprintf(b,sizeof b,"BLE  PROV_%s   PoP = WiFi PIN",net_name()+10);
        else snprintf(b,sizeof b,"KEY3  /  BACK");
        if(PORTRAIT && net_ble()){
            snprintf(b,sizeof b,"BLE  PROV_%s",net_name()+10);
            label(14,246,"PoP = WiFi PIN",C_DIM);
        }
        label(14,212,b,C_DIM);
    }else if(net_phase()==NET_SAVED){
        label(18,98,"连接成功   WiFi 已保存",C_ACC);
        label(18,135,"正在返回",C_TEXT);
    }else if(net_phase()==NET_ERROR){
        label(18,98,"配网失败  未更改配置",AMBER);
        label(18,135,"检查网络和密码后重试",C_TEXT);
    }else{
        label(18,98,"正在连接网络...",C_TEXT);
        label(18,135,"请稍候  返回键取消",C_DIM);
    }
}
void app_main(void){
    esp_err_t err=nvs_flash_init();
    ESP_ERROR_CHECK(err);
    weather_init();
    QueueHandle_t keys=xQueueCreate(16,sizeof(KeyEvent));
    results=xQueueCreate(1,sizeof(bool));
    data_lock=xSemaphoreCreateMutex();
    fb=heap_caps_malloc(LCD_W*LCD_H*2,MALLOC_CAP_SPIRAM);
    ESP_ERROR_CHECK(fb && keys && results && data_lock?ESP_OK:ESP_ERR_NO_MEM);
    gpio_config_t boot_cfg={.pin_bit_mask=1ULL<<GPIO_NUM_0,.mode=GPIO_MODE_INPUT,.pull_up_en=GPIO_PULLUP_ENABLE};
    ESP_ERROR_CHECK(gpio_config(&boot_cfg));
    ESP_ERROR_CHECK(xl9555_init());
    lcd_init();
    ESP_ERROR_CHECK(xTaskCreate(present_task,"lcd_tx",3584,NULL,3,&presenter)==pdPASS?ESP_OK:ESP_ERR_NO_MEM);
    ESP_LOGI("LeoOS","desktop 0.4.0 LVGL 8.3.10");
    voice_requests=xQueueCreate(1,sizeof(VoiceRequest));
    voice_replies=xQueueCreate(1,sizeof(VoiceReply));
    if(!voice_requests || !voice_replies)ESP_LOGW("voice","control unavailable");
    voice_start(bus,xl_dev);
    net_init();
    boot_portal=net_phase()==NET_PORTAL;
    ESP_ERROR_CHECK(xTaskCreate(download,"fetch",10240,NULL,3,&worker)==pdPASS?ESP_OK:ESP_ERR_NO_MEM);
    TickType_t last=0;
    const bool timetable_enabled=CONFIG_TIMETABLE_URL[0] &&
        strcmp(CONFIG_TIMETABLE_URL,"https://example.invalid/api/timetable")!=0;
    bool started=false,attempted=false,first_fetch_done=!timetable_enabled;
    time_t prior=0;
    bool was_connected=false;
    LinkState link=NET_WAIT;
    Motion motion={0};
    int verified=-1;
    for(;;){
        KeyEvent e;
        bool got=xQueueReceive(keys,&e,pdMS_TO_TICKS(20));
        TickType_t tick=xTaskGetTickCount();
        time_t now=time(NULL);
        if(net_poll()){
            boot_portal=net_phase()==NET_PORTAL;
            if(boot_portal)wifi_row=-1;
            if(net_phase()==NET_PORTAL && asleep){
                ambient_sleep=false;peek=false;set_awake(true,"setup");
            }
            dirty=true;
            if(net_phase()==NET_SAVED) refresh=true;
        }
        online=net_online();
        // Gate only cloud dialogue on the first fetch. Local commands always run.
        voice_enable(first_fetch_done && online && time_synced() && net_phase()==NET_NORMAL);
        VoiceUI next_voice=voice_status();
        if(next_voice.mode!=voice.mode || strcmp(voice.code,next_voice.code)){
            bool starting=!speaking() && next_voice.mode>=V_OPEN;
            voice=next_voice;dirty=true;
            if(starting || voice.mode==V_BIND){
                if(!voice_background || voice.mode==V_BIND){
                    peek=false;ambient_sleep=false;
                    if(asleep)set_awake(true,"voice");
                }
            }
            if(voice.mode==V_IDLE)interacted=tick;
        }
        if(online && !started){ntp_sync();started=true;dirty=true;}
        struct tm t;localtime_r(&now,&t);
        bool enabled=online && net_phase()==NET_NORMAL;
        control_poll(keys,enabled,page,level,asleep,auto_light,data_ready,syncing,app_name(),focus,net_saved_count(),wifi_row,wifi_confirm && wifi_row>=0);
        if(companion_boot && control_online()){
            companion_boot=false;
            if(!got && !asleep && !speaking() && active==DESKTOP && wifi_row<0 && !control_until){
                show_pin=false;
                control_until=esp_timer_get_time()+30000000;
                dirty=true;
            }
        }
        if(got && enabled) execute(e.key,e.held,t);
        local_controls(t);
        // A valid offline operation may dismiss the automatic boot fallback.
        // Explicit pairing, submitted credentials and PIN screens stay protected.
        if(boot_portal && net_phase()!=NET_PORTAL)boot_portal=false;
        poll_voice_commands(t);
        if(control_until && (esp_timer_get_time()>=control_until || !control_online() || got || speaking() || asleep || net_phase()!=NET_NORMAL)){
            control_until=0;dirty=true;
        }
        tick=xTaskGetTickCount();
        if(!speaking() && active==APP_TABLE && page!=HOME && tick-interacted>pdMS_TO_TICKS(60000)){
            go(HOME,0);dirty=true;ESP_LOGI(TAG,"idle home");
        }
        if(notice[0] && tick-notice_at>pdMS_TO_TICKS(1800)){notice[0]=0;dirty=true;}
        bool ok;
        if(xQueueReceive(results,&ok,0)){
            first_fetch_done=true;
            failed=!ok || !parse_timetable(http_buf);
            if(!failed) strftime(last_fetch_str,sizeof last_fetch_str,"%H:%M",&t);
            syncing=false;last=tick;dirty=true;
            say(failed?"同步失败":"课表已更新"); notice_at=tick;
        }
        if(!timetable_enabled)refresh=false;
        if(refresh && (!online || syncing)){
            say(online?"正在同步":"网络未连接");refresh=false;dirty=true;
        }
        if(timetable_enabled && online && time_synced() && !syncing &&
            (!attempted || refresh || tick-last>=pdMS_TO_TICKS((failed?2:CONFIG_FETCH_INTERVAL_MIN)*60000))){
            syncing=true;attempted=true;refresh=false;dirty=true;
            xTaskNotify(worker,FETCH_TABLE,eSetBits);
        }else if(enabled && first_fetch_done && time_synced() && !syncing && !speaking() && weather_schedule()){
            xTaskNotify(worker,FETCH_WEATHER,eSetBits);
        }
        static uint32_t redraw;
        if((((voice.mode==V_LISTEN || voice.mode==V_LOCAL) && !voice_background) || active==APP_ENV || active==APP_MOTION || active==APP_AI) && millis_now()-redraw>=180){dirty=true;redraw=millis_now();}
        uint32_t stamp=millis_now();
        if(online)was_connected=true;
        LinkState next_link=online?NET_UP:(was_connected || stamp>=30000)?NET_LOST:NET_WAIT;
        if(next_link!=link){link=next_link;dirty=true;verified=-1;}
        bool normal=!asleep && net_phase()==NET_NORMAL && !control_until && !speaking() &&
                    !(voice.mode==V_BIND && esp_timer_get_time()>hide_until);
        if(!normal){motion.valid=false;verified=-1;}
        else if(motion_tick(&motion,active,focus,stamp))dirty=true;
        if(!asleep && can_draw() && (dirty || now!=prior)){
            if(screen_angle!=sensors()->angle)verified=-1;
            screen_angle=sensors()->angle;
            int progress=normal?motion_sample(&motion,stamp):255;
            int slide=normal && motion.entering?(255-progress)*10/255:0;
            bool desk=normal && active==DESKTOP;
            if(net_phase()!=NET_NORMAL) setup_screen();
            else if(control_until)companion_draw();
            else if(voice.mode==V_BIND && esp_timer_get_time()>hide_until)draw_voice_binding();
            else if(wifi_row>=0){wifi_draw();screen_dim();}
            else if(active!=APP_TABLE){
                shell_draw(t,link,motion.previous,progress);
                screen_dim();
            }
            else if(data_ready) render(t);
            else if(!timetable_enabled){
                fb_fill(C_BG);
                centered(HEIGHT/2-48,"课程表未配置",C_ACC);
                centered(HEIGHT/2-12,"请在编译时设置课表地址",C_TEXT);
                centered(HEIGHT/2+28,"KEY3 返回桌面",C_DIM);
            }
            else{
                fb_fill(C_BG); label(18,70,"课序   /   TIMETABLE",C_ACC);
                label(18,111,!online?"正在连接 WiFi":!time_synced()?"正在同步时间":syncing?"正在获取课程表":"获取失败  请稍候",C_TEXT);
                bar(18,150,WIDTH-36,online?(time_synced()?85:54):21,C_ACC);
                label(18,186,"长按 KEY2 配网",C_DIM);
            }
            if(speaking() && net_phase()==NET_NORMAL && !control_until)draw_voice_layer();
            if(!desk || progress!=255)verified=-1;
            bool verify=desk && progress==255 && verified!=focus;
            if(verify)verified=focus;
            present(slide,verify?&desktop_state:NULL,level);
            dirty=false;prior=now;
        }
    }
}
