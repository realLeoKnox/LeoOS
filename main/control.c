#include "control.h"
#include "weather.h"
#include "esp_random.h"
#include <string.h>
#include <inttypes.h>
#include "driver/gpio.h"
#include "driver/sdspi_host.h"
#include "esp_vfs_fat.h"
#include "sdmmc_cmd.h"
#include "esp_http_server.h"
#include "esp_netif.h"
#include "esp_log.h"
#include "esp_timer.h"
#include "lwip/sockets.h"

extern const char html[] asm("_binary_control_html_start");
extern const char location_html[] asm("_binary_location_html_start");
extern const uint8_t places_begin[] asm("_binary_places_json_gz_start");
extern const uint8_t places_end[] asm("_binary_places_json_gz_end");
static httpd_handle_t server;
static QueueHandle_t queue;
static esp_netif_ip_info_t net;
static char ip[16],url[32];
static char boot_pin[9];

// Called by the main task after STA acquires an address, before starting HTTP.
// The PIN lives in RAM for this boot only, including across Wi-Fi reconnects.
static void ensure_boot_pin(void){
    if(boot_pin[0])return;
    uint32_t value;
    do { value=esp_random(); } while(value>=4200000000U);
    snprintf(boot_pin,sizeof boot_pin,"%08" PRIu32,value%100000000U);
}
#include "storage.h"
static int64_t retry,blocked;
static int failures;
typedef struct { int page,level; bool asleep,automatic,ready,syncing; Storage sd; const char *app; int focus,saved_count,wifi_row;bool confirming; } State;
static State state;
static portMUX_TYPE lock=portMUX_INITIALIZER_UNLOCKED;

bool control_online(void){return server!=NULL;}
const char *control_address(void){return server?url:"WiFi offline";}
const char *control_pin(void){return server?boot_pin:"--------";}

static const struct { const char *name; KeyEvent event; } commands[]={
    {"desktop",{K_DESK,false}},{"timetable",{K_TABLE,false}},{"network",{K_NET,false}},
    {"files",{K_FILES,false}},{"ai",{K_AI,false}},{"system",{K_SYS,false}},{"preferences",{K_PREF,false}},
    {"environment",{K_ENV,false}},{"motion",{K_MOTION,false}},{"weather",{K_WEATHER,false}},{"weather_view",{KEY_OK,true}},
    {"auto",{K_AUTO,false}},{"power",{POWER,false}},{"home",{ZERO,false}},{"menu",{MENU,false}},{"back",{BACK,false}},
    {"up",{UP,false}},{"down",{DOWN,false}},{"prev",{PREV,false}},{"next",{NEXT,false}},{"ok",{KEY_OK,false}},
    {"brighter",{PLUS,false}},{"dimmer",{MINUS,false}},{"sync",{MENU,true}},
    {"prev_week",{PREV,true}},{"next_week",{NEXT,true}},
    {"mon",{0x16,false}},{"tue",{0x19,false}},{"wed",{0x0d,false}},{"thu",{0x0c,false}},
    {"fri",{0x18,false}},{"sat",{0x5e,false}},{"sun",{0x08,false}},{"week",{0x1c,false}},{"following",{0x5a,false}}
};

bool control_decode_key(const char *body,size_t n,KeyEvent *event){
    if(!body||!event||!n)return false;
    for(size_t i=0;i<sizeof commands/sizeof *commands;i++){
        if(n==strlen(commands[i].name) && !memcmp(body,commands[i].name,n)){
            *event=commands[i].event;
            return true;
        }
    }
    return false;
}
int control_status_json(char *out,size_t capacity){
    portENTER_CRITICAL(&lock);
    State s=state;
    portEXIT_CRITICAL(&lock);
    Weather w=weather_read();
    const char *pages[]={"home","day","week","detail","settings"};
    return snprintf(out,capacity,"{\"app\":\"%s\",\"focus\":%d,\"page\":\"%s\",\"brightness\":%d,\"screen\":%s,\"auto\":%s,\"ready\":%s,\"syncing\":%s,\"sd\":{\"mounted\":%s,\"total\":%"PRIu64",\"free\":%"PRIu64"},\"wifi\":{\"saved\":%d,\"row\":%d,\"confirm\":%s},\"weather\":{\"configured\":%d,\"valid\":%d,\"failed\":%d,\"busy\":%d,\"temp\":%d,\"code\":%d,\"age\":%u}}",
         s.app,s.focus,pages[s.page],s.level*20,s.asleep?"false":"true",s.automatic?"true":"false",
         s.ready?"true":"false",s.syncing?"true":"false",s.sd.mounted?"true":"false",s.sd.total,s.sd.available,s.saved_count,s.wifi_row,s.confirming?"true":"false",
         w.configured,w.valid,w.failed,w.busy,w.temp,w.code,(unsigned)w.age);
}

