#pragma once
#include <stdint.h>
#include <stdbool.h>
#include "theme.h"
typedef struct {
    int page,focus,previous;
    uint32_t start,last;
    bool entering,moving,valid;
} Motion;

// No frame backlog. Elapsed time, rather than the number of draws, drives motion.
static inline bool motion_tick(Motion *m,int page,int focus,uint32_t now){
    if(!m->valid){
        *m=(Motion){.valid=true,.page=page,.previous=focus,.focus=focus};
        return true;
    }
    if(page!=m->page || focus!=m->focus){
        m->entering=(page!=m->page);
        m->previous=m->entering?focus:m->focus;
        m->page=page;m->focus=focus;m->moving=true;
        m->start=now;m->last=now-FRAME_MS;
        return true;
    }
    return m->moving && (uint32_t)(now-m->last)>=FRAME_MS;
}
static inline int motion_sample(Motion *m,uint32_t now){
    m->last=now;
    uint32_t elapsed=now-m->start,duration=m->entering?PAGE_MS:FOCUS_MS;
    if(!m->moving || elapsed>=duration){m->moving=false;return 255;}
    unsigned left=(duration-elapsed)*255/duration;
    return 255-(left*left/255);
}
