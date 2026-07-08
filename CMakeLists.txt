cmake_minimum_required(VERSION 3.22)

#
# This file is generated only once,
# and is not re-generated if converter is called multiple times.
#
# User is free to modify the file as much as necessary
#

# Setup compiler settings
set(CMAKE_C_STANDARD 11)
set(CMAKE_C_STANDARD_REQUIRED ON)
set(CMAKE_C_EXTENSIONS ON)


# Define the build type
if(NOT CMAKE_BUILD_TYPE)
    set(CMAKE_BUILD_TYPE "Debug")
endif()

# Set the project name
set(CMAKE_PROJECT_NAME NFCAttend)

# Enable compile command to ease indexing with e.g. clangd
set(CMAKE_EXPORT_COMPILE_COMMANDS TRUE)

# Core project settings
project(${CMAKE_PROJECT_NAME})
message("Build type: " ${CMAKE_BUILD_TYPE})

# Enable CMake support for ASM and C languages
enable_language(C ASM)

# Create an executable object type
add_executable(${CMAKE_PROJECT_NAME})

# Add STM32CubeMX generated sources
add_subdirectory(cmake/stm32cubemx)

# Link directories setup
target_link_directories(${CMAKE_PROJECT_NAME} PRIVATE
    # Add user defined library search paths
)

target_sources(${CMAKE_PROJECT_NAME} PRIVATE
        # Add other user sources here
        #BSP-Libr
        User/Bsp/delay/delay_us.c
        User/Bsp/ds18b20/ds18B20.c
        User/Bsp/esp01/esp01s.c
        User/Bsp/Key/Key.c
        User/Bsp/LED/led.c
        User/Bsp/MIDI/midi.c
        User/Bsp/NFC/rc522.c
        User/Bsp/NFC/rc522_platform_stm32.c
        User/Bsp/OLED/F08_ASCII.c
        User/Bsp/OLED/F16_Full.c
        User/Bsp/OLED/GUISlim.c
        User/Bsp/OLED/ssd1306.c
        User/Bsp/RTC/bsp_rtc.c
        User/Bsp/UartDrv/uart_drv.c
        User/Bsp/w25qxx/w25qxx.c
)

# Add include paths
target_include_directories(${CMAKE_PROJECT_NAME} PRIVATE
        # Add user defined include paths
        #BSP-Libr
        User/Bsp/delay
        User/Bsp/delay
        User/Bsp/ds18b20
        User/Bsp/esp01
        User/Bsp/Key
        User/Bsp/LED
        User/Bsp/MIDI
        User/Bsp/NFC
        User/Bsp/OLED
        User/Bsp/RTC
        User/Bsp/UartDrv
        User/Bsp/w25qxx
        #User-App
        User/App
)

# Add project symbols (macros)
target_compile_definitions(${CMAKE_PROJECT_NAME} PRIVATE
    # Add user defined symbols
)

# Remove wrong libob.a library dependency when using cpp files
list(REMOVE_ITEM CMAKE_C_IMPLICIT_LINK_LIBRARIES ob)

# Add linked libraries
target_link_libraries(${CMAKE_PROJECT_NAME}
    stm32cubemx

    # Add user defined libraries
)
