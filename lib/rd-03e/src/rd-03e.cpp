#include <Arduino.h>
#include <rd-03e.hpp>

static void parse_data();

struct ParserState {
    uint8_t frame_buffer[3];
    uint8_t buffer_index = 0;
    uint8_t prev_byte = 0x00;
    bool reading_data = false;
};

static ParserState rx_state;
static rd03e_reading sensor_reading;

void rd03e_init(int8_t rx_pin) {
    Serial1.begin(256000, SERIAL_8N1, rx_pin, -1);
}


bool rd03e_read_buffer() {
    bool new_frame_ready = false;

    while (Serial1.available() > 0) {
    // Read one byte at a time
    uint8_t incomingByte = Serial1.read();
    if (incomingByte == 0xAA && rx_state.prev_byte == 0xAA) {
      rx_state.reading_data = true;
      rx_state.buffer_index = 0;
    } else if (incomingByte == 0x55 && rx_state.buffer_index >= 3) {
      rx_state.reading_data = false;
      if (rx_state.prev_byte== 0x55) {
        rx_state.buffer_index = 0;
        parse_data();
        new_frame_ready = true;
      }
    } else if (rx_state.reading_data && rx_state.buffer_index < 3) {
      rx_state.frame_buffer[rx_state.buffer_index] = incomingByte;
      rx_state.buffer_index++;
    }

    rx_state.prev_byte = incomingByte;
  }

  return new_frame_ready;
}

bool rd03e_read_buffer2() {
    bool new_frame_ready = false;
    static uint8_t state = 0;
    static uint8_t buffer_index = 0;
    static uint8_t buffer[5];

    while (Serial1.available() > 0) {
        uint8_t incoming_byte = Serial1.read();

        switch (state)
        {
        case 0:
            if (incoming_byte == 0xAA) {
                state = 1;
            }
            break;
        case 1:
            if (incoming_byte == 0xAA) {
                state = 2;
                buffer_index = 0;
            }
            else {
                state = 0;
            }
            break;
        case 2:
            // buffer_index == 0 indicates this is the first time case 2 has been entered, except after when this edge case is hit.
            if (incoming_byte == 0xAA && buffer_index == 0) {
                // The third byte, which should be the Status value was read as 0xAA, which is not a valid Status value.
                // The first byte may have been a left over from an unfinished read.
                // We still have two 0xAA in a row, so we'll resume from here, skipping to the next loop iteration.
                break;
            }

            buffer[buffer_index] = incoming_byte;
            buffer_index++;

            if (buffer_index == 5) {
                state = 0;
                buffer_index = 0;

                if (buffer[3]== 0x55 && buffer[4] == 0x55) {
                    rx_state.frame_buffer[0] = buffer[0]; 
                    rx_state.frame_buffer[1] = buffer[1];
                    rx_state.frame_buffer[2] = buffer[2];
                    new_frame_ready = true;
                }
            }
            break;
        
        default:
            state = 0;
            buffer_index = 0;
            break;
        }
    }
    return new_frame_ready;
}

/**
 * @brief Parses the sensor data and saves it to the sensor read
 */
static void parse_data() {
    uint8_t status = rx_state.frame_buffer[0];
    uint16_t distance = rx_state.frame_buffer[1] | (rx_state.frame_buffer[2] << 8);
    sensor_reading.status = status;
    sensor_reading.distance = distance;
}

rd03e_reading rd03e_get_reading() {
    return sensor_reading;
}