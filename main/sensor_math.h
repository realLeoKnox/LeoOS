#pragma once
#include <stdint.h>
static inline int sample_mg(uint8_t lo,uint8_t hi){
    int value=(int16_t)((hi<<8)|lo);
    return (value>>2)*1000/1024;
}
static inline int estimate_lux100(int als,unsigned range){
    // Nominal ALS resolution from the AP3216C ALS configuration table.
    static const unsigned factor[]={3500,788,197,49};
    return (als*factor[range&3]+50)/100;
}
static inline int sample_ir(unsigned lo,unsigned hi){return lo&128?-1:(int)((hi<<2)|(lo&3));}
static inline int sample_ps(unsigned lo,unsigned hi){return lo&64?-1:(int)(((hi&63)<<4)|(lo&15));}

typedef struct {int candidate;uint32_t since;} Orientation;
// Calibrated landscape is -Y. Ignore flat, diagonal and moving samples.
static inline int orientation_update(Orientation *o,int x,int y,int delta,uint32_t now,int angle){
    int ax=x<0?-x:x,ay=y<0?-y:y,pose=-1;
    if(delta<=140){
        if(ay>300 && ay>ax+180)pose=y<0?0:2;
        else if(ax>300 && ax>ay+180)pose=x>0?1:3;
    }
    if(pose<0 || pose!=o->candidate){
        o->candidate=pose;o->since=now;return angle;
    }
    return now-o->since>=800?pose:angle;
}
