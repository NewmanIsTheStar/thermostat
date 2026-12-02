# INTERFACE library
add_library(application INTERFACE)
add_library(project::application ALIAS application)

# source files
target_sources(application INTERFACE
    
    ${CMAKE_CURRENT_LIST_DIR}/worker_tasks.c 
    ${CMAKE_CURRENT_LIST_DIR}/application_cgi.c 
    ${CMAKE_CURRENT_LIST_DIR}/application_ssi.c 
    ${CMAKE_CURRENT_LIST_DIR}/application_config.c 
    ${CMAKE_CURRENT_LIST_DIR}/application_web.c     
    ${CMAKE_CURRENT_LIST_DIR}/json_parser.c 
    ${CMAKE_CURRENT_LIST_DIR}/mqtt_task.c
    ${CMAKE_CURRENT_LIST_DIR}/powerwall.c
    ${CMAKE_CURRENT_LIST_DIR}/thermostat_aht10.c
    ${CMAKE_CURRENT_LIST_DIR}/thermostat_hvac.c
    ${CMAKE_CURRENT_LIST_DIR}/thermostat_metrics.c
    ${CMAKE_CURRENT_LIST_DIR}/thermostat_physical_ui.c
    ${CMAKE_CURRENT_LIST_DIR}/thermostat_task.c
    ${CMAKE_CURRENT_LIST_DIR}/thermostat_web_ui.c
    ${CMAKE_CURRENT_LIST_DIR}/tm1637.c    
)

# headers
target_include_directories(application INTERFACE 
    ${CMAKE_CURRENT_LIST_DIR}
)

# link dependencies
target_link_libraries(system INTERFACE
    pluto_core 
    pico_stdlib 
    hardware_pio
    hardware_flash
    hardware_dma
    pico_cyw43_arch_lwip_sys_freertos
    basic
)

# create "generated" directory
file(MAKE_DIRECTORY ${CMAKE_CURRENT_LIST_DIR}/generated)

# create pio header file for controlling seven segment display 
add_custom_command(OUTPUT ${CMAKE_CURRENT_LIST_DIR}/generated/tm1637.py
        DEPENDS ${CMAKE_CURRENT_LIST_DIR}/tm1637.pio
        COMMAND Pioasm -o python ${CMAKE_CURRENT_LIST_DIR}/tm1637.pio ${CMAKE_CURRENT_LIST_DIR}/generated/tm1637.py
        VERBATIM) 

pico_generate_pio_header(thermostat ${CMAKE_CURRENT_LIST_DIR}/tm1637.pio OUTPUT_DIR ${CMAKE_CURRENT_LIST_DIR}/generated)
