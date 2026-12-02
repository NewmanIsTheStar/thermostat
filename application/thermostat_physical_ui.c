/**
 * Copyright (c) 2024 NewmanIsTheStar
 *
 * SPDX-License-Identifier: BSD-3-Clause
 */
#include <stdio.h>
#include <stdlib.h>

#include "pico/cyw43_arch.h"
#include "pico/stdlib.h"
#include "pico/util/datetime.h"
//#include "hardware/rtc.h"
#include "hardware/watchdog.h"
#include <hardware/flash.h>
#include "hardware/i2c.h"

#include "lwip/netif.h"
#include "lwip/ip4_addr.h"
#include "lwip/apps/lwiperf.h"
#include "lwip/opt.h"
#include "lwip/sockets.h"
#include "lwip/sys.h"

#include "FreeRTOS.h"
#include "FreeRTOSConfig.h"
#include "task.h"
#include "timers.h"
#include "queue.h"

#include "stdarg.h"

#include "watchdog.h"
// #include "weather.h"
#include "thermostat.h"
// #include "flash.h"
#include "calendar.h"
#include "utility.h"
#include "config.h"
// #include "led_strip.h"
// #include "message.h"
#include "altcp_tls_mbedtls_structs.h"
#include "powerwall.h"
#include "pluto.h"
#include "tm1637.h"
#include "application_web.h"
#include "application_config.h"

#define MQTT_FAKE_BUTTON_IRQ (69)

typedef enum
{
    DISPLAY_TEMPERATURE = 0,
    DISPLAY_HVAC_OFF    = 1,
    DISPLAY_HVAC_HEAT   = 2,    
    DISPLAY_HVAC_COOL   = 3,
    DISPLAY_HVAC_FAN    = 4,
    DISPLAY_HVAC_AUTO   = 5,
    DISPLAY_HVAC_HEAT_AND_COOL = 6,    
    DISPLAY_SETPOINT    = 7
} DISPLAY_STATE_T;

// external variables
// extern NON_VOL_VARIABLES_T config;
extern APP_WEB_VARIABLES_T app_web;


// global variables
static THERMOSTAT_MODE_T front_panel_mode = HVAC_AUTO;
static TickType_t front_panel_mode_change_tick = 0;
static int front_panel_base_temperaturex10 = 0;
static int display_setpoint_offset = 0;
static QueueHandle_t irq_queue = NULL;
static uint8_t passed_value = 0;
static bool display_gpio_ok = false;
static bool button_gpio_ok = false;
static bool mqtt_active = false;

/*!
 * \brief process button presses until inactivity timeout occurs
 * 
 * \return nothing
 */
bool handle_button_press_with_timeout(TickType_t timeout)
{
    bool button_pressed = false;
    int max_iterations = 400;

    if (button_gpio_ok)
    {
        do
        {
            if (xQueueReceive(irq_queue, &passed_value, timeout) == pdPASS)
            {
                if ((passed_value == cfg->thermostat_increase_button_gpio) ||
                    (passed_value == cfg->thermostat_decrease_button_gpio) ||
                    (passed_value == cfg->thermostat_mode_button_gpio))
                {
                    //printf("IRQ detected from GPIO%d\n", passed_value);
                    enable_irq(true);
                    button_pressed = true;  
                    mqtt_active = false;              
                }
                else if (passed_value == MQTT_FAKE_BUTTON_IRQ)
                {
                    //printf("mqtt fake button press detected\n");
                    mqtt_active = true;
                }
                else
                {
                    printf("Unexpected IRQ in message: %d\n", passed_value);
                    printf("WARNING: not reenabling IRQ\n");
                    button_pressed = false;                
                }
            }
            else
            {
                button_pressed = false;
            }

            if (gpio_get(cfg->thermostat_increase_button_gpio) == false)
            {                
                display_setpoint_offset+=10;
                //printf("INCREASE Button pressed. Setpoint offset = %d\n", display_setpoint_offset);                
            }

            if (gpio_get(cfg->thermostat_decrease_button_gpio) == false)
            {                
                display_setpoint_offset-=10;
                //printf("DECREASE Button pressed. Setpoint offset = %d\n", display_setpoint_offset);                
            }

            if (gpio_get(cfg->thermostat_mode_button_gpio) == false)
            {                
                front_panel_mode++;
                if (front_panel_mode >= NUM_HVAC_MODES) front_panel_mode = HVAC_AUTO;

                front_panel_mode_change_tick = xTaskGetTickCount();

                printf("MODE Button pressed. Mode = %d\n", front_panel_mode);                
            }

            // update display
            hvac_update_display(app_web.thermostat_temperature, front_panel_mode, front_panel_base_temperaturex10 + display_setpoint_offset);
            //printf("TEMP = %d SETPOINT = %d (%d + %d) MODE = %d\n", app_web.thermostat_temperature, setpointtemperaturex10 + display_setpoint_offset, setpointtemperaturex10, display_setpoint_offset, front_panel_mode);

            // deal with continual spurious interrupts or stuck button holding us in this loop forever
            if (--max_iterations <=0) break;

        } while (button_pressed);  
    }
    else
    {
        hvac_update_display(app_web.thermostat_temperature, front_panel_mode, front_panel_base_temperaturex10 + display_setpoint_offset);
        SLEEP_MS(1000);
    }

    return(button_pressed);
}


 /* \brief Control Seven Segment Display
 *
 * \param[in]   timer handle      handle of timer that expired
 * 
 * \return nothing
 */
