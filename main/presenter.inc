// One framebuffer, one DMA stripe. Only the display worker waits for LCD I/O.
// The main task drops intermediate frames while this buffer is in flight.
#include <stdatomic.h>
#include "rotation.h"
#include "esp_rom_crc.h"
static atomic_bool in_flight;
static TaskHandle_t presenter;
static struct {
    int slide,brightness;
    bool verify;int angle;
    DesktopState state;
} frame;
static bool can_draw(void){return !atomic_load_explicit(&in_flight,memory_order_acquire);}
static void present_task(void *arg){
    for(;;){
        ulTaskNotifyTake(pdTRUE,portMAX_DELAY);
        if(can_draw())continue;
        int64_t begin=esp_timer_get_time();
        uint32_t crc=0;
        for(int y=0;y<LCD_H;y+=STRIPE_ROWS){
            int rows=LCD_H-y<STRIPE_ROWS?LCD_H-y:STRIPE_ROWS;
            int pad=y==0?frame.slide:0;
            for(int i=0;i<pad*LCD_W;i++)stripe[i]=C_BG;
            int offset=(y+pad-frame.slide)*LCD_W;
            if(frame.angle){
                for(int i=0;i<(rows-pad)*LCD_W;i++)stripe[pad*LCD_W+i]=fb[source_pixel(frame.angle,i%LCD_W,(offset+i)/LCD_W)];
            }else memcpy(stripe+pad*LCD_W,fb+offset,(rows-pad)*LCD_W*sizeof(*stripe));
            if(frame.verify)crc=esp_rom_crc32_le(crc,(const uint8_t*)stripe,rows*LCD_W*2);
            ESP_ERROR_CHECK(esp_lcd_panel_draw_bitmap(panel,0,y,LCD_W,y+rows,stripe));
            xSemaphoreTake(drawn,portMAX_DELAY);
        }
        if(frame.verify){
            const DesktopState *s=&frame.state;
            ESP_LOGI("LCD_OK","focus=%d clock=%s link=%d sd=%d free=%llu brightness=%d crc=%08lx stripes=15 us=%lld stack=%u angle=%d",
                s->focus,s->clock,s->link,s->card,(unsigned long long)s->available,frame.brightness,
                (unsigned long)crc,(long long)(esp_timer_get_time()-begin),(unsigned)uxTaskGetStackHighWaterMark(NULL),frame.angle);
        }
        atomic_store_explicit(&in_flight,false,memory_order_release);
    }
}
static void present(int slide,const DesktopState *s,int brightness){
    frame.slide=slide;frame.angle=screen_angle;
    frame.verify=(s!=NULL);
    if(s)frame.state=*s;
    frame.brightness=brightness;
    atomic_store_explicit(&in_flight,true,memory_order_release);
    xTaskNotifyGive(presenter);
}
