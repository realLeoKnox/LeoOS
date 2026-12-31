#include "motion.h"
#include <assert.h>
int main(void){
    Motion m={0};
    assert(motion_tick(&m,6,0,10));
    assert(motion_sample(&m,10)==255);
    assert(motion_tick(&m,6,1,15));
    assert(motion_sample(&m,15)==0);
    assert(!motion_tick(&m,6,1,18));
    assert(motion_tick(&m,6,1,65));
    int a=motion_sample(&m,65);
    assert(a>0 && a<255);
    assert(motion_tick(&m,6,2,66) && m.previous==1);
    assert(motion_sample(&m,300)==255 && !m.moving);
    assert(motion_tick(&m,1,2,UINT32_MAX-20) && m.entering);
    assert(motion_sample(&m,UINT32_MAX-20)==0);
    assert(motion_tick(&m,1,2,60));
    assert(motion_sample(&m,60)<255);
    assert(motion_sample(&m,201)==255);
    assert(!motion_tick(&m,1,2,205));
}
