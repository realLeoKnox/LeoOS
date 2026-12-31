// Single audio task owns WakeNet, MultiNet and the cloud dialogue. Nothing
// captured in this phase is passed to the WebSocket encoder.
#include "esp_mn_models.h"
#include "esp_mn_speech_commands.h"
#include "local_phrases.h"
static const esp_mn_iface_t *mn;
static model_iface_data_t *mn_data;
static int mn_samples;
static atomic_bool mn_ready;
bool voice_local_ready(void){return mn_ready;}

static bool init_local(srmodel_list_t *models){
    char *name=esp_srmodel_filter(models,ESP_MN_PREFIX,ESP_MN_CHINESE);
    if(!name || !(mn=esp_mn_handle_from_name(name)))return false;
    mn_data=mn->create(name,5500);
    if(!mn_data)return false;
    mn_samples=mn->get_samp_chunksize(mn_data);
    if(mn_samples<=0 || mn_samples>1920 || mn->get_samp_rate(mn_data)!=16000)return false;
    if(esp_mn_commands_alloc(mn,mn_data)!=ESP_OK)return false;
    for(int i=0;i<LOCAL_COUNT;i++){
        if(esp_mn_commands_add(i+1,local_phrases[i].pinyin)!=ESP_OK){
            ESP_LOGE(TAGV,"local phrase rejected id=%d",i+1);
            return false;
        }
    }
    if(esp_mn_commands_update())return false;
    ESP_LOGI(TAGV,"local ready model=%s phrases=%d samples=%d internal=%u psram=%u",name,LOCAL_COUNT,mn_samples,
        (unsigned)heap_caps_get_free_size(MALLOC_CAP_INTERNAL|MALLOC_CAP_8BIT),
        (unsigned)heap_caps_get_free_size(MALLOC_CAP_SPIRAM));
    return true;
}
static const LocalPhrase *local_result(void){
    esp_mn_results_t *r=mn->get_results(mn_data);
    if(!r || r->num<1)return NULL;
    ESP_LOGI(TAGV,"local result id=%d score=%d",r->command_id[0],(int)(r->prob[0]*1000));
    return local_match(r->command_id[0],r->prob[0]);
}
static void voice_notice(VoiceMode mode){
    display(mode,NULL);
    for(int i=0;i<10 && !local_cancel;i++)DELAY(90);
    display(V_IDLE,NULL);
}
static bool listen_local(void){
    local_cancel=false;
    if(!mn_ready){voice_notice(V_LOCAL_FAIL);return false;}
    local_active=true;
    display(V_LOCAL,NULL);
    mn->clean(mn_data);
    cue();
    // Drain pre-cue I2S backlog. The subsequent samples go only to MultiNet.
    const LocalPhrase *hit=NULL;
    int64_t until=clock_ms()+6200;
    if(capture(1920)){
        while(!local_cancel && clock_ms()<until && capture(mn_samples)){
            esp_mn_state_t state=mn->detect(mn_data,mono);
            if(state==ESP_MN_STATE_DETECTED){hit=local_result();break;}
            if(state==ESP_MN_STATE_TIMEOUT)break;
        }
    }
    mn->clean(mn_data);
    memset(mono,0,4096);memset(stereo,0,8192);
    bool chat=false;
    VoiceMode feedback=V_IDLE;
    if(!local_cancel){
        if(!hit)feedback=V_MISSED;
        else if(hit->action==LOCAL_CHAT)chat=true;
        else if(hit->action!=LOCAL_CANCEL){
            VoiceAnswer a=leo_voice_submit((VoiceCommand){(VoiceAction)hit->action,hit->percent});
            feedback=a.ok?V_DONE:V_DENIED;
        }
    }
    local_active=false;
    ESP_LOGI(TAGV,"local end chat=%d feedback=%d",chat,feedback);
    if(!chat){
        if(feedback==V_IDLE)display(V_IDLE,NULL);
        else voice_notice(feedback);
    }
    return chat && !local_cancel;
}
