static int weather_row,weather_slot;
static bool weather_overview;
static void weather_reset(void){
    weather_row=weather_slot=0;
    weather_overview=false;
}
static void weather_step(int dir,bool ok){
    if(dir){
        weather_row=(weather_row+FORECAST_DAYS+dir)%FORECAST_DAYS;
        weather_slot=0;
    }else if(ok){
        if(weather_overview)weather_overview=false;
        else weather_slot=(weather_slot+1)%5;
    }
}
static void wx_percent(char *text,int value){
    if(value==WX_MISSING)strcpy(text,"--");
    else snprintf(text,8,"%d%%",value);
}
static void wx_mid(int x,int y,const char *s,uint16_t ink){
    label(x-text_width(s,1)/2,y,s,ink);
}
static void wx_segment(int x0,int y0,int x1,int y1){
    int dx=x1-x0;
    for(int x=0;x<=dx;x++){
        int y=y0+(y1-y0)*x/dx;
        fb_rect(x0+x,y,2,2,C_ACC);
    }
}
static void wx_plot(const Forecast *f,int start,int step){
    int top=PORTRAIT?167:119,bottom=PORTRAIT?213:145;
    int lo=100,hi=-100;
    char a[16];
    for(int j=0;j<6 && start+j*step<f->count*24;j++){
        const ForecastHour *p=&f->hours[start+j*step];
        if(!p->present||p->temp==WX_MISSING)continue;
        if(p->temp<lo)lo=p->temp;
        if(p->temp>hi)hi=p->temp;
    }
    int prev_x=0,prev_y=0;
    for(int j=0;j<6;j++){
        int slot=start+j*step;
        int x=13+((WIDTH-26)*(2*j+1))/12;
        const ForecastHour *p=slot>=0 && slot<f->count*24?&f->hours[slot]:NULL;
        bool have=p && p->present;
        if(have && p->temp!=WX_MISSING){
            int y=hi==lo?(top+bottom)/2:bottom-(p->temp-lo)*(bottom-top)/(hi-lo);
            if(prev_x)wx_segment(prev_x,prev_y,x,y);
            fb_rect(x-2,y-2,6,6,C_ACC);
            fb_rect(x,y,2,2,C_BG);
            prev_x=x;prev_y=y;
            snprintf(a,sizeof a,"%d",p->temp);
            wx_mid(x,y-20,a,C_TEXT);
        }else{
            prev_x=0;wx_mid(x,top-17,"--",C_DIM);
        }
        if(PORTRAIT)wx_mid(x,bottom+8,have?sky_name(p->code):"--",C_TEXT);
        int ty=bottom+(PORTRAIT?30:9);
        int rain=have?p->rain:WX_MISSING;
        wx_percent(a,rain);
        wx_mid(x,ty,a,rain>=50?AMBER:C_ACC);
        int bar=PORTRAIT?26:34;
        fb_rect(x-bar/2,ty+18,bar,3,RULE);
        if(rain>0)fb_rect(x-bar/2,ty+18,(rain*bar+99)/100,3,rain>=50?AMBER:C_ACC);
        if(slot>=f->count*24)strcpy(a,"--");
        else snprintf(a,sizeof a,"%02d时",slot%24);
        wx_mid(x,ty+25,a,slot%24==0?C_ACC:C_DIM);
    }
}
static void wx_detail(const Forecast *f,Weather w){
    int now=forecast_now(f,time(NULL));
    int first=now<0?0:now/24;
    int index=(first+weather_row)%f->count;
    bool today=now>=0 && index==first;
    bool live=today && index==f->base_hour/24;
    const ForecastDay *d=&f->days[index];
    char s[72],date[24],range[18]="--",pct[8];
    const char *day=now<0?"":today?"今天":index==first+1?"明天":index==first+2?"后天":"";
    snprintf(date,sizeof date,"%s %.2s/%.2s",day,d->date+5,d->date+8);
    if(d->low!=WX_MISSING && d->high!=WX_MISSING)snprintf(range,sizeof range,"%d~%d",d->low,d->high);
    int extra=PORTRAIT?19:0;
    fb_rect(43,4,WIDTH-45,28,C_BG);
    label(44,10,date,C_TEXT);
    if(!live && today)right(WIDTH-12,10,"跨日更新",AMBER);
    else if(w.stale || now<0)right(WIDTH-12,10,"旧数据",AMBER);
    else{
        snprintf(s,sizeof s,"%u分钟前",(unsigned)(w.age/60));
        right(WIDTH-12,10,s,C_DIM);
    }
    if(live){
        snprintf(s,sizeof s,"%d℃",w.temp);
        draw_text(12,36,s,w.stale?AMBER:C_ACC,2);
        label(14+text_width(s,2),45,sky_name(w.code),C_TEXT);
        wx_percent(pct,f->humidity);
        snprintf(s,sizeof s,"湿度 %s",pct);
        right(WIDTH-13,35,s,C_DIM);
        snprintf(s,sizeof s,"%s℃",range);
        right(WIDTH-13,55,s,C_TEXT);
    }else{
        label(14,38,sky_name(d->code),C_ACC);
        snprintf(s,sizeof s,"%s℃",range);label(14,58,s,C_TEXT);
        wx_percent(pct,d->humidity);
        snprintf(s,sizeof s,"湿度 %s",pct);right(WIDTH-13,38,s,C_TEXT);
        wx_percent(pct,d->rain);
        snprintf(s,sizeof s,"降水 %s",pct);right(WIDTH-13,58,s,C_DIM);
    }
    bool rolling=today && weather_slot==0;
    bool allday=!today && weather_slot==0;
    int start=rolling?now+1:index*24+(allday?2:6*((weather_slot+3)%4));
    if(PORTRAIT){
        if(live&&f->precip100>=0&&f->interval>0)
            snprintf(s,sizeof s,"%d分钟降水 %d.%02d mm",f->interval/60,f->precip100/100,f->precip100%100);
        else snprintf(s,sizeof s,"平均湿度 / 最高降水概率");
        label(14,79,s,C_DIM);
    }
    int y=78+extra;
    fb_rect(13,y-2,WIDTH-26,1,RULE);
    if(rolling)strcpy(s,start+5>index*24+23?"未来6小时 跨日":"未来6小时");
    else if(allday)strcpy(s,"全天趋势");
    else snprintf(s,sizeof s,"%02d-%02d时",start%24,start%24+5);
    label(13,y+2,s,C_TEXT);
    right(WIDTH-13,y+2,PORTRAIT?"降水概率":"气温℃ / 降水概率",C_DIM);
    if(!PORTRAIT && live && f->precip100>=0 && f->interval>0){
        snprintf(s,sizeof s,"%d分钟降水 %d.%02dmm",f->interval/60,f->precip100/100,f->precip100%100);
        hint(s,"KEY2 时段");
    }else hint("0/1 换日","KEY2 时段");
    wx_plot(f,start,allday?4:1);
}
static void weather_view(void){
    Forecast f;
    Weather w=weather_snapshot(&f);
    if(!w.configured||!w.valid||!f.count){
        centered(HEIGHT/2-28,!w.configured?"请先设置天气位置":w.failed?"天气更新失败":online?"正在更新天气":"等待联网",C_ACC);
        centered(HEIGHT/2+4,!w.configured?"手机控制台选择城市":w.failed?"稍后自动重试":"联网后自动更新",C_TEXT);
        if(!w.configured)centered(HEIGHT/2+30,"点击保存到设备",C_DIM);
        hint("长按 BOOT","KEY3 返回");
        return;
    }
    if(!weather_overview){wx_detail(&f,w);return;}
    if(weather_row>=f.count)weather_row=0;
    char s[64],percent[8];
    wx_percent(percent,f.humidity);
    snprintf(s,sizeof s,"%d℃  %s",w.temp,sky_name(w.code));
    label(14,40,s,w.stale?AMBER:C_ACC);
    snprintf(s,sizeof s,"湿度 %s",percent);
    right(WIDTH-14,40,s,C_TEXT);
    int header=PORTRAIT?86:63;
    snprintf(s,sizeof s,"%u 分钟前更新",(unsigned)(w.age/60));
    if(PORTRAIT)label(14,63,w.stale?"缓存数据":s,w.stale?AMBER:C_DIM);
    int col=PORTRAIT?60:84,range=WIDTH-(PORTRAIT?57:87);
    label(14,header,"日期",C_DIM);
    label(col,header,"天气",C_DIM);
    right(range,header,"低/高℃",C_DIM);
    right(WIDTH-14,header,"降雨",C_DIM);
    for(int i=0;i<f.count;i++){
        ForecastDay *d=&f.days[i];
        int y=header+(PORTRAIT?30:25)+i*(PORTRAIT?35:24);
        bool selected=i==weather_row;
        uint16_t ink=selected?C_INK:C_TEXT;
        if(selected)block(7,y-(PORTRAIT?6:3),WIDTH-14,PORTRAIT?29:22,SELECT);
        snprintf(s,sizeof s,"%.2s/%.2s",d->date+5,d->date+8);
        label(14,y,s,ink);label(col,y,sky_name(d->code),ink);
        if(d->low==WX_MISSING||d->high==WX_MISSING)strcpy(s,"--");
        else snprintf(s,sizeof s,"%d/%d",d->low,d->high);
        right(range,y,s,ink);
        wx_percent(percent,d->rain);
        right(WIDTH-14,y,percent,selected?C_INK:C_ACC);
    }
    wx_percent(percent,f.days[weather_row].humidity);
    snprintf(s,sizeof s,"平均湿度 %s",percent);
    char age[32];
    snprintf(age,sizeof age,"%u 分钟前",(unsigned)(w.age/60));
    hint(s,w.stale?"旧数据":PORTRAIT?"KEY3 返回":age);
}
