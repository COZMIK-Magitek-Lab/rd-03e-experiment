#include <Arduino.h>
#include <M5Cardputer.h>

void display_data();

// Define your custom RX and TX pins
#define RADAR_RX_PIN 2
#define RADAR_TX_PIN 1

void setup() {
  auto cfg = M5.config();
  M5Cardputer.begin(cfg);
  M5Cardputer.Speaker.setVolume(200);

  // USB Serial Monitor for debugging
  Serial.begin(115200);

  // Initialize UART1: (baud_rate, config, rx_pin, tx_pin)
  Serial1.begin(256000, SERIAL_8N1, RADAR_RX_PIN, RADAR_TX_PIN);
  Serial.write("Starting!");
}

uint8_t frame_buffer[3];
bool reading_data = false;
uint8_t buffer_index = 0; // a frame is 3 bytes of data. I'll use this to track which one I'm currently reading.
uint8_t prev_byte = 0x00;
uint16_t max_distance = 0;

unsigned long last_beep_ms = 0;
unsigned long last_valid_target_ms = 0;
uint16_t beep_interval_ms = 1000;

void loop() {
  // Check if bytes are waiting in the UART buffer
  while (Serial1.available() > 0) {
    // Serial.write("meow");
    // Read one byte at a time
    uint8_t incomingByte = Serial1.read();
    if (incomingByte == 0xAA && prev_byte == 0xAA) {
      reading_data = true;
      buffer_index = 0;
    } else if (incomingByte == 0x55 && buffer_index >= 3) {
      reading_data = false;
      if (prev_byte== 0x55) {
        buffer_index = 0;
        display_data();
      }
    } else if (reading_data) {
      frame_buffer[buffer_index] = incomingByte;
      buffer_index++;
    }

    prev_byte = incomingByte;
    
    // Print it to the USB Serial Monitor
    // Serial.write(incomingByte);
  }

   // Only beep if a target was seen within the last 100 ms
  bool target_active = (millis() - last_valid_target_ms) <= 100;

  if (target_active && (millis() - last_beep_ms >= beep_interval_ms)) {
    M5Cardputer.Speaker.tone(1000, 40);
    last_beep_ms = millis();
  }
}

void display_data() {
  uint8_t status = frame_buffer[0];
  uint16_t distance = frame_buffer[1] | (frame_buffer[2] << 8);
  if (distance > max_distance) {
    max_distance = distance;
  }
  Serial.printf("Max distance: %u cm\n", max_distance);
  Serial.printf("Status: 0x%02X | Dist: %u cm\n", status, distance);

  if (status == 0x01 || status == 0x02) {
    // Update the last valid target timestamp.
    if (distance != 0) {
      last_valid_target_ms = millis(); // Only update when a target is actually seen!
    } else {
      last_valid_target_ms = 0;
    }

    // change the interval used to check if it should beep again or not.
    uint16_t clamped_dist = constrain(distance, 35, 600);
    beep_interval_ms = map(clamped_dist, 35, 600, 40, 1000);
  }
}