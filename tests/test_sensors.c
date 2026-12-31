#include <assert.h>
#include "rotation.h"
#include "sensor_math.h"
int main(void){
    assert(sample_mg(0,16)==1000);
    assert(sample_mg(3,240)==-1000);
    assert(sample_mg(0,128)==-8000);
    assert(sample_ps(15,63)==1023 && sample_ps(64,0)==-1);
    assert(sample_ir(3,255)==1023 && sample_ir(128,0)==-1);
    assert(estimate_lux100(100,0)==3500);
    assert(estimate_lux100(100,3)==49);
    assert(estimate_lux100(65535,0)==2293725);
    Orientation o={.candidate=-1};
    const int x[]={0,1000,0,-1000},y[]={-1000,0,1000,0};
    for(int i=0;i<4;i++){
        int prev=(i+3)%4;
        assert(orientation_update(&o,x[i],y[i],20,100,prev)==prev);
        assert(orientation_update(&o,x[i],y[i],20,899,prev)==prev);
        assert(orientation_update(&o,x[i],y[i],20,900,prev)==i);
        assert(orientation_update(&o,0,0,0,2000,i)==i);
        assert(orientation_update(&o,710,710,0,3100,i)==i);
        assert(orientation_update(&o,930,0,800,4000,i)==i);
        unsigned char seen[76800]={0};
        for(int j=0;j<76800;j++){
            int k=source_pixel(i,j%320,j/320);
            assert(k>=0 && k<76800 && !seen[k]);seen[k]=1;
        }
    }
}
