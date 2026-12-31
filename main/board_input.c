#include "board_input.h"
#include "sense.h"
#include "esp_log.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"

#include "sensor_manager.h"
static i2c_master_dev_handle_t keys;
static Button button;
static bool read8(i2c_master_dev_handle_t dev,uint8_t reg,uint8_t *value){
    return i2c_master_transmit_receive(dev,&reg,1,value,1,40)==ESP_OK;
}
void board_input_init(i2c_master_bus_handle_t bus,i2c_master_dev_handle_t expander){
    keys=expander;
    sensors_init(bus);
}
int board_button(uint32_t now){
    uint8_t value;
    if(!read8(keys,1,&value)) return 0;
    int bits=(value>>4)^15;
    int key=bits==8?1:bits==4?2:bits==2?3:bits==1?4:0;
    int event=key_sample(&button,key,now);
    if(event) ESP_LOGI("sense","KEY%d %s",(event-1)%4,event>4?"long":"short");
    return event;
}
