// Only first-time pairing needs an entire page. Conversations use the footer.
static bool voice_background;
static const char *voice_caption(VoiceMode mode){
    switch(mode){
        case V_OPEN:return "正在连接";
        case V_LISTEN:return "请说话";
        case V_THINK:return "思考中";
        case V_SPEAK:return "正在回答";
        case V_ERROR:return "连接失败";
        case V_LOCAL:return "本地指令";
        case V_DONE:return "已执行";
        case V_DENIED:return "暂不可用";
        case V_MISSED:return "未听清";
        case V_LOCAL_FAIL:return "模型异常";
        case V_NO_NET:return "云端离线";
        default:return "已唤醒";
    }
}
static void draw_voice_binding(void){
    fb_fill(C_BG);
    label(15,12,"小智",C_ACC);
    right(WIDTH-16,12,"VOICE",C_DIM);
    label(16,56,"xiaozhi.me 添加设备",C_TEXT);
    label(16,86,"输入下方验证码",C_DIM);
    draw_text(16,118,voice.code,C_ACC,2);
    label(16,202,"按返回键暂时隐藏",C_DIM);
}
static void draw_voice_layer(void){
    VoiceMode mode=voice.mode;
    if(mode<V_OPEN)return;
    uint16_t ink=(mode==V_ERROR || mode>=V_MISSED)?AMBER:C_ACC;
    if(voice_background && mode!=V_ERROR && mode<V_MISSED){
        // Preserve a recording indicator even when the panel is collapsed.
        block(WIDTH/2-13,0,26,4,(mode==V_LISTEN || mode==V_LOCAL)?AMBER:ink);
        return;
    }
    int y=HEIGHT-30,x=(WIDTH-194)/2;
    fb_rect(0,y,WIDTH,30,C_BG);
    block(x,y+1,194,28,RULE);
    block(x+1,y+2,192,26,C_CARD);
    for(int i=0;i<5;i++){
        int h=4+2*(2-abs(i-2));
        if((mode==V_LISTEN || mode==V_LOCAL))h+=bound(sensors()->peak/400-abs(i-2)*2,10);
        fb_rect(x+12+i*4,y+15-h/2,2,h,ink);
    }
    label(x+39,y+7,"小智",C_TEXT);
    fb_rect(x+81,y+9,1,12,RULE);
    label(x+92,y+7,voice_caption(mode),ink);
    label(x+168,y+7,"K3",C_DIM);
    panel_light_region(fb+y*WIDTH,30*WIDTH,level);
}