void hvac_update_display(int temperaturex10, THERMOSTAT_MODE_T hvac_mode, int hvac_setpointx10)
{
    static DISPLAY_STATE_T display_state = DISPLAY_SETPOINT;
    static THERMOSTAT_MODE_T last_hvac_mode = 0;
    static int last_hvac_setpoint = 0;    
    static TickType_t last_display_state_change_tick = 0;
    TickType_t now_tick = 0;

    if (display_gpio_ok)
    {
        now_tick = xTaskGetTickCount();

        if (hvac_mode != last_hvac_mode)
        {
            // process mode change
            switch(hvac_mode)
            {
            default:
            case HVAC_OFF:
                display_state = DISPLAY_HVAC_OFF;
                break;
            case HVAC_HEATING_ONLY:
                display_state = DISPLAY_HVAC_HEAT;
                break;
            case HVAC_COOLING_ONLY:
                display_state = DISPLAY_HVAC_COOL;
                break;
            case HVAC_FAN_ONLY:
                display_state = DISPLAY_HVAC_FAN;
                break;
            case HVAC_AUTO:
                display_state = DISPLAY_HVAC_AUTO;
                break;
            case HVAC_HEAT_AND_COOL:
                display_state = DISPLAY_HVAC_HEAT_AND_COOL;
                break;                
            }

            last_hvac_mode = hvac_mode;
            last_display_state_change_tick = now_tick; 
            display_brightness(DISPLAY_MAX_BRIGHTNESS);  
        }
        else if (hvac_setpointx10 != last_hvac_setpoint)
        {
            // process setpoint change
            display_state = DISPLAY_SETPOINT;

            last_hvac_setpoint = hvac_setpointx10;
            last_display_state_change_tick = now_tick; 
            display_brightness(DISPLAY_MAX_BRIGHTNESS);        
        }
        else if ((now_tick-last_display_state_change_tick) > 10000)
        {
            // revert to displaying current temperature
            display_state = DISPLAY_TEMPERATURE;  
            display_brightness(cfg->thermostat_display_brightness);  
        }

        switch(display_state)
        {
            default:
            case DISPLAY_TEMPERATURE:
                tm1637_display(temperaturex10/10, false);       
                break;
            case DISPLAY_HVAC_OFF:
                tm1637_display_word("OFF", false);       
                break;  
            case DISPLAY_HVAC_HEAT:
                tm1637_display_word("HEAT", false);     
                break;             
            case DISPLAY_HVAC_COOL:
                tm1637_display_word("COOL", false);      
                break;  
            case DISPLAY_HVAC_FAN:
                tm1637_display_word("FAN", false);    
                break;             
            case DISPLAY_HVAC_AUTO:
                tm1637_display_word("AUTO", false);    
                break;   
            case DISPLAY_HVAC_HEAT_AND_COOL:
                tm1637_display_word("H-C", false);    
                break;                                                               
            case DISPLAY_SETPOINT:
                tm1637_display(hvac_setpointx10/10, false); 
                break;
        }
    }
}

void enable_irq(bool state) 
{
    gpio_set_irq_enabled_with_callback(cfg->thermostat_mode_button_gpio,
                                       GPIO_IRQ_EDGE_FALL,
                                       state,
                                       &gpio_isr);

    gpio_set_irq_enabled_with_callback(cfg->thermostat_increase_button_gpio,
                                       GPIO_IRQ_EDGE_FALL,
                                       state,
                                       &gpio_isr);

    gpio_set_irq_enabled_with_callback(cfg->thermostat_decrease_button_gpio,
                                       GPIO_IRQ_EDGE_FALL,
                                       state,
                                       &gpio_isr);                                                                                                                     
}

