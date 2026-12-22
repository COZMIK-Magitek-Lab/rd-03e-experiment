#include <Arduino.h>
#include <M5Cardputer.h>
#include <rd-03e.hpp>

void display_data(rd03e_reading);
void audio_alert();

// Define your custom RX and TX pins
#define RADAR_RX_PIN 2
#define RADAR_TX_PIN 1

void setup() {
  auto cfg = M5.config();
  M5Cardputer.begin(cfg);
  M5Cardputer.Speaker.setVolume(200);

  // USB Serial Monitor for debugging
  Serial.begin(115200);

  rd03e_init(RADAR_RX_PIN);
  Serial.write("Starting!");
}

uint16_t max_distance = 0;
unsigned long last_beep_ms = 0;
unsigned long last_valid_target_ms = 0;
uint16_t beep_interval_ms = 1000;

void loop() {
  // Check if bytes are waiting in the UART buffer
  if (rd03e_read_buffer()) {
    rd03e_reading sensor_data = rd03e_get_reading();
    display_data(sensor_data);
  }
  else {
    Serial.print("Meow, it did not work.");
  }
  
  audio_alert();
}

void display_data(rd03e_reading data) {
  if (data.distance > max_distance) {
    max_distance = data.distance;
  }

  
  if (data.status == 0x01 || data.status == 0x02) {
    // Update the last valid target timestamp.
    if (data.distance != 0) {
      last_valid_target_ms = millis(); // Only update when a target is actually seen!
    } else {
      last_valid_target_ms = 0;
    }
    
    // change the interval used to check if it should beep again or not.
    uint16_t clamped_dist = constrain(data.distance, 35, 600);
    beep_interval_ms = map(clamped_dist, 35, 600, 40, 1000);
    
    Serial.printf("Max distance: %u cm\n", max_distance);
    Serial.printf("Status: 0x%02X | Dist: %u cm\n", data.status, data.distance);
  }
}

void audio_alert() {
  // Only beep if a target was seen within the last 100 ms
  bool target_active = (millis() - last_valid_target_ms) <= 100;

  if (target_active && (millis() - last_beep_ms >= beep_interval_ms)) {
    M5Cardputer.Speaker.tone(1000, 40);
    last_beep_ms = millis();
  }
}