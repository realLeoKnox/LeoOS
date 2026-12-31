#pragma once
#include <stdint.h>
// Index of the logical pixel for physical ST7789 column x, row y.
// Quarter turns are counterclockwise in the panel's original coordinates.
static inline int source_pixel(int angle,int x,int y){
    switch(angle){
        case 1:return x*240+239-y;
        case 2:return 76799-y*320-x;
        case 3:return (319-x)*240+y;
        default:return y*320+x;
    }
}