void gpio_isr(uint gpio, uint32_t events)
{
  // Clear the URQ source
  enable_irq(false);

  static uint8_t irq_gpio_number = GP_UNINITIALIZED;

  irq_gpio_number = gpio;

  // Signal the alert clearance task
  xQueueSendToBackFromISR(irq_queue, &irq_gpio_number, 0);

}

int initialize_physical_buttons(int mode_button_gpio, int increase_button_gpio, int decrease_button_gpio)
{
    int err = 0;

    if (button_gpio_ok)
    {
        // configure gpio for front panel push buttons
        gpio_init(cfg->thermostat_mode_button_gpio);
        gpio_set_dir(cfg->thermostat_mode_button_gpio, false);    
        gpio_pull_up(cfg->thermostat_mode_button_gpio);

        gpio_init(cfg->thermostat_increase_button_gpio);
        gpio_set_dir(cfg->thermostat_increase_button_gpio, false);    
        gpio_pull_up(cfg->thermostat_increase_button_gpio);

        gpio_init(cfg->thermostat_decrease_button_gpio);
        gpio_set_dir(cfg->thermostat_decrease_button_gpio, false);    
        gpio_pull_up(cfg->thermostat_decrease_button_gpio);    

        // create queue for to pass interrupt messages to task
        irq_queue = xQueueCreate(1, sizeof(uint8_t));

        enable_irq(true);

        err = 0;
    }
    else
    {
        err = 1;
    }

    return(err);
}

THERMOSTAT_MODE_T get_front_panel_mode(void)
{
    static THERMOSTAT_MODE_T stable_mode = HVAC_AUTO;
    TickType_t now_tick = 0;

    now_tick = xTaskGetTickCount();

    // user has to stop pressing buttons for 5 seconds before we process the mode
    if ((stable_mode != front_panel_mode) && ((now_tick - front_panel_mode_change_tick) > 5000))
    {
        stable_mode = front_panel_mode;
    }
    
    // if the mode is changed by mqtt then process it immediately
    if  (mqtt_active)
    {
        stable_mode = front_panel_mode;
    }
   
    return (stable_mode);
}

//TODO: allow user to set pins back to "none"in UI and disable display.  Also investigate why display fails to initialize when pins are defined (without a reboot).
// ALSO investigate why web ui schedule grid is not updated if display is physically disconnected -- stays at default 70 degrees for all periods
int display_initialize(void)
{
    int err = 0;

    if (display_gpio_ok)
    {
        if (!tm1637_set_display_size(cfg->thermostat_display_num_digits))
        {
            tm1637_init(cfg->thermostat_seven_segment_display_clock_gpio, cfg->thermostat_seven_segment_display_data_gpio);
            display_brightness(cfg->thermostat_display_brightness); 
            tm1637_display_word("BOOT", false); 
            
            err = 0;
        }
        else
        {
            err = 1;
        }
    }

    return(err);
}

int display_gpio_enable(bool enable)
{
    display_gpio_ok = enable;
}

int button_gpio_enable(bool enable)
{
    button_gpio_ok = enable;
}

int display_brightness(int brightness)
{
    int err = 0;
    static int last_display_brightness = 0;

    if (brightness != last_display_brightness)
    {
        // make brightness change
        tm1637_set_brightness(brightness); 
        last_display_brightness = brightness;
    }

    return(err);
}

int display_get_base_temperature(void)
{
    return(front_panel_base_temperaturex10);
}

int display_set_base_temperature(int base_temperature)
{
    int err = 0;

    // base setpoint defined by schedule that user may offset using front panel buttons
    front_panel_base_temperaturex10 = base_temperature;

    return(err);
}

int display_get_setpoint_offset(void)
{
    return(display_setpoint_offset);
}

int display_set_setpoint_offset(int new_offset)
{
    display_setpoint_offset = new_offset;

    return(0);
}

int display_set_mode(THERMOSTAT_MODE_T new_mode)
{
     front_panel_mode = new_mode;

    return(0);
}

void display_fake_button_press(void)   
{
  // MQTT commands are treated like front panel button inputs
  // a fake button interrupt causes the thermostat task to react immediately to MQTT commands    
  static uint8_t fake_button_irq_number = MQTT_FAKE_BUTTON_IRQ;

  if (irq_queue)
  {
    // pretend a physical button was pressed so that the mqtt command is processed like front panel inputs
    xQueueSend(irq_queue, &fake_button_irq_number, 0);
  }
}