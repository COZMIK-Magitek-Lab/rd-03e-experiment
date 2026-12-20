// I wanted to see Gemini generate some code to make a gui for me.
// This should basically be the code originally in my main branch but with GUI stuff Gemini added and strewn about now.

#include <Arduino.h>
#include <M5Cardputer.h>

void display_data();
void draw_gui(bool target_active);

#define RADAR_RX_PIN 2
#define RADAR_TX_PIN 1

// Off-screen sprite canvas for zero-flicker 240x135 rendering
M5Canvas canvas(&M5Cardputer.Display);

// UART frame parser state
uint8_t frame_buffer[3];
bool reading_data = false;
uint8_t buffer_index = 0;
uint8_t prev_byte = 0x00;

// Telemetry & history state
uint8_t current_status = 0x00;
uint16_t current_distance = 0;
uint16_t max_distance = 0;

// Rolling distance history buffer (116 data points = 1 pixel per sample across graph)
const int HISTORY_LEN = 116;
uint16_t dist_history[HISTORY_LEN] = {0};

// Audio & control state
unsigned long last_beep_ms = 0;
unsigned long last_valid_target_ms = 0;
uint16_t beep_interval_ms = 1000;
bool is_muted = false;

void setup() {
  auto cfg = M5.config();
  M5Cardputer.begin(cfg);
  M5Cardputer.Display.setRotation(0);
  M5Cardputer.Speaker.setVolume(200);

  // Create 240x135 sprite buffer in RAM
  canvas.createSprite(M5Cardputer.Display.width(), M5Cardputer.Display.height());

  Serial.begin(115200);
  Serial1.begin(256000, SERIAL_8N1, RADAR_RX_PIN, RADAR_TX_PIN);
  Serial.println("Starting!");
}

void loop() {
  M5Cardputer.update();

  // Keyboard shortcuts: 'm' to mute/unmute, 'r' to reset max distance & graph
  if (M5Cardputer.Keyboard.isChange()) {
    if (M5Cardputer.Keyboard.isKeyPressed('m')) {
      is_muted = !is_muted;
    }
    if (M5Cardputer.Keyboard.isKeyPressed('r')) {
      max_distance = 0;
      for (int i = 0; i < HISTORY_LEN; i++) {
        dist_history[i] = 0;
      }
    }
  }

  // Read incoming UART bytes
  while (Serial1.available() > 0) {
    uint8_t incomingByte = Serial1.read();
    if (incomingByte == 0xAA && prev_byte == 0xAA) {
      reading_data = true;
      buffer_index = 0;
    } else if (incomingByte == 0x55 && buffer_index >= 3) {
      reading_data = false;
      if (prev_byte == 0x55) {
        buffer_index = 0;
        display_data();
      }
    } else if (reading_data && buffer_index < 3) {
      frame_buffer[buffer_index] = incomingByte;
      buffer_index++;
    }

    prev_byte = incomingByte;
  }

  // Guard against first 100ms after boot and check if target was seen within 100ms
  bool target_active = (last_valid_target_ms > 0) && ((millis() - last_valid_target_ms) <= 100);

  if (target_active && !is_muted && (millis() - last_beep_ms >= beep_interval_ms)) {
    M5Cardputer.Speaker.tone(1000, 40);
    last_beep_ms = millis();
  }

  // Refresh GUI at ~30 FPS (every 33 ms)
  static unsigned long last_ui_ms = 0;
  if (millis() - last_ui_ms >= 33) {
    draw_gui(target_active);
    last_ui_ms = millis();
  }
}

void display_data() {
  uint8_t status = frame_buffer[0];
  uint16_t distance = frame_buffer[1] | (frame_buffer[2] << 8);

  current_status = status;
  current_distance = distance;

  if (distance > max_distance) {
    max_distance = distance;
  }

  // Shift rolling history buffer left by 1 and push newest reading
  for (int i = 0; i < HISTORY_LEN - 1; i++) {
    dist_history[i] = dist_history[i + 1];
  }
  dist_history[HISTORY_LEN - 1] = (status == 0x01 || status == 0x02) ? distance : 0;

  if (status == 0x01 || status == 0x02) {
    if (distance != 0) {
      last_valid_target_ms = millis();
    } else {
      last_valid_target_ms = 0;
    }

    uint16_t clamped_dist = constrain(distance, 35, 600);
    beep_interval_ms = map(clamped_dist, 35, 600, 40, 1000);
  }
}

