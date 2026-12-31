// Portrait uses the same data and input model, with a 240 px line length.
static void portrait_table(struct tm t){
    char b[112];
    struct tm dt=at(t,off);
    int w=teaching_week(&dt),now=t.tm_hour*60+t.tm_min;
    course_t *a[MAX_COURSES];
    int n=courses_on(off,&t,a,MAX_COURSES);
    row=bound(row,n?n-1:0);
    if(page==DETAIL&&!n)page=DAY;
    fb_fill(C_BG);
    snprintf(b,sizeof b,"%02d/%02d 周%s",dt.tm_mon+1,dt.tm_mday,wd[dt.tm_wday]);
    right(228,13,b,C_DIM);
    if(page==HOME){
        strftime(b,sizeof b,"%H:%M",&t);draw_text(12,7,b,C_TEXT,2);
        block(10,52,220,108,C_CARD);
        int d=0,i=0;
        while(i<n && minutes(a[i]->end)<=now)i++;
        bool live=i<n && minutes(a[i]->start)<=now;
        course_t *c=live?a[i]:upcoming(t,&d);
        if(c){
            struct tm next=at(t,d);
            snprintf(b,sizeof b,"%02d/%02d",next.tm_mon+1,next.tm_mday);
            label(20,65,live?"上课中":d?b:"下一节",C_ACC);
            snprintf(b,sizeof b,"%s-%s",c->start,c->end);right(219,65,b,C_TEXT);
            draw_text_clip(20,97,c->name,C_TEXT,220);
            snprintf(b,sizeof b,"%s  %s",room(c,teaching_week(&next)),c->teacher);
            draw_text_clip(20,128,b,C_DIM,220);
        }else centered(96,"本学期暂无后续课程",C_DIM);
        snprintf(b,sizeof b,"今天  %d 节",n);label(12,177,b,C_ACC);
        if(w>0 && w<=total_weeks){snprintf(b,sizeof b,"第 %d 周",w);right(228,177,b,C_DIM);}
        int base=bound(i,n>3?n-3:0);
        for(int j=base;j<n&&j<base+3;j++){
            int y=207+27*(j-base);
            label(12,y,a[j]->start,C_DIM);draw_text_clip(66,y,a[j]->name,C_TEXT,229);
        }
    }else if(page==DAY){
        label(12,13,"单日课表",C_ACC);
        int base=row/4*4;
        if(!n)centered(138,"当天无课程",C_DIM);
        for(int i=base;i<n&&i<base+4;i++){
            int y=44+60*(i-base);
            block(10,y,220,55,i==row?SELECT:C_CARD);
            snprintf(b,sizeof b,"%s-%s",a[i]->start,a[i]->end);
            label(18,y+7,b,i==row?C_INK:C_ACC);
            draw_text_clip(116,y+7,room(a[i],w),i==row?C_INK:C_DIM,222);
            draw_text_clip(18,y+31,a[i]->name,i==row?C_INK:C_TEXT,222);
        }
    }else if(page==WEEK){
        label(12,13,"周课表",C_ACC);
        for(int i=0;i<7;i++){
            int day=first_day(t,off)+i,y=44+i*34;
            struct tm date=at(t,day);
            int count=courses_on(day,&t,a,MAX_COURSES);
            if(day==off)block(9,y,222,30,SELECT);
            snprintf(b,sizeof b,"周%s %02d/%02d",wd[date.tm_wday],date.tm_mon+1,date.tm_mday);
            label(16,y+7,b,day==off?C_INK:C_TEXT);
            if(count)snprintf(b,sizeof b,"%d节 %s",count,a[0]->start);else strcpy(b,"无课");
            right(222,y+7,b,day==off?C_INK:C_DIM);
        }
    }else if(page==DETAIL){
        label(12,13,"课程详情",C_ACC);
        course_t *c=a[row];
        snprintf(b,sizeof b,"%s - %s",c->start,c->end);draw_text(14,55,b,C_ACC,2);
        draw_text_clip(12,106,c->name,C_TEXT,230);
        draw_text_clip(12,140,c->teacher,C_DIM,230);
        draw_text_clip(12,174,room(c,w),C_TEXT,230);
        label(12,218,"周次",C_DIM);
        int weeks=bound(total_weeks,31),step=216/(weeks?weeks:1);
        for(int i=1;i<=weeks;i++){
            int x=12+(i-1)*step;
            fb_rect(x,248,step-2,12,c->weeks_mask&(1u<<i)?C_ACC:RULE);
            if(i==w)fb_rect(x,264,step-2,2,AMBER);
        }
    }else{
        label(12,13,"功能菜单",C_ACC);
        for(int i=0;i<6;i++){
            int y=44+i*40;
            block(10,y,220,35,i==option?SELECT:C_CARD);
            label(19,y+9,items[i],i==option?C_INK:C_TEXT);
            snprintf(b,sizeof b,"%s %d%%",sensor_ok&&auto_light?"自动":"手动",level*20);
            right(219,y+9,i==3?b:i==5?(online?"已连接":"未连接"):">",i==option?C_INK:C_DIM);
        }
    }
    hint(notice[0]?notice:page==HOME?"课程表":"KEY2 确认",!online?"离线":syncing?"同步中":failed?"同步失败":last_fetch_str);
}
