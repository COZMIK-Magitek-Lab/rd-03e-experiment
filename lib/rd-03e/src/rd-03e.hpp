/**
 * @file rd-03e.hpp
 * @brief UART driver for the rd-03e mmWave sensor.
 * 
 * Designed specifically for the distance measurement firmware.
 * Not for the gesture recognition firmware.
 */

#pragma once
#include<cstdint>

/**
 * @brief rd-03e sensor data.
 * 
 */
struct rd03e_reading {
    /** 
     * @brief The distance of the detected object in centimeters.
    */
    uint16_t distance = 0;

    /**
     * Detection status.
     * 
     * - 0x00: No target detected.
     * - 0x01: Moving target.
     * - 0x02: Stationary target. Micro motion detected.
     */
    uint8_t status = 0; 
};

void rd03e_init(int8_t rx_pin);

/**
 * @brief Read and parse the radar data from the UART buffer.
 * The rd-03e sensor continously pushes data over UART.
 * The microcontroller typically handles putting that data in a buffer for you to read from later.
 * Reading from the buffer is usually pretty fast, so you don't have to worry about the while loop being used here holding up your program. * 
 * @warning This sensor sends a 7-byte packet at about 20 Hz. If you ignore reading the buffer long enough, you may drop incoming packets.
 * @return Boolean indicating new data is available.
 */
bool rd03e_read_buffer();

/**
 * @brief Retreives the latest decoded sensor readings.
 * @return rd03e_reading struct containing the latest distance in cm and the movement status of the detected body.
 */
rd03e_reading rd03e_get_reading();