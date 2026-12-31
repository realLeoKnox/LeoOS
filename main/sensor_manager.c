#include "sensor_manager.h"
#include "sensor_math.h"
#include "esp_log.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include <math.h>
#include <stdlib.h>
#include <string.h>
#include <stdatomic.h>

static SensorState state;
static Orientation orientation;
static i2c_master_dev_handle_t ap,qma;
static unsigned range;
static atomic_uint mic;
static bool ap_ready,qma_ready;
static uint32_t previous_light,previous_motion;
const SensorState *sensors(void){return &state;}
bool sensors_take_lift(void){bool b=state.lift;state.lift=false;return b;}
void sensors_audio(unsigned peak){atomic_store(&mic,peak);}
void sensors_toggle_rotation(void){
    state.rotate=!state.rotate;
    orientation=(Orientation){.candidate=-1};
    ESP_LOGI("sensors","rotation=%d",state.rotate);
}
void sensors_turn(int step){
    state.rotate=false;
    state.angle=(state.angle+4+step)%4;
    ESP_LOGI("sensors","locked angle=%d",state.angle*90);
}
static bool read_reg(i2c_master_dev_handle_t dev,uint8_t r,uint8_t *b,unsigned n){
    return i2c_master_transmit_receive(dev,&r,1,b,n,20)==ESP_OK;
}
static bool write_reg(i2c_master_dev_handle_t dev,uint8_t r,uint8_t v){
    uint8_t pair[]={r,v};
    return i2c_master_transmit(dev,pair,sizeof pair,20)==ESP_OK;
}
static bool enable_ap(void){
    uint8_t mode,gain;
    if(!write_reg(ap,0,4))return false;
    vTaskDelay(pdMS_TO_TICKS(30));
    if(!write_reg(ap,0,3)||!read_reg(ap,0,&mode,1)||(mode&7)!=3||!read_reg(ap,0x10,&gain,1))return false;
    range=(gain>>4)&3;
    return true;
}
static bool enable_accel(void){
    uint8_t id=0;
    if(!read_reg(qma,0,&id,1)||id!=0x90)return false;
    ESP_LOGI("sensors","QMA6100P id=0x%02x",id);
    // Alientek 22_qma6100p power sequence; no step interrupts.
    static const uint8_t init[][3]={{0x36,0xb6,5},{0x36,0,10},{0x11,0x80,0},{0x11,0x84,0},
        {0x4a,0x20,0},{0x56,1,0},{0x5f,0x80,1},{0x5f,0,10},{0x0f,4,0},{0x10,0,0},{0x11,0x84,0}};
    for(int i=0;i<sizeof init/sizeof *init;i++){
        if(!write_reg(qma,init[i][0],init[i][1]))return false;
        if(init[i][2])vTaskDelay(pdMS_TO_TICKS(init[i][2]));
    }
    uint8_t r;
    return read_reg(qma,0x0f,&r,1) && (r&15)==4;
}
void sensors_init(i2c_master_bus_handle_t bus){
    i2c_device_config_t c={.dev_addr_length=I2C_ADDR_BIT_LEN_7,.device_address=0x1e,.scl_speed_hz=100000};
    if(i2c_master_bus_add_device(bus,&c,&ap)==ESP_OK)ap_ready=enable_ap();
    c.device_address=0x12;
    if(i2c_master_probe(bus,c.device_address,30)==ESP_OK &&
       i2c_master_bus_add_device(bus,&c,&qma)==ESP_OK)qma_ready=enable_accel();
    state.rotate=qma_ready;
    ESP_LOGI("sensors","AP3216C=%d range=%u QMA6100P=%d",ap_ready,range,qma_ready);
}
static void accel(uint32_t now){
    static int last[3],motion_count;
    static uint32_t quiet;
    uint8_t raw[6];
    if(!read_reg(qma,1,raw,sizeof raw)){
        state.accel_ok=false;state.lift=false;
        orientation.candidate=-1;qma_ready=false;return;
    }
    int delta=0;
    for(int i=0;i<3;i++){
        int v=sample_mg(raw[i*2],raw[i*2+1]);
        delta+=abs(v-last[i]);last[i]=v;state.mg[i]=v;
    }
    int x=last[0],y=last[1],z=last[2];
    state.pitch=(int)lroundf(57.29578f*atan2f(-x,hypotf(y,z)));
    state.roll=(int)lroundf(57.29578f*atan2f(y,z));
    bool valid=state.accel_ok;state.accel_ok=true;
    if(!valid || now<3000)return;
    if(delta<140){if(!quiet)quiet=now;motion_count=0;}
    else if(delta>300){
        if(quiet && now-quiet>900)state.lift=true;
        quiet=0;
        if(delta>700)motion_count++;
        if(now-state.last_motion>850 && (delta>1550 || motion_count>=3)){
            if(motion_count>=3)state.shakes++;else state.taps++;
            state.last_motion=now;motion_count=0;
        }
    }
    if(state.rotate){
        int angle=orientation_update(&orientation,x,y,delta,now,state.angle);
        if(angle!=state.angle)ESP_LOGI("sensors","orientation=%d x=%d y=%d",angle*90,x,y);
        state.angle=angle;
    }

}
bool sensors_poll(uint32_t now){
    static uint32_t history_time,last_log;
    static int errors;
    static uint32_t audio_time,retry;
    if(now-audio_time>=125){state.peak=atomic_exchange(&mic,0);audio_time=now;}
    if(!qma_ready && qma && now-retry>=15000){retry=now;qma_ready=enable_accel();}
    if(qma_ready && now-previous_motion>=40){previous_motion=now;accel(now);}
    if(now-previous_light<(ap_ready?125:15000))return false;
    previous_light=now;

    if(!ap_ready && ap)ap_ready=enable_ap();
    uint8_t b[6];
    bool ok=ap_ready;
    for(int i=0;i<6 && ok;i++)ok=read_reg(ap,0x0a+i,&b[i],1);
    if(!ok){
        if(++errors>=3){state.light_ok=false;ap_ready=false;errors=0;memset(state.history,0,sizeof state.history);}
        return false;
    }
    errors=0;state.light_ok=true;
    state.als=(b[3]<<8)|b[2];state.ps=sample_ps(b[4],b[5]);state.ir=sample_ir(b[0],b[1]);
    state.lux100=estimate_lux100(state.als,range);
    if(now-history_time>=1000){
        history_time=now;memmove(state.history,state.history+1,47*sizeof(uint16_t));state.history[47]=state.als;
    }
    if(now-last_log>15000 || !last_log){
        last_log=now;
        ESP_LOGI("sensors","ALS=%d lux100=%d PS=%d IR=%d accel=%d mg=(%d,%d,%d) pitch=%d roll=%d",state.als,state.lux100,state.ps,state.ir,state.accel_ok,state.mg[0],state.mg[1],state.mg[2],state.pitch,state.roll);
    }
    return true;
}
