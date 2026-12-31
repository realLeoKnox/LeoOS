#pragma once
#include "driver/i2c_master.h"
void board_input_init(i2c_master_bus_handle_t bus,i2c_master_dev_handle_t expander);
int board_button(uint32_t now);
