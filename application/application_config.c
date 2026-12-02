/**
 * Copyright (c) 2024 NewmanIsTheStar
 *
 * SPDX-License-Identifier: BSD-3-Clause
 */
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include <stdbool.h>
#include "pluto.h"
#include "config.h"
#include "application_config.h"

//#define DISABLE_CONFIG_UPGRADE

APP_CONFIG_T *cfg = NULL;

// application configuration conversion functions
void appcfg_blank_to_v1(void *previous_config);

// table of conversion functions -- these are run sequentially to convert to the latest version
// example: known versions are 1,2,3,4,5 and at start up the software finds version 2 then it will run conversions v2_to_v3, v3_to_v4 and v4_to_v5
CONFIG_CONVERSION_T appcfg_info[] =
{
    {1,      sizeof(APP_CONFIG_T),  offsetof(APP_CONFIG_T, version),   offsetof(APP_CONFIG_T, crc),   &appcfg_blank_to_v1},                 
};

int appcfg_info_rows = NUM_ROWS(appcfg_info);



/*!
 * \brief Set default values for configuration v1
 * 
 * \return 0 on success, -1 on error
 */
void appcfg_blank_to_v1(void *previous_config)
{
    int i;

    if (cfg)
    {
        printf("Initializing applicaton configuration version 1 @ %p\n", cfg);
        
        memset((char *)cfg, 0, sizeof(APP_CONFIG_T));

        // version
        cfg->version = 1;
        
        //home controller
        cfg->thermostat_enable = 1; 
        cfg->heating_gpio = -1; 
        cfg->cooling_gpio = -1; 
        cfg->fan_gpio = -1; 
        cfg->heating_to_cooling_lockout_mins = 10; 
        cfg->minimum_heating_on_mins = 5; 
        cfg->minimum_cooling_on_mins = 5; 
        cfg->minimum_heating_off_mins = 5; 
        cfg->minimum_cooling_off_mins = 5; 
        cfg->thermostat_mode = 0; 
        cfg->max_cycles_per_hour = 6;
        
        for(i=0; i<NUM_ROWS(cfg->setpoint_temperaturex10); i++)
        {
            cfg->setpoint_start_mow[i] = -1;
            cfg->setpoint_temperaturex10[i] = 210;
        }

        cfg->powerwall_ip[0] = 0;
        STRNCPY(cfg->powerwall_hostname, "powerwall", sizeof(cfg->powerwall_hostname));
        cfg->powerwall_password[0] = 0;

        cfg->grid_down_heating_setpoint_decrease = 10;
        cfg->grid_down_cooling_setpoint_increase = 10;
        cfg->grid_down_heating_disable_battery_level = 400;
        cfg->grid_down_heating_enable_battery_level = 600;
        cfg->grid_down_cooling_disable_battery_level = 700;
        cfg->grid_down_cooling_enable_battery_level = 900;
        
        for (i=0; i < 6; i++)
        {
            cfg->temperature_sensor_remote_ip[i][0] = 0;
        }          

        cfg->thermostat_mode_button_gpio = -1;
        cfg->thermostat_increase_button_gpio = -1;
        cfg->thermostat_decrease_button_gpio = -1;
        cfg->thermostat_temperature_sensor_clock_gpio = -1;
        cfg->thermostat_temperature_sensor_data_gpio = -1;
        cfg->thermostat_seven_segment_display_clock_gpio = -1;
        cfg->thermostat_seven_segment_display_data_gpio = -1; 

        cfg->outside_temperature_threshold = 50;

        cfg->thermostat_display_brightness = 7; 
        cfg->thermostat_display_num_digits = 4; 

        for(i=0; i<NUM_ROWS(cfg->setpoint_heating_temperaturex10); i++)
        {
            cfg->setpoint_heating_temperaturex10[i] = 210;
            cfg->setpoint_cooling_temperaturex10[i] = 210;        
        }

        cfg->thermostat_hysteresis = 10;


               
    }
    else
    {
        printf("Failed to initialize applicaiton configruation -- NULL pointer\n");
    }
}



