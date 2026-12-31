// The audio task sends a typed request. It never touches the renderer.
// Both queues own their payloads, including after timeout or cancellation.
typedef struct {VoiceCommand command;uint32_t id,issued;bool local;} VoiceRequest;
typedef struct {VoiceAnswer answer;uint32_t id;} VoiceReply;
static QueueHandle_t voice_requests,voice_replies;
static bool boot_portal;
VoiceAnswer leo_voice_submit(VoiceCommand command){
    static uint32_t serial; // Single producer: Xiaozhi audio task.
    VoiceRequest request={command,++serial,millis_now(),voice_local_active()};
    VoiceAnswer busy={false,"设备繁忙，未确认执行结果"};
    if(!voice_requests || !voice_replies || !voice_session_active())return busy;
    if(xQueueSend(voice_requests,&request,0)!=pdTRUE)return busy;
    for(;;){
        uint32_t elapsed=millis_now()-request.issued;
        VoiceReply reply;
        if(elapsed>=500 || !xQueueReceive(voice_replies,&reply,pdMS_TO_TICKS(500-elapsed)))return busy;
        if(reply.id==request.id)return reply.answer;
    }
}
static VoiceAnswer apply_voice_command(VoiceCommand command,struct tm t){
    VoiceAnswer result={true,"操作完成"};
    AppId target=APP_COUNT;
    int table_page=HOME,day=0;
    switch(command.action){
        case VC_DESKTOP:target=DESKTOP;break;
        case VC_TIMETABLE:target=APP_TABLE;break;
        case VC_TODAY:target=APP_TABLE;table_page=DAY;break;
        case VC_TOMORROW:target=APP_TABLE;table_page=DAY;day=1;break;
        case VC_WEEK:case VC_NEXT_WEEK:
            target=APP_TABLE;table_page=WEEK;day=monday(t)+(command.action==VC_NEXT_WEEK?7:0);break;
        case VC_NETWORK:target=APP_NET;break;
        case VC_FILES:target=APP_FILES;break;
        case VC_AI:target=APP_AI;break;
        case VC_SYSTEM:target=APP_SYSTEM;break;
        case VC_SETTINGS:target=APP_SETTINGS;break;
        case VC_ENV:target=APP_ENV;break;
        case VC_WEATHER:target=APP_WEATHER;break;
        case VC_MOTION:target=APP_MOTION;break;
        case VC_BRIGHTER:case VC_DIMMER:case VC_BRIGHTNESS:
            if(command.action==VC_BRIGHTNESS && (command.percent<1 || command.percent>100))
                return (VoiceAnswer){false,"亮度超出范围"};
            adjust(command.action==VC_BRIGHTER?1:command.action==VC_DIMMER?-1:
                   (command.percent+10)/20-level);
            notice_at=xTaskGetTickCount();
            snprintf(result.text,sizeof result.text,"当前亮度 %d%%，已切换为手动调光",level*20);
            break;
        case VC_AUTO:
            if(!sensor_ok)return (VoiceAnswer){false,"光线传感器不可用"};
            auto_light=true;strcpy(result.text,"自动调光已开启");break;
        case VC_OVERLAY:case VC_BACKGROUND:
            voice_background=command.action==VC_BACKGROUND;
            strcpy(result.text,voice_background?"已切换后台模式":"已切换悬浮窗模式");break;
        case VC_SCREEN_OFF:
            peek=ambient_sleep=false;manual_off=millis_now();set_awake(false,"voice command");
            strcpy(result.text,"屏幕已关闭");break;
        case VC_SCREEN_ON:
            set_awake(true,"voice command");strcpy(result.text,"屏幕已点亮");break;
        default:return (VoiceAnswer){false,"不支持的操作"};
    }
    if(target!=APP_COUNT){
        if(target==APP_TABLE && !data_ready && command.action!=VC_TIMETABLE)return (VoiceAnswer){false,"课表尚未同步"};
        if(target==APP_TABLE){go(table_page,day);from_week=false;parent=HOME;}
        launch(target);
        if(asleep)set_awake(true,"voice navigation");
        snprintf(result.text,sizeof result.text,"已显示%s",target==DESKTOP?"桌面":
            target!=APP_TABLE?apps[target].title:command.action==VC_TOMORROW?"明天课表":
            command.action==VC_TODAY?"今日课表":command.action==VC_WEEK?"本周课表":
            command.action==VC_NEXT_WEEK?"下周课表":"课程表");
    }
    interacted=xTaskGetTickCount();last_input=millis_now();
    if(!asleep)peek=ambient_sleep=false;
    dirty=true;
    return result;
}
static void poll_voice_commands(struct tm t){
    VoiceRequest r;
    if(!voice_requests || !xQueueReceive(voice_requests,&r,0))return;
    VoiceReply reply={{false,"会话已结束或正在配网，未执行"},r.id};
    bool dismiss=r.local && boot_portal && net_phase()==NET_PORTAL;
    if(millis_now()-r.issued<300 && voice_session_active() && speaking() &&
       (net_phase()==NET_NORMAL || dismiss) && !control_until && wifi_row<0 &&
       r.local==voice_local_active() && (r.local || online)){
        reply.answer=apply_voice_command(r.command,t);
    }
    ESP_LOGI("voice","control action=%d ok=%d local=%d online=%d",r.command.action,reply.answer.ok,r.local,online);
    xQueueOverwrite(voice_replies,&reply);
    if(dismiss && reply.answer.ok){net_cancel();boot_portal=false;dirty=true;}
}