static esp_err_t reject(httpd_req_t *r,const char *status){
    httpd_resp_set_status(r,status);
    httpd_resp_sendstr(r,status);
    return ESP_FAIL;
}
static esp_err_t serve(httpd_req_t *r){
    char host[32],pin[10],port80[24];
    struct sockaddr_storage peer={0};
    uint32_t addr;
    socklen_t len=sizeof peer;
    if(getpeername(httpd_req_to_sockfd(r),(struct sockaddr*)&peer,&len))
        return reject(r,"403 Forbidden");
    if(peer.ss_family==AF_INET) addr=((struct sockaddr_in*)&peer)->sin_addr.s_addr;
#if CONFIG_LWIP_IPV6
    else if(peer.ss_family==AF_INET6){
        struct in6_addr *v6=&((struct sockaddr_in6*)&peer)->sin6_addr;
        const unsigned char prefix[12]={0,0,0,0,0,0,0,0,0,0,255,255};
        if(memcmp(v6->s6_addr,prefix,12)) return reject(r,"403 Forbidden");
        memcpy(&addr,v6->s6_addr+12,4);
    }
#endif
    else return reject(r,"403 Forbidden");
    snprintf(port80,sizeof port80,"%s:80",ip);
    if(((addr^net.ip.addr)&net.netmask.addr) ||
       httpd_req_get_hdr_value_str(r,"Host",host,sizeof host)!=ESP_OK ||
       (strcmp(host,ip) && strcmp(host,port80))) return reject(r,"403 Forbidden");
    httpd_resp_set_hdr(r,"Cache-Control","no-store");
    httpd_resp_set_hdr(r,"X-Frame-Options","DENY");
    httpd_resp_set_hdr(r,"Referrer-Policy","no-referrer");
    if(!strcmp(r->uri,"/places.json")){
        httpd_resp_set_type(r,"application/json");
        httpd_resp_set_hdr(r,"Content-Encoding","gzip");
        return httpd_resp_send(r,(const char *)places_begin,places_end-places_begin);
    }
    if(!strcmp(r->uri,"/location.html")){
        httpd_resp_set_type(r,"text/html; charset=utf-8");
        httpd_resp_set_hdr(r,"Content-Disposition","attachment; filename=LeoOS-location.html");
        return httpd_resp_sendstr(r,location_html);
    }
    if(!strcmp(r->uri,"/")){
        httpd_resp_set_type(r,"text/html; charset=utf-8");
        return httpd_resp_sendstr(r,html);
    }
    if(esp_timer_get_time()<blocked) return reject(r,"429 Too Many Requests");
    if(httpd_req_get_hdr_value_str(r,"X-Control-Pin",pin,sizeof pin)!=ESP_OK ||
       strcmp(pin,boot_pin)){
        if(++failures>=5){blocked=esp_timer_get_time()+30000000;failures=0;}
        return reject(r,"401 Unauthorized");
    }
    failures=0;
    httpd_resp_set_type(r,"application/json");
    if(r->method==HTTP_GET){
        char out[512];
        int len=control_status_json(out,sizeof out);
        if(len<0 || (size_t)len>=sizeof out)return reject(r,"500 Internal Server Error");
        return httpd_resp_sendstr(r,out);
    }
    char body[24];
    if(!r->content_len || r->content_len>=sizeof body) return reject(r,"400 Bad Request");
    size_t n=0;
    while(n<r->content_len){
        int got=httpd_req_recv(r,body+n,r->content_len-n);
        if(got<=0) return ESP_FAIL;
        n+=got;
    }
    if(!strcmp(r->uri,"/api/weather")){
        int result=weather_configure(body,n);
        if(result!=200)return reject(r,result==400?"400 Bad Request":"500 Storage Error");
        return httpd_resp_sendstr(r,"{\"saved\":true}");
    }
    KeyEvent event;
    if(!control_decode_key(body,n,&event))return reject(r,"400 Bad Request");
    if(!xQueueSend(queue,&event,0))return reject(r,"503 Busy");
    httpd_resp_set_status(r,"202 Accepted");
    return httpd_resp_sendstr(r,"{\"queued\":true}");
}

void control_stop(void){
    if(server){
        httpd_stop(server);
        server=NULL;
        xQueueReset(queue);
    }
}
void control_poll(QueueHandle_t keys,bool online,int page,int level,bool asleep,bool automatic,bool ready,bool syncing,const char *app,int focus,int saved_count,int wifi_row,bool confirming){
    portENTER_CRITICAL(&lock);
    state=(State){page,level,asleep,automatic,ready,syncing,disk,app,focus,saved_count,wifi_row,confirming};
    portEXIT_CRITICAL(&lock);
    if(!online){control_stop();retry=0;return;}
    if(esp_timer_get_time()<retry) return;
    retry=esp_timer_get_time()+2000000;
    esp_netif_ip_info_t info;
    esp_netif_t *sta=esp_netif_get_handle_from_ifkey("WIFI_STA_DEF");
    if(!sta || esp_netif_get_ip_info(sta,&info)!=ESP_OK || !info.ip.addr || !info.netmask.addr){
        control_stop();return;
    }
    if(server && info.ip.addr==net.ip.addr && info.netmask.addr==net.netmask.addr) return;
    control_stop();
    ensure_boot_pin();
    net=info;
    queue=keys;
    snprintf(ip,sizeof ip,IPSTR,IP2STR(&net.ip));
    snprintf(url,sizeof url,"http://%s/",ip);
    httpd_config_t cfg=HTTPD_DEFAULT_CONFIG();
    cfg.stack_size=5120;
    cfg.max_open_sockets=3;
    cfg.lru_purge_enable=true;
    cfg.recv_wait_timeout=2;
    cfg.send_wait_timeout=2;
    httpd_uri_t routes[]={
        {.uri="/",.method=HTTP_GET,.handler=serve},
        {.uri="/places.json",.method=HTTP_GET,.handler=serve},
        {.uri="/location.html",.method=HTTP_GET,.handler=serve},
        {.uri="/api/status",.method=HTTP_GET,.handler=serve},
        {.uri="/api/weather",.method=HTTP_POST,.handler=serve},
        {.uri="/api/key",.method=HTTP_POST,.handler=serve}
    };
    if(httpd_start(&server,&cfg)!=ESP_OK){server=NULL;ESP_LOGW("control","start failed");return;}
    for(size_t i=0;i<sizeof routes/sizeof *routes;i++) if(httpd_register_uri_handler(server,&routes[i])!=ESP_OK){
        control_stop();return;
    }
    ESP_LOGI("control","LAN %s",url);
}
