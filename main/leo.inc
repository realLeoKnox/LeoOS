// Only the display task owns application state. HTTP callbacks enqueue commands.
#include "weather_view.inc"
static AppId active=DESKTOP;
static int focus,setting;
static int wifi_row=-1;
static bool wifi_confirm;
static char wifi_choice[33];
static Browser files;
static const char *app_name(void){return active==DESKTOP?"desktop":apps[active].id;}
static void launch(AppId next){
    if(next!=DESKTOP)focus=next;
    wifi_row=-1;active=next;
    if(next==APP_FILES)browser_open(&files);
    if(next==APP_SYSTEM)storage_refresh();
    if(next==APP_SETTINGS)setting=0;
    if(next==APP_WEATHER)weather_reset();
    ESP_LOGI("LeoOS","app=%s focus=%d",app_name(),focus);
}
static void setup_start(void){
    wifi_row=0;wifi_confirm=false;
    ESP_LOGI("setup","WiFi list count=%d current=%d",net_saved_count(),net_connected_index());
}
static void phone_setup(void){
    wifi_row=-1;
    if(can_draw()){
        fb_fill(C_BG);label(18,100,"正在扫描附近网络...",C_ACC);present(0,NULL,level);
    }
    control_stop();net_open();go(HOME,0);dirty=true;
}
static bool wifi_input(int key){
    int count=net_saved_count();
    if(key==BACK || key==MENU){
        if(wifi_confirm)wifi_confirm=false;else wifi_row=-1;
        return true;
    }
    if(wifi_confirm){
        if(key==KEY_OK){
            char current[33];
            net_saved_name(wifi_row,current);
            wifi_confirm=false;
            // A successful automatic fallback may have reordered the list.
            if(strcmp(current,wifi_choice)){wifi_row=0;return true;}
            if(wifi_row==count){phone_setup();return true;}
            control_stop();
            net_select(wifi_row);
            wifi_row=-1;
        }
        return true;
    }
    if(key==NEXT || key==DOWN)wifi_row=(wifi_row+1)%(count+1);
    if(key==PREV || key==UP)wifi_row=(wifi_row+count)%(count+1);
    if(key==KEY_OK){
        net_saved_name(wifi_row,wifi_choice);
        if(wifi_row==count && count<NET_MAX_SAVED)phone_setup();
        else wifi_confirm=true;
    }
    return true;
}
static void wifi_draw(void){
    fb_fill(C_BG);
    int count=net_saved_count(),current=net_connected_index();
    char b[64];
    label(12,11,"WiFi 网络",C_TEXT);
    snprintf(b,sizeof b,"已保存 %d / %d",count,NET_MAX_SAVED);
    right(WIDTH-12,11,b,C_ACC);
    if(wifi_confirm){
        bool full=wifi_row==count;
        centered(HEIGHT/2-65,full?"列表已满":wifi_row==current?"重新连接当前网络？":"切换到此网络？",C_ACC);
        char oldest[33];
        net_saved_name(count-1,oldest);
        block(10,HEIGHT/2-31,WIDTH-20,44,C_CARD);
        draw_text_clip(18,HEIGHT/2-17,full?oldest:wifi_choice,C_TEXT,WIDTH-18);
        centered(HEIGHT/2+33,full?"新增成功将移除上方网络":"连接期间手机控制会断开",AMBER);
        hint("KEY3 取消","KEY2 确认");return;
    }
    int step=PORTRAIT?35:24;
    for(int i=0;i<=count;i++){
        int y=38+i*step;
        bool sel=i==wifi_row,add=i==count;
        char name[33];net_saved_name(i,name);
        if(sel)block(10,y,WIDTH-20,step-2,SELECT);
        int baseline=y+(step-18)/2;
        draw_text_clip(17,baseline,add?"+ 添加或更新网络":name,sel?C_INK:C_TEXT,WIDTH-80);
        right(WIDTH-17,baseline,add?"手机":i==current?"已连接":"已保存",sel?C_INK:i==current?C_ACC:C_DIM);
    }
    hint("KEY0/1 选择","KEY2 确认");
}
static bool shell_input(int key){
    if(key==K_DESK){launch(DESKTOP);return true;}
    if(key>=K_TABLE && key<=K_WEATHER){launch((AppId)(key-K_TABLE));return true;}
    if(key==POWER || key==PLUS || key==MINUS)return false;
    if(wifi_row>=0 && (key==NEXT || key==PREV || key==UP || key==DOWN || key==BACK || key==MENU || key==KEY_OK))return wifi_input(key);
    if(key==ZERO || key==0x16 || key==0x19 || key==0x0d || key==0x0c ||
       key==0x18 || key==0x5e || key==0x08 || key==0x1c || key==0x5a){
        wifi_row=-1;
        if(active!=APP_TABLE)launch(APP_TABLE);
        return false;
    }
    if(key==BACK){
        if(active==APP_TABLE && page!=HOME)return false;
        if(active==APP_FILES && browser_back(&files))return true;
        launch(active==DESKTOP?APP_TABLE:DESKTOP);return true;
    }
    if(active==APP_TABLE)return false;
    if(key==MENU){
        launch(active==APP_SETTINGS?DESKTOP:APP_SETTINGS);return true;
    }
    int dir=(key==UP||key==PREV)?-1:1;
    bool move=key==UP||key==DOWN||key==NEXT||key==PREV;
    if(active==DESKTOP){
        if(key==UP || key==DOWN)focus=focus<APP_ENV?(focus+(PORTRAIT?(key==UP?4:2):3))%6:APP_ENV+(focus-APP_ENV+3+dir)%3;
        else if(move)focus=(focus+APP_COUNT+dir)%APP_COUNT;
        if(key==KEY_OK)launch((AppId)focus);
    }else if(active==APP_WEATHER){
        weather_step(move?dir:0,key==KEY_OK);
    }else if(active==APP_FILES){
        if(move && files.count)files.focus=(files.focus+files.count+dir)%files.count;
        if(key==KEY_OK)browser_enter(&files);
    }else if(active==APP_SETTINGS){
        if(move)setting=(setting+dir+3)%3;
        if(key==KEY_OK){
            if(setting==0)adjust(level==5?-4:1);
            if(setting==1 && sensor_ok)auto_light=!auto_light;
            if(setting==2)setup_start();
        }
    }else if(active==APP_SYSTEM && key==KEY_OK)storage_refresh();
    else if(active==APP_MOTION && move)sensors_turn(dir);
    else if(active==APP_MOTION && key==KEY_OK && sensors()->accel_ok)sensors_toggle_rotation();
    else if(active==APP_AI && move){
        voice_background=!voice_background;
        ESP_LOGI("voice","background=%d",voice_background);
    }
    else if(active==APP_AI && key==KEY_OK)voice_chat_click();
    return true;
}
static void pair_row(int y,const char *name,const char *value){
    label(16,y,name,C_DIM);right(WIDTH-16,y,value,C_TEXT);
}
static void net_view(void){
    static int hist[48],last;
    wifi_ap_record_t ap;
    bool ok=online && esp_wifi_sta_get_ap_info(&ap)==ESP_OK;
    int now=millis_now()/1000;
    if(now!=last){
        if(now-last>1)memset(hist,0,sizeof hist);
        memmove(hist,hist+1,47*sizeof(int));
        hist[47]=ok?bound(100+ap.rssi,63):0;last=now;
    }
    char s[48]="OFFLINE";
    if(ok)snprintf(s,sizeof s,"%d dBm   CH %d",ap.rssi,ap.primary);
    block(11,39,WIDTH-22,PORTRAIT?166:122,C_CARD);
    label(23,52,"WiFi",C_DIM);right(WIDTH-23,52,s,ok?C_ACC:AMBER);
    for(int i=0;i<48;i++){
        int h=hist[i]+2;
        fb_rect((PORTRAIT?24:18)+(PORTRAIT?4:6)*i,(PORTRAIT?190:148)-h,PORTRAIT?3:4,h,hist[i]?hist[i]<30?AMBER:C_ACC:RULE);
    }
    if(PORTRAIT){label(13,222,"局域网",C_DIM);centered(253,online?control_address():"--",C_TEXT);}
    else pair_row(176,"局域网",online?control_address():"--");
    hint("信号强度","最近 48 秒");
}
static void capacity(int y,const char *title,uint64_t free_bytes,uint64_t total,int shift){
    char s[48]="--";
    if(total)snprintf(s,sizeof s,"%llu / %llu %s",(unsigned long long)(free_bytes>>shift),
        (unsigned long long)(total>>shift),shift==20?"MiB":"KiB");
    pair_row(y,title,s);
    int pct=total?free_bytes*100/total:0;
    bar(16,y+23,WIDTH-32,pct,pct<10?AMBER:C_ACC);
}
static void environment_view(const SensorState *v){
    if(!v->light_ok){centered(106,"环境传感器不可用",AMBER);hint("AP3216C","等待重试");return;}
    char b[40];
    block(11,39,WIDTH-22,PORTRAIT?159:116,C_CARD);
    snprintf(b,sizeof b,"%d.%02d",v->lux100/100,v->lux100%100);
    int x=draw_text(22,50,b,C_ACC,2);
    label(x+8,63,"lx",C_DIM);right(WIDTH-24,PORTRAIT?92:59,"估算照度",C_TEXT);
    int max=1;
    for(int i=0;i<48;i++)if(v->history[i]>max)max=v->history[i];
    for(int i=0;i<48;i++){
        int h=2+46*v->history[i]/max;
        fb_rect((PORTRAIT?24:18)+(PORTRAIT?4:6)*i,(PORTRAIT?184:143)-h,PORTRAIT?3:4,h,v->history[i]?C_ACC:RULE);
    }
    if(PORTRAIT){
        snprintf(b,sizeof b,"%d",v->ps);pair_row(218,"接近 PS",v->ps<0?"--":b);
        snprintf(b,sizeof b,"%d",v->ir);pair_row(253,"红外 IR",v->ir<0?"--":b);
        snprintf(b,sizeof b,"ALS %d",v->als);hint(b,"最近 48 秒");return;
    }
    label(15,172,"接近 PS",C_DIM);label(172,172,"红外 IR",C_DIM);
    snprintf(b,sizeof b,"%d",v->ps);right(144,172,v->ps<0?"--":b,C_TEXT);
    snprintf(b,sizeof b,"%d",v->ir);right(305,172,v->ir<0?"--":b,C_TEXT);
    snprintf(b,sizeof b,"ALS %d",v->als);hint(b,"最近 48 秒");
}
static void motion_view(const SensorState *v){
    if(!v->accel_ok){centered(106,"加速度计不可用",AMBER);hint("KEY0/1 旋转","手动");return;}
    char b[64];
    for(int i=0;i<3;i++){
        int w=PORTRAIT?68:94,x=11+(w+8)*i;
        block(x,39,w,68,C_CARD);
        snprintf(b,sizeof b,"%c  mg",'X'+i);label(x+w/2-20,49,b,C_DIM);
        snprintf(b,sizeof b,"%d",v->mg[i]);label(x+w/2-text_width(b,1)/2,79,b,C_ACC);
    }
    snprintf(b,sizeof b,"%d° / %d°",v->pitch,v->roll);pair_row(PORTRAIT?136:123,"俯仰 / 横滚",b);
    snprintf(b,sizeof b,"%u / %u",v->shakes,v->taps);pair_row(PORTRAIT?182:151,"摇动 / 冲击",b);
    snprintf(b,sizeof b,"%s  %d°",v->rotate?"自动":"锁定",v->angle*90);
    pair_row(PORTRAIT?228:179,"屏幕方向",b);
    hint("KEY0/1 旋转","KEY2 自动/锁定");
}
static DesktopState desktop_state;
static void shell_draw(struct tm t,LinkState link,int previous,int progress){
    char b[96],clock[12]="--:--";
    if(time_synced())strftime(clock,sizeof clock,"%H:%M",&t);
    if(active==DESKTOP){
        CardState card=!disk.mounted?CARD_MISSING:(!disk.total || !disk.ready)?CARD_ERROR:
            (disk.available<16ULL*1024*1024)?CARD_LOW:CARD_OK;
        desktop_state=(DesktopState){.focus=focus,.previous=previous,.progress=progress,
            .portrait=PORTRAIT,.weather=weather_read(),.link=link,.available=disk.available,.card=card};
        strlcpy(desktop_state.clock,clock,sizeof desktop_state.clock);
        if(desktop_draw(fb,&desktop_state))return;
        fb_fill(C_BG);label(15,10,"LeoOS",C_ACC);
        for(int i=0;i<APP_COUNT;i++)label(16,40+24*i,apps[i].title,i==focus?C_ACC:C_TEXT);
        return;
    }
    fb_fill(C_BG);
    app_icon(fb,active,11,5,WIDTH,UI_ACCENT);
    label(46,10,apps[active].title,C_TEXT);right(WIDTH-14,10,clock,C_DIM);
    if(active==APP_WEATHER){weather_view();return;}
    if(active==APP_NET){net_view();return;}
    if(active==APP_ENV){environment_view(sensors());return;}
    if(active==APP_MOTION){motion_view(sensors());return;}
    if(active==APP_FILES){
        if(!disk.mounted || files.error){centered(104,"SD 卡不可用",AMBER);hint("只读","KEY3 返回");return;}
        draw_text_clip(14,44,files.path+7,C_DIM,WIDTH-70);
        snprintf(b,sizeof b,"%d%s",files.count,files.more?"+":"");right(305,44,b,C_ACC);
        if(!files.count)centered(114,"空目录",C_DIM);
        int start=files.focus/5*5;
        for(int i=start;i<start+5 && i<files.count;i++){
            FileItem *f=files.items+i;
            int y=PORTRAIT?84+(i-start)*41:72+(i-start)*27;
            bool sel=i==files.focus;
            if(sel)block(11,y-(PORTRAIT?10:4),WIDTH-22,PORTRAIT?36:24,SELECT);
            draw_text_clip(19,y,f->name,sel?C_INK:C_TEXT,WIDTH-125);
            if(f->dir)strcpy(b,"DIR  >");else snprintf(b,sizeof b,"%lu B",(unsigned long)f->size);
            right(WIDTH-20,y,b,sel?C_INK:C_DIM);
        }
        hint("只读","KEY2 打开目录");
    }else if(active==APP_AI){
        block(11,39,WIDTH-22,PORTRAIT?159:119,C_CARD);
        draw_text(WIDTH/2-64,PORTRAIT?77:57,"你好小智",C_TEXT,2);
        int n=bound(sensors()->peak/512,28);
        for(int i=0;i<28;i++)block((PORTRAIT?23:36)+(PORTRAIT?7:9)*i,PORTRAIT?137:109,5,23,i<n?C_ACC:RULE);
        centered(PORTRAIT?216:164,speaking()?voice_caption(voice.mode):voice_local_ready()?"本地控制  /  说出指令":"本地模型未就绪",voice_local_ready()?C_TEXT:AMBER);
        centered(PORTRAIT?250:186,online && time_synced()?"说开始聊天或按 KEY2":"云端对话未就绪",C_DIM);
        hint(voice_background?"后台模式":"悬浮窗模式","KEY0/1 切换");
    }else if(active==APP_SYSTEM){
        pair_row(42,"ESP-IDF",esp_get_idf_version());
        unsigned caps=MALLOC_CAP_INTERNAL|MALLOC_CAP_8BIT;
        capacity(PORTRAIT?90:74,"内存",heap_caps_get_free_size(caps),heap_caps_get_total_size(caps),10);
        capacity(PORTRAIT?158:119,"PSRAM",heap_caps_get_free_size(MALLOC_CAP_SPIRAM),heap_caps_get_total_size(MALLOC_CAP_SPIRAM),10);
        capacity(PORTRAIT?226:164,"SD",disk.available,disk.mounted?disk.total:0,20);
        snprintf(b,sizeof b,"运行 %lu s",(unsigned long)millis_now()/1000);
        hint(b,disk.ready?"KEY2 刷新可用量":"SD 卡异常");
    }else if(active==APP_SETTINGS){
        const char *names[]={"画面亮度","自动调光","WiFi 网络"};
        for(int i=0;i<3;i++){
            int y=PORTRAIT?55+76*i:39+56*i;
            bool sel=i==setting;
            block(11,y,WIDTH-22,48,sel?SELECT:C_CARD);
            label(23,y+16,names[i],sel?C_INK:C_TEXT);
            snprintf(b,sizeof b,"%d%%",level*20);
            if(!i)bar(PORTRAIT?102:125,y+21,PORTRAIT?56:104,level*20,sel?C_INK:C_ACC);
            right(WIDTH-24,y+16,i==0?b:i==1?(!sensor_ok?"--":auto_light?"ON":"OFF"):(online?"已连接":"未连接"),sel?C_INK:C_ACC);
        }
        hint("KEY2 确认","KEY3 返回");
    }
}
