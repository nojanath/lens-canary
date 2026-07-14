// Lens Canary - passive BLE scanner for camera glasses.
// Target board: DFRobot Beetle ESP32-C3 (RISC-V).
//
// Detects smart glasses by matching the SIG company ID in the BLE
// manufacturer-specific data field. Modeled on the Nearby Glasses app:
// https://github.com/yjeanrenaud/yj_nearbyglasses

#include <Arduino.h>
#include <BLEDevice.h>
#include <BLEScan.h>
#include <BLEAdvertisedDevice.h>

// ---- Config ----
const int BUZZER_PIN     = 1;    // active buzzer signal
const int BUTTON_PIN     = 3;    // momentary button to GND
const int LED_PIN        = 10;   // onboard LED
const int RSSI_THRESHOLD = -75;  // dBm, matches Nearby Glasses default
const uint32_t ALERT_MS  = 1500; // buzz duration per hit
const uint32_t SCAN_SECS = 2;    // scan window per loop

// Bluetooth SIG company IDs watched by Nearby Glasses:
//   0x01AB Meta Platforms, 0x058E Meta Platforms Technologies,
//   0x0D53 Luxottica (Ray-Ban Meta), 0x03C2 Snap (Spectacles)
const uint16_t TARGET_IDS[] = { 0x01AB, 0x058E, 0x0D53, 0x03C2 };

#define DEBUG 0   // 1 = print every BLE device seen + heartbeat; set to 0 when done

bool muted = false;
volatile bool hit = false;
int hitRssi = 0;
uint16_t hitId = 0;
volatile int seenCount = 0;

bool isTarget(uint16_t id) {
  for (uint16_t t : TARGET_IDS) if (t == id) return true;
  return false;
}

class ScanCB : public BLEAdvertisedDeviceCallbacks {
  void onResult(BLEAdvertisedDevice dev) override {
    if (!dev.haveManufacturerData()) return;
    String md = dev.getManufacturerData();
    if (md.length() < 2) return;
    const uint8_t* b = (const uint8_t*)md.c_str();
    uint16_t companyId = b[0] | (b[1] << 8);  // company ID is little-endian
    seenCount++;
#if DEBUG
    Serial.printf("  seen companyID=0x%04X RSSI=%d dBm\n", companyId, dev.getRSSI());
#endif
    if (isTarget(companyId) && dev.getRSSI() >= RSSI_THRESHOLD) {
      hit = true;
      hitId = companyId;
      hitRssi = dev.getRSSI();
    }
  }
};

BLEScan* scan;

void setup() {
  Serial.begin(115200);
  delay(2000);                  // give USB serial time to come up
  Serial.println("\n=== Lens Canary booting ===");
  pinMode(BUZZER_PIN, OUTPUT); digitalWrite(BUZZER_PIN, LOW);
  pinMode(LED_PIN, OUTPUT);    digitalWrite(LED_PIN, LOW);
  pinMode(BUTTON_PIN, INPUT_PULLUP);

  BLEDevice::init("");
  scan = BLEDevice::getScan();
  scan->setAdvertisedDeviceCallbacks(new ScanCB(), true); // report duplicates
  scan->setActiveScan(true);
  scan->setInterval(100);
  scan->setWindow(99);
  Serial.println("Scanning for smart glasses...");
}

void alert() {
  digitalWrite(LED_PIN, HIGH);
  if (!muted) digitalWrite(BUZZER_PIN, HIGH);  // active buzzer: fixed tone
  delay(ALERT_MS);
  digitalWrite(BUZZER_PIN, LOW);
  digitalWrite(LED_PIN, LOW);
}

// --- Future: short tune on a PASSIVE buzzer / piezo (not the active one) ---
// Requires a passive buzzer on BUZZER_PIN. The active buzzer can only make one
// fixed pitch and will NOT play this. To use: wire a passive buzzer, then call
// playTune() from alert() in place of the digitalWrite above.
//
// #define NOTE_C5 523
// #define NOTE_E5 659
// #define NOTE_G5 784
// #define NOTE_C6 1047
//
// void playTune() {
//   int melody[]    = { NOTE_C5, NOTE_E5, NOTE_G5, NOTE_C6 };  // rising arpeggio
//   int durations[] = { 120,     120,     120,     260 };       // ms per note
//   for (int i = 0; i < 4; i++) {
//     tone(BUZZER_PIN, melody[i], durations[i]);
//     delay(durations[i] * 1.3);  // gap between notes
//   }
//   noTone(BUZZER_PIN);
// }

// --- Future: 0.96" SSD1306 OLED proximity gauge (weak -> strong) ---
// 4-wire I2C display. Default C3 I2C pins (GPIO8/9) are strapping pins we avoid,
// so remap SDA/SCL to free GPIOs via Wire.begin(). RSSI is jittery, so smooth it
// with an exponential moving average and map it to a relative bar gauge - this is
// a "getting warmer" indicator, NOT an absolute distance. To use: install U8g2,
// uncomment, call oledSetup() from setup(), and oledShowRssi(hit ? hitRssi : -100)
// at the end of loop().
//
// #include <Wire.h>
// #include <U8g2lib.h>
// const int OLED_SDA = 6;
// const int OLED_SCL = 7;
// U8G2_SSD1306_128X64_NONAME_F_HW_I2C oled(U8G2_R0, U8X8_PIN_NONE);
// float rssiEMA = -100;  // smoothed RSSI
//
// void oledSetup() {
//   Wire.begin(OLED_SDA, OLED_SCL);
//   oled.begin();
// }
//
// void oledShowRssi(int rssi) {
//   rssiEMA = 0.7 * rssiEMA + 0.3 * rssi;             // smooth the jitter
//   int bars = map((int)rssiEMA, -90, -30, 0, 10);    // -90 empty .. -30 full
//   bars = constrain(bars, 0, 10);
//   oled.clearBuffer();
//   oled.setFont(u8g2_font_6x12_tr);
//   oled.drawStr(0, 12, bars > 6 ? "STRONG" : bars > 3 ? "MEDIUM" : "WEAK");
//   for (int i = 0; i < bars; i++) oled.drawBox(i * 12, 30, 10, 24);
//   oled.sendBuffer();
// }

void loop() {
  if (digitalRead(BUTTON_PIN) == LOW) {       // mute toggle
    muted = !muted;
    Serial.printf("Muted: %d\n", muted);
    delay(300);                               // debounce
  }

  hit = false;
  seenCount = 0;
  scan->start(SCAN_SECS, false);              // blocking scan
  scan->clearResults();

#if DEBUG
  Serial.printf("[heartbeat] scan done, %d advert(s) with mfr data this pass\n", seenCount);
#endif

  if (hit) {
    Serial.printf("Smart glasses nearby! companyID=0x%04X RSSI=%d dBm\n", hitId, hitRssi);
    alert();
  }
}
