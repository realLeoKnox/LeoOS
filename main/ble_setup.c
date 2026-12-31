#include "mbedtls/platform_util.h"
#include <string.h>
#include "ble_setup.h"
#include "credentials.h"
#include "esp_log.h"
#include "protocomm_security1.h"
#include "wifi_provisioning/scheme_ble.h"
#include "wifi_provisioning/wifi_config.h"
#include "wifi_provisioning/wifi_scan.h"

static protocomm_t *pc;
static void *config;
static QueueHandle_t incoming;
static network_t candidate;
static bool staged,submitted;
static protocomm_security1_params_t proof;
static wifi_prov_scan_result_t records[24];
static uint16_t count;
static portMUX_TYPE guard=portMUX_INITIALIZER_UNLOCKED;
static wifi_prov_config_get_data_t status;

void ble_scan_snapshot(const wifi_ap_record_t *ap,size_t n){
    count=0;
    for(size_t i=0;ap && i<n && count<24;i++){
        int a=ap[i].authmode;
        if(!ap[i].ssid[0] || (a!=WIFI_AUTH_WPA2_PSK && a!=WIFI_AUTH_WPA_WPA2_PSK &&
           a!=WIFI_AUTH_WPA3_PSK && a!=WIFI_AUTH_WPA2_WPA3_PSK)) continue;
        wifi_prov_scan_result_t *r=&records[count++];
        strlcpy(r->ssid,(const char*)ap[i].ssid,sizeof r->ssid);
        memcpy(r->bssid,ap[i].bssid,6);
        r->auth=a;r->channel=ap[i].primary;r->rssi=ap[i].rssi;
    }
}
static esp_err_t scan_start(bool block,bool passive,uint8_t channels,uint32_t ms,wifi_prov_scan_ctx_t **ctx){
    return ESP_OK; // Share the scan taken just before the AP started.
}
static esp_err_t scan_status(bool *done,uint16_t *n,wifi_prov_scan_ctx_t **ctx){
    *done=true;*n=count;return ESP_OK;
}
static esp_err_t scan_result(uint16_t i,wifi_prov_scan_result_t *r,wifi_prov_scan_ctx_t **ctx){
    if(i>=count) return ESP_ERR_INVALID_ARG;
    *r=records[i];return ESP_OK;
}
static esp_err_t get_status(wifi_prov_config_get_data_t *r,wifi_prov_ctx_t **ctx){
    portENTER_CRITICAL(&guard);
    *r=status;
    portEXIT_CRITICAL(&guard);
    return ESP_OK;
}
static esp_err_t set_config(const wifi_prov_config_set_data_t *data,wifi_prov_ctx_t **ctx){
    staged=false;
    char buf[98];
    int n=snprintf(buf,sizeof buf,"%s\n%s",data->ssid,data->password);
    staged=!submitted && n>0 && n<sizeof buf && parse_network(buf,n,&candidate);
    mbedtls_platform_zeroize(buf,sizeof buf);
    return staged?ESP_OK:ESP_ERR_INVALID_ARG;
}
static esp_err_t apply(wifi_prov_ctx_t **ctx){
    if(!staged || submitted || xQueueSend(incoming,&candidate,0)!=pdTRUE) return ESP_FAIL;
    submitted=true;staged=false;
    mbedtls_platform_zeroize(&candidate,sizeof candidate);
    return ESP_OK;
}
static wifi_prov_config_handlers_t handlers={
    .get_status_handler=get_status,.set_config_handler=set_config,.apply_config_handler=apply};
static wifi_prov_scan_handlers_t scan_handlers={
    .scan_start=scan_start,.scan_status=scan_status,.scan_result=scan_result};
void ble_setup_saved(const wifi_ap_record_t *ap,uint32_t addr){
    if(!pc)return;
    wifi_prov_config_get_data_t s={.wifi_state=WIFI_PROV_STA_CONNECTED};
    strlcpy(s.conn_info.ssid,(const char*)ap->ssid,sizeof s.conn_info.ssid);
    s.conn_info.channel=ap->primary;
    s.conn_info.auth_mode=ap->authmode;
    memcpy(s.conn_info.bssid,ap->bssid,6);
    esp_ip4_addr_t ip={.addr=addr};
    snprintf(s.conn_info.ip_addr,sizeof s.conn_info.ip_addr,IPSTR,IP2STR(&ip));
    portENTER_CRITICAL(&guard);
    status=s;
    portEXIT_CRITICAL(&guard);
}
static bool started;
void ble_setup_stop(void){
    if(started){
        wifi_prov_scheme_ble.prov_stop(pc);
        ESP_LOGI("ble_setup","stopped");
    }
    if(pc) protocomm_delete(pc);
    if(config) wifi_prov_scheme_ble.delete_config(config);
    config=NULL;pc=NULL;started=false;
    staged=submitted=false;
    mbedtls_platform_zeroize(&candidate,sizeof candidate);
}
bool ble_setup_start(const char *name,const char *pin,QueueHandle_t inbox){
    const wifi_prov_scheme_t *s=&wifi_prov_scheme_ble;
    static const char *ep[]={"prov-scan","prov-session","prov-config","proto-ver"};
    static const char ver[]="{\"prov\":{\"ver\":\"v1.1\",\"sec_ver\":1,\"cap\":[\"wifi_scan\"]}}";
    incoming=inbox;
    status=(wifi_prov_config_get_data_t){.wifi_state=WIFI_PROV_STA_CONNECTING};
    proof=(protocomm_security1_params_t){.data=(const uint8_t*)pin,.len=strlen(pin)};
    pc=protocomm_new();config=s->new_config();
    if(!pc || !config || s->set_config_service(config,name,NULL)!=ESP_OK) goto fail;
    for(int i=0;i<4;i++) if(s->set_config_endpoint(config,ep[i],0xff50+i)!=ESP_OK) goto fail;
    if(s->prov_start(pc,config)!=ESP_OK) goto fail;
    started=true;
    if(protocomm_set_version(pc,ep[3],ver)!=ESP_OK ||
       protocomm_set_security(pc,ep[1],&protocomm_security1,&proof)!=ESP_OK ||
       protocomm_add_endpoint(pc,ep[2],wifi_prov_config_data_handler,&handlers)!=ESP_OK ||
       protocomm_add_endpoint(pc,ep[0],wifi_prov_scan_handler,&scan_handlers)!=ESP_OK) goto fail;
    ESP_LOGI("ble_setup","ready security=1 scan=%u",count);
    return true;
fail:
    ble_setup_stop();
    ESP_LOGW("ble_setup","unavailable, keeping WiFi setup");
    return false;
}