void draw_gui(bool target_active) {
  canvas.fillSprite(TFT_BLACK);

  // ================= TOP HEADER BAR (y: 0..18) =================
  canvas.setTextSize(1);
  canvas.setTextColor(TFT_LIGHTGREY);
  canvas.setCursor(6, 5);
  canvas.print("RD-03E RADAR");

  // Battery percentage & icon in top-right
  int bat_pct = constrain(M5Cardputer.Power.getBatteryLevel(), 0, 100);
  uint16_t bat_color = (bat_pct > 25) ? TFT_GREEN : TFT_RED;

  canvas.setTextColor(bat_color);
  canvas.setCursor(182, 5);
  canvas.printf("%3d%%", bat_pct);

  // Mini battery outline
  canvas.drawRect(210, 4, 22, 10, TFT_LIGHTGREY);
  canvas.fillRect(232, 6, 2, 6, TFT_LIGHTGREY);
  int fill_w = map(bat_pct, 0, 100, 0, 18);
  if (fill_w > 0) {
    canvas.fillRect(212, 6, fill_w, 6, bat_color);
  }

  canvas.drawFastHLine(0, 18, 240, 0x2104);

  // ================= LEFT PANEL: ROLLING HISTORY GRAPH =================
  const int gx = 6;
  const int gy = 26;
  const int gw = 116; // Matches HISTORY_LEN
  const int gh = 86;

  // Graph border & horizontal grid lines (2m and 4m marks)
  canvas.drawRect(gx, gy, gw, gh, 0x4208);
  int y_4m = gy + (gh / 3);
  int y_2m = gy + (2 * gh / 3);
  for (int x = gx + 2; x < gx + gw - 2; x += 4) {
    canvas.drawPixel(x, y_4m, 0x2945);
    canvas.drawPixel(x, y_2m, 0x2945);
  }

  // Subtle range labels inside graph
  canvas.setTextColor(0x6B4D);
  canvas.setCursor(gx + 3, gy + 2);
  canvas.print("6m");
  canvas.setCursor(gx + 3, y_4m + 2);
  canvas.print("4m");
  canvas.setCursor(gx + 3, y_2m + 2);
  canvas.print("2m");

  // Plot rolling distance line (up to 600 cm)
  for (int i = 1; i < HISTORY_LEN; i++) {
    uint16_t d1 = dist_history[i - 1];
    uint16_t d2 = dist_history[i];
    if (d1 > 0 && d2 > 0) {
      int y1 = gy + gh - 2 - map(constrain(d1, 0, 600), 0, 600, 0, gh - 4);
      int y2 = gy + gh - 2 - map(constrain(d2, 0, 600), 0, 600, 0, gh - 4);
      canvas.drawLine(gx + i - 1, y1, gx + i, y2, TFT_CYAN);
    }
  }

  // Highlight latest point with a pulse ring when beeping
  uint16_t latest_d = dist_history[HISTORY_LEN - 1];
  if (target_active && latest_d > 0) {
    int dot_x = gx + HISTORY_LEN - 2;
    int dot_y = gy + gh - 2 - map(constrain(latest_d, 0, 600), 0, 600, 0, gh - 4);
    if (millis() - last_beep_ms < 60) {
      canvas.drawCircle(dot_x, dot_y, 5, TFT_WHITE);
    }
    canvas.fillCircle(dot_x, dot_y, 3, TFT_GREEN);
  }

  // ================= RIGHT PANEL: TELEMETRY =================
  const int rx = 130;

  // Status pill
  const char* status_str = "CLEAR";
  uint16_t status_color = TFT_DARKGREY;
  if (target_active && current_status == 0x01) {
    status_str = "MOVING";
    status_color = TFT_GREEN;
  } else if (target_active && current_status == 0x02) {
    status_str = "STATIC";
    status_color = TFT_YELLOW;
  }

  canvas.fillRoundRect(rx, 26, 104, 18, 4, status_color);
  canvas.setTextColor(TFT_BLACK);
  canvas.setTextSize(2);
  canvas.setCursor(rx + 14, 28);
  canvas.print(status_str);

  // Live Distance
  canvas.setCursor(rx, 52);
  if (target_active && current_distance > 0) {
    canvas.setTextColor(TFT_WHITE);
    canvas.setTextSize(3);
    canvas.printf("%u", current_distance);
    canvas.setTextSize(1);
    canvas.setTextColor(TFT_LIGHTGREY);
    canvas.print("cm");
  } else {
    canvas.setTextColor(TFT_DARKGREY);
    canvas.setTextSize(3);
    canvas.print("---");
  }

  // Max Distance Tracker
  canvas.setTextSize(1);
  canvas.setTextColor(TFT_ORANGE);
  canvas.setCursor(rx, 84);
  canvas.printf("MAX: %u cm", max_distance);

  // Beeper Interval / Mute Status
  canvas.setCursor(rx, 99);
  if (is_muted) {
    canvas.setTextColor(TFT_RED);
    canvas.print("AUDIO: MUTED");
  } else {
    canvas.setTextColor(TFT_CYAN);
    canvas.printf("BEEP: %u ms", beep_interval_ms);
  }

  // ================= BOTTOM KEYBIND BAR (y: 118..135) =================
  canvas.drawFastHLine(0, 118, 240, 0x2104);
  canvas.setTextSize(1);
  canvas.setTextColor(TFT_LIGHTGREY);
  canvas.setCursor(6, 123);
  canvas.print("[M] Mute Toggle   [R] Reset Max/Graph");

  // Push complete sprite to display at once
  canvas.pushSprite(0, 0);
}
