#pragma once
#include <stdint.h>
// RGB888 design tokens for the launcher. Convert to RGB565 only at paint time.
#define UI_INK      0x06231D
#define UI_BG       0x060C14
#define UI_TILE     0x17232F
#define UI_EDGE     0x384D5C
#define UI_ACCENT   0x75F5C2
#define UI_FOCUS    0x77F3C1
#define UI_TEXT     0xFAFCFF
#define UI_ICON     0xE0EBF0
#define UI_MUTED    0xBDCFD8
#define UI_SUBTLE   0x74909B
#define UI_ALERT    0xFFCA79
enum { TILE_W=94,TILE_H=78,TILE_R=13,TILE_X=11,TILE_Y=36,GAP=8,
       FOCUS_MS=140, PAGE_MS=150, FRAME_MS=36 };

// Approximate the LCD transfer curve at the five existing light settings.
// Use three small channel lookup tables instead of a second frame buffer.
static inline void panel_light_region(uint16_t *pixels,int count,int level){
    if(level>=5 || level<1)return;
    static const uint8_t scale[]={0,148,179,208,233};
    uint16_t red[32],green[64],blue[32];
    for(int i=0;i<64;i++){
        uint16_t value=(i*scale[level]+128)>>8;
        if(i<32){red[i]=value<<11;blue[i]=value;}
        green[i]=value<<5;
    }
    for(int i=0;i<count;i++){
        uint16_t p=pixels[i];
        pixels[i]=red[p>>11]|green[(p>>5)&63]|blue[p&31];
    }
}
static inline void panel_light(uint16_t *pixels,int level){
    panel_light_region(pixels,320*240,level);
}
