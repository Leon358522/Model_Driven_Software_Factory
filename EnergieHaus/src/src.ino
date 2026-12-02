#include <Arduino.h>
#include <Adafruit_NeoPixel.h>
#include <DHT.h>
#include <MFRC522DriverI2C.h>
#include <MFRC522v2.h>
#include <Wire.h>
#include <WiFi.h>
#include "WebDashboard.h"

#if __has_include(<EnergieHausWiFi.h>)
#include <EnergieHausWiFi.h>
#endif
#include <driver/gpio.h>
#include <hd44780.h>
#include <hd44780ioClass/hd44780_I2Cexp.h>

namespace {
constexpr int sdaPin = 21;
constexpr int sclPin = 22;
constexpr uint32_t busHz = 100000;
constexpr uint8_t lcdAddress = 0x27;  // {DF649D28-FEAC-44a8-BE4F-53DF20867067}
constexpr uint8_t rfidAddress = 0x28;  // {195F5082-FBE3-44b6-9C5A-98C43766A934}
constexpr uint8_t rgbPin = 26;  // {3932F9B2-1C77-4c04-B108-E1F8E00CFBA2}
constexpr uint8_t leftPin = 16;
constexpr uint8_t rightPin = 27;  // {3AD9E902-C774-421c-8971-AC92FDADAE67}
constexpr uint8_t buzzerPin = 25;  // Passive buzzer {ABD4EE25-1CE3-43d6-8A6B-0BADD85D6256}
constexpr uint8_t mq2Pin = 23;  // Digital output, {FB47D203-D565-4cc9-A5C8-6D61F4C4D6B4}
constexpr uint8_t steamPin = 34;  // {8E1E2718-DC85-4435-825B-5D224A7F1B25}
constexpr uint8_t xhtPin = 17;  // {7C4B27C2-468F-4b3d-9147-83F0296A8BF3}
constexpr uint8_t pirPin = 14;  // {22FBD138-3660-43d2-8360-867D78AD71E8}
constexpr uint8_t windowServoPin = 5;  // {72966322-3954-4ddf-BB71-A4092A66588A}
constexpr uint8_t columns = 16;
constexpr uint8_t chartSamples = 8;

template <typename T, size_t Capacity>
class History {
 public:
  void add(const T& value) {
    values_[next_] = value;
    next_ = (next_ + 1) % Capacity;
    if (size_ < Capacity) {
      ++size_;
    }
  }

  size_t size() const { return size_; }
  const T& at(size_t index) const { return values_[(next_ + Capacity - size_ + index) % Capacity]; }
  const T& latest() const { return at(size_ - 1); }

 private:
  T values_[Capacity] = {};
  size_t next_ = 0;
  size_t size_ = 0;
};

// LED Lauflicht Komponente {37F33EDD-6C98-4c1a-ABF2-1099A43DEE81}.
class LedChase {
 public:
  void begin() {
    pixels_.begin();
    show(true);
    phaseStartedAt_ = millis();
  }

  // While ringing, Klingel's LEDs port {04AA52E0-D43C-45a1-9427-8FCE254E5CE9}
  // (allocated to the same RGB_SK6812_X4 via {585C2016-6D56-4811-81B8-44269F2006C3})
  // lights all LEDs together {5A2B09F9-61A1-4c71-B6A8-1FD4DFE8AAF4}; the chase resumes afterwards.
  void update(uint32_t now, bool ringing) {
    if (ringing) {
      if (!ringing_) {
        pixels_.fill(0x202020);
        pixels_.show();
        ringing_ = true;
      }
      return;
    }
    if (ringing_) {
      ringing_ = false;
      show(true);
      phaseStartedAt_ = now;
      return;
    }
    // {175DFE6A-3DAC-49bb-9B32-D899220C8522}, {691C0A29-2193-4279-B423-F4E5F45EC2A1}
    if (now - phaseStartedAt_ < (lit_ ? 1000U : 500U)) {
      return;
    }
    if (!lit_) {
      pixel_ = (pixel_ + 1) % pixelCount;
    }
    show(!lit_);
    phaseStartedAt_ = now;
  }

 private:
  void show(bool lit) {
    // Four alternating colors {B5437490-AA0E-49ae-BCB1-4077A0EDE57F}.
    constexpr uint32_t colors[] = {0x200000, 0x002000, 0x000020, 0x201000};
    pixels_.clear();
    if (lit) {
      pixels_.setPixelColor(pixel_, colors[pixel_]);
    }
    pixels_.show();
    lit_ = lit;
  }

  static constexpr uint8_t pixelCount = 4;
  Adafruit_NeoPixel pixels_{pixelCount, rgbPin, NEO_GRB + NEO_KHZ800};
  uint32_t phaseStartedAt_ = 0;
  uint8_t pixel_ = 0;
  bool lit_ = false;
  bool ringing_ = false;
};

class Button {
 public:
  explicit Button(uint8_t pin) : pin_(pin) {}

  void begin() {
    pinMode(pin_, INPUT_PULLUP);
    stable_ = lastSample_ = digitalRead(pin_);
    changedAt_ = millis();
  }

  // Returns true when the debounced state changes.
  bool update(uint32_t now) {
    const int sample = digitalRead(pin_);
    if (sample != lastSample_) {
      lastSample_ = sample;
      changedAt_ = now;
    }
    if (sample == stable_ || now - changedAt_ < 25) {
      return false;
    }
    stable_ = sample;
    return true;
  }

  bool held() const { return stable_ == LOW; }

 private:
  const uint8_t pin_;
  int lastSample_ = HIGH;
  int stable_ = HIGH;
  uint32_t changedAt_ = 0;
};

enum class Navigation : uint8_t { None, Left, Right };

// Button Module shared by Tasten_in {F8837599-CF85-4b2a-924D-412E145C9BE9}
// and Eingabeknöpfe {5237B716-0B35-47f4-B5FB-25328FDFB809}.
// A single button navigates on release. A press during which both buttons
// were held rings the bell and does not navigate.
class ButtonModule {
 public:
  void begin() {
    left_.begin();
    right_.begin();
  }

  Navigation update(uint32_t now) {
    const bool leftChanged = left_.update(now);
    const bool rightChanged = right_.update(now);
    if (bothHeld()) {
      chord_ = true;
    }
    Navigation navigation = Navigation::None;
    if (!chord_) {
      if (leftChanged && !left_.held()) {
        navigation = Navigation::Left;
      } else if (rightChanged && !right_.held()) {
        navigation = Navigation::Right;
      }
    }
    if (!left_.held() && !right_.held()) {
      chord_ = false;
    }
    return navigation;
  }

  bool bothHeld() const { return left_.held() && right_.held(); }

 private:
  Button left_{leftPin};
  Button right_{rightPin};
  bool chord_ = false;
};

// Klingel {743CC578-25AA-4562-A036-4CF950AD29F5} implements the Klingeln activity
// {5D681C07-30F0-4504-9174-6D24618A9FDE} for requirement {76FC1515-9CEA-499c-8831-4443E5FC4DAE}:
// while both buttons are held {7AEBA102-5D41-457b-9A95-36CCD5180C57} the buzzer sounds
// {08F80DC9-9F4C-4c8c-ACB7-77EF998E68EB}; releasing either button stops it
// {ACB80E89-CB88-4d03-B04C-D31D51FEC00B}.
class Doorbell {
 public:
  void begin() { silence(); }

  // Buzzer port {BAA6E7AB-B7A9-4383-A128-B04E497E035B} -> passive buzzer
  // {C35F4CF5-5E78-42e1-AA4B-289816AF3C69}. Returns whether the bell rings.
  bool update(bool bothHeld) {
    if (bothHeld == ringing_) {
      return ringing_;
    }
    if (!bothHeld) {
      silence();
      Serial.println("Klingel: aus");
    } else if ((attached_ = ledcAttach(buzzerPin, toneHz, resolution)) &&
               ledcWriteTone(buzzerPin, toneHz) != 0) {
      ringing_ = true;
      Serial.printf("Klingel: an GPIO=%u Hz=%u\n", static_cast<unsigned>(buzzerPin),
                    static_cast<unsigned>(ledcReadFreq(buzzerPin)));
    } else {
      Serial.println("Klingel: buzzer PWM failed");
      silence();
      ringing_ = true;  // Keep the LEDs lit for the held chord.
    }
    return ringing_;
  }

 private:
  // "Ton mit 400 Hz" on Buzzer gibt Ton aus {08F80DC9-9F4C-4c8c-ACB7-77EF998E68EB}.
  static constexpr uint32_t toneHz = 400;
  static constexpr uint8_t resolution = 10;

  void silence() {
    if (attached_) {
      ledcDetach(buzzerPin);
      attached_ = false;
    }
    pinMode(buzzerPin, OUTPUT);
    digitalWrite(buzzerPin, LOW);
    ringing_ = false;
  }

  bool ringing_ = false;
  bool attached_ = false;
};

enum class Page : uint8_t { Home, Gas, Steam, Temperature, Humidity, Pir, Rfid, Ip };
using Measurements = History<float, chartSamples>;
using BinaryEvents = History<uint8_t, 5>;

struct Uid {
  char hex[21] = {};
};

struct DisplayRows {
  char first[columns];
  char second[columns];

  DisplayRows() {
    memset(first, ' ', columns);
    memset(second, ' ', columns);
  }

  static void text(char (&row)[columns], const char* value) {
    memcpy(row, value, strnlen(value, columns));
  }
};

// Sensor Werte lesen und darstellen {3E9A9D66-B099-4ae4-9F8F-BE0EAE521DDE}.
class SensorReadings {
 public:
  uint8_t begin(bool busReady) {
    pinMode(mq2Pin, INPUT);
    pinMode(pirPin, INPUT);
    analogReadResolution(12);
    climate_.begin();
    if (!busReady) {
      return 0;
    }
    Wire.beginTransmission(rfidAddress);
    if (Wire.endTransmission() != 0) {
      return 0;
    }
    const uint8_t version = rfidDriver_.PCD_ReadRegister(MFRC522::PCD_Register::VersionReg);
    rfidReady_ = version != 0 && version != 0xFF;
    if (rfidReady_) {
      rfid_.PCD_Init();
    }
    return version;
  }

  void start(uint32_t now) {
    gas_ = {};
    steam_ = {};
    temperature_ = {};
    humidity_ = {};
    motion_ = {};
    lastSteamAt_ = now - steamIntervalMs;
  }

  void sample(uint32_t now) {
    recordState(gas_, digitalRead(mq2Pin));
    recordState(motion_, digitalRead(pirPin));

    if (now - lastSteamAt_ >= steamIntervalMs) {
      lastSteamAt_ = now;
      steam_.add(analogRead(steamPin) * (100.0f / 4095.0f));
    }
    if (!temperature_.size() || now - lastClimateHistoryAt_ >= climateIntervalMs) {
      lastClimateHistoryAt_ = now;
      sampleClimate(now);
      temperature_.add(cachedTemperature_);
      humidity_.add(cachedHumidity_);
    }
  }

  SensorSnapshot snapshot(uint32_t now) {
    sampleClimate(now);
    return {digitalRead(mq2Pin), analogRead(steamPin) * (100.0f / 4095.0f),
            cachedTemperature_, cachedHumidity_, digitalRead(pirPin),
            tags_.size() ? tags_.latest().hex : nullptr};
  }

  bool pollRfid(uint32_t now, Uid& uid) {
    if (!rfidReady_ || now - lastRfidAt_ < rfidIntervalMs) {
      return false;
    }
    lastRfidAt_ = now;
    if (!rfid_.PICC_IsNewCardPresent() || !rfid_.PICC_ReadCardSerial()) {
      return false;
    }
    rfid_.PICC_HaltA();

    if (rfid_.uid.size == 0 || rfid_.uid.size > (sizeof(uid.hex) - 1) / 2) {
      return false;
    }
    constexpr char hexDigits[] = "0123456789ABCDEF";
    for (uint8_t i = 0; i < rfid_.uid.size; ++i) {
      const uint8_t value = rfid_.uid.uidByte[i];
      uid.hex[2 * i] = hexDigits[value >> 4];
      uid.hex[2 * i + 1] = hexDigits[value & 0x0F];
    }
    uid.hex[2 * rfid_.uid.size] = '\0';
    tags_.add(uid);
    return true;
  }

  // Werte darstellen {9593559A-2494-43e4-A464-B291AAD3AEFF}.
  void render(Page page, DisplayRows& rows, uint32_t elapsedOnPage) const {
    switch (page) {
      case Page::Gas: renderBinary(rows, "MQ2 Gas", gas_); break;
      case Page::Steam: renderContinuous(rows, "Regensensor", "%", steam_, 0, 100); break;
      case Page::Temperature:
        renderContinuous(rows, "Temperatur", "C", temperature_, 0, 50);
        break;
      case Page::Humidity: renderContinuous(rows, "Luftfeuchte", "%", humidity_, 0, 100); break;
      case Page::Pir: renderBinary(rows, "PIR Bewegung", motion_); break;
      case Page::Rfid: renderRfid(rows, elapsedOnPage); break;
      case Page::Home:
      case Page::Ip: break;
    }
  }

 private:
  static constexpr uint32_t steamIntervalMs = 50;
  static constexpr uint32_t climateIntervalMs = 2000;
  static constexpr uint32_t rfidIntervalMs = 100;
  static constexpr size_t tagCapacity = 4;

  void sampleClimate(uint32_t now) {
    if (climateSampled_ && now - lastClimateAt_ < climateIntervalMs) {
      return;
    }
    lastClimateAt_ = now;
    climateSampled_ = true;
    const float temperature = climate_.readTemperature();
    const float humidity = climate_.readHumidity();
    if (!isnan(temperature)) {
      cachedTemperature_ = temperature;
    }
    if (!isnan(humidity)) {
      cachedHumidity_ = humidity;
    }
  }

  static void recordState(BinaryEvents& events, uint8_t value) {
    if (!events.size() || events.latest() != value) {
      events.add(value);
    }
  }

  static void renderBinary(DisplayRows& rows, const char* title, const BinaryEvents& events) {
    DisplayRows::text(rows.first, title);
    for (size_t i = 0; i < events.size(); ++i) {
      rows.second[3 * i] = '0';
      rows.second[3 * i + 1] = events.at(i) ? '1' : '0';
    }
  }

  static void renderContinuous(DisplayRows& rows, const char* title, const char* unit,
                               const Measurements& values, float low, float high) {
    DisplayRows::text(rows.first, title);
    const float current = values.size() ? values.latest() : NAN;
    if (isnan(current)) {
      DisplayRows::text(rows.second, "--");
    } else {
      char value[9];
      snprintf(value, sizeof(value), "%.1f%s", current, unit);
      DisplayRows::text(rows.second, value);
      if (values.size() > 1) {
        const float previous = values.at(values.size() - 2);
        if (!isnan(previous)) {
          rows.first[columns - 1] = current > previous ? 5 : (current < previous ? 6 : 7);
        }
      }
    }

    for (size_t i = 0; i < values.size(); ++i) {
      const float value = values.at(i);
      if (!isnan(value)) {
        const float normalized = constrain((value - low) / (high - low), 0.0f, 1.0f);
        rows.second[columns - values.size() + i] = static_cast<char>(lroundf(normalized * 4));
      }
    }
  }

  void renderRfid(DisplayRows& rows, uint32_t elapsedOnPage) const {
    DisplayRows::text(rows.first, "RFID UID (HEX)");
    if (!tags_.size()) {
      DisplayRows::text(rows.second, "--");
      return;
    }

    char history[tagCapacity * sizeof(Uid::hex)] = {};
    size_t length = 0;
    for (size_t i = 0; i < tags_.size(); ++i) {
      if (i > 0) {
        history[length++] = ' ';
      }
      const char* uid = tags_.at(i).hex;
      const size_t uidLength = strlen(uid);
      memcpy(history + length, uid, uidLength);
      length += uidLength;
    }
    const size_t offset = length > columns ? (elapsedOnPage / 600) % (length - columns + 1) : 0;
    DisplayRows::text(rows.second, history + offset);
  }

  DHT climate_{xhtPin, DHT11};
  MFRC522DriverI2C rfidDriver_{rfidAddress, Wire};
  MFRC522 rfid_{rfidDriver_};
  BinaryEvents gas_;
  Measurements steam_;
  Measurements temperature_;
  Measurements humidity_;
  BinaryEvents motion_;
  History<Uid, tagCapacity> tags_;
  uint32_t lastSteamAt_ = 0;
  uint32_t lastClimateAt_ = 0;
  uint32_t lastClimateHistoryAt_ = 0;
  uint32_t lastRfidAt_ = 0;
  float cachedTemperature_ = NAN;
  float cachedHumidity_ = NAN;
  bool climateSampled_ = false;
  bool rfidReady_ = false;
};

// Fensterstuereung {D1E9160E-80E3-452d-AA93-D50061CD2E09}
// implements Öffne Fenster {611EF588-3259-4ba9-AA74-A083E1A6971E}.
class WindowControl {
 public:
  // ID Lesen {7A0834AD-9F55-4091-B256-AFBC34486540} receives the decoded RFID UID.
  void onTag(const Uid& uid, uint32_t now) {
    // Exact four-byte UID from the modeled RFID action {B1D45D3B-1AA4-40c2-8C68-5E96F195D44D}.
    if (phase_ != Phase::Idle || strcmp(uid.hex, "24973D3F") != 0) {
      return;
    }
    if (!ledcAttach(windowServoPin, pwmHz, resolution)) {
      Serial.println("Window: PWM attach failed");
      return;
    }
    if (!setPosition(openPulseUs)) {
      Serial.println("Window: opening PWM write failed");
      releaseServo();
      return;
    }
    phase_ = Phase::Open;
    phaseStartedAt_ = now;
    const unsigned int measuredUs = measureServoPulse();
    Serial.printf("Window: open GPIO=%u Hz=%u pulse_requested_us=%u pulse_measured_us=%u\n",
                  static_cast<unsigned>(windowServoPin), static_cast<unsigned>(ledcReadFreq(windowServoPin)),
                  static_cast<unsigned>(openPulseUs), measuredUs);
  }

  void update(uint32_t now) {
    // Hold open for 3 s {43E0374E-1273-43e8-AF8E-31F7AFF22D7A}.
    if (phase_ == Phase::Open && now - phaseStartedAt_ >= 3000) {
      if (setPosition(closedPulseUs)) {
        phase_ = Phase::Closing;
        phaseStartedAt_ = now;
        Serial.println("Window: close");
      } else {
        Serial.println("Window: closing PWM write failed");
        releaseServo();
      }
    } else if (phase_ == Phase::Closing && now - phaseStartedAt_ >= closeTravelMs) {
      releaseServo();
    }
  }

 private:
  enum class Phase { Idle, Open, Closing };
  static constexpr uint32_t pwmHz = 50;
  static constexpr uint8_t resolution = 16;
  // KS5009 uses 1000–2000 us over 0–180°. Limit the first test to 15°.
  static constexpr uint32_t closedPulseUs = 1000;
  static constexpr uint32_t openPulseUs = 1083;
  static constexpr uint32_t closeTravelMs = 500;

  // Fensteraktor {112E16B5-753F-4723-AA3E-58E19E4C2FA1} drives the window servo.
  static bool setPosition(uint32_t pulseUs) {
    constexpr uint32_t periodUs = 1000000 / pwmHz;
    constexpr uint32_t countsPerPeriod = 1UL << resolution;
    return ledcWrite(windowServoPin, (pulseUs * countsPerPeriod + periodUs / 2) / periodUs);
  }

  // Read the actual GPIO level with its PWM output still connected.
  static unsigned int measureServoPulse() {
    const auto pin = static_cast<gpio_num_t>(windowServoPin);
    if (gpio_input_enable(pin) != ESP_OK) {
      return 0;
    }
    const uint32_t startedAt = micros();
    if (!waitForLevel(pin, 0, startedAt) || !waitForLevel(pin, 1, startedAt)) {
      return 0;
    }
    const uint32_t risingAt = micros();
    return waitForLevel(pin, 0, startedAt) ? micros() - risingAt : 0;
  }

  static bool waitForLevel(gpio_num_t pin, int level, uint32_t startedAt) {
    while (gpio_get_level(pin) != level) {
      if (micros() - startedAt >= 25000) {
        return false;
      }
    }
    return true;
  }

  void releaseServo() {
    ledcDetach(windowServoPin);
    pinMode(windowServoPin, OUTPUT);
    digitalWrite(windowServoPin, LOW);
    phase_ = Phase::Idle;
  }

  Phase phase_ = Phase::Idle;
  uint32_t phaseStartedAt_ = 0;
};

// Das Menu Steuern {9BEFD1E7-75D3-4ebc-B81F-A8D36F22A0E3}.
class Menu {
 public:
  int begin(bool busReady) {
    const int status = busReady ? lcd_.begin(columns, 2) : -1;
    ready_ = status == 0;
    if (ready_) {
      lcd_.backlight();
      createGlyphs();
      draw(millis());
    }
    return status;
  }

  void update(uint32_t now, Navigation navigation) {
    if (navigation != Navigation::None) {
      const Page previous = page_;
      // Menustruktur wraps between Startbildschirm and the last menu page
      // in both directions {4C095905-094B-4729-B046-B917ADE49D4F},
      // {7922C4FD-FF8B-4e72-BD46-3C0FCEA85CC3}.
      constexpr int pageCount = static_cast<int>(Page::Ip) + 1;
      const int step = navigation == Navigation::Left ? -1 : 1;
      const int next = static_cast<int>(previous) + step;
      page_ = static_cast<Page>((next + pageCount) % pageCount);
      pageChangedAt_ = now;
      if (previous == Page::Home) {
        sensors_.start(now);
      }
    }
    if (page_ != Page::Home) {
      sensors_.sample(now);
    }
    draw(now);
  }

  explicit Menu(SensorReadings& sensors) : sensors_(sensors) {}

 private:
  void createGlyphs() {
    // Five bar heights followed by up, down, and unchanged.
    for (uint8_t i = 0; i < 5; ++i) {
      constexpr uint8_t heights[] = {1, 2, 4, 6, 8};
      uint8_t bar[8] = {};
      memset(bar + 8 - heights[i], 0x1F, heights[i]);
      lcd_.createChar(i, bar);
    }
    uint8_t up[] = {0x04, 0x0E, 0x15, 0x04, 0x04, 0x04, 0, 0};
    uint8_t down[] = {0x04, 0x04, 0x04, 0x15, 0x0E, 0x04, 0, 0};
    uint8_t same[] = {0, 0x04, 0x02, 0x1F, 0x02, 0x04, 0, 0};
    lcd_.createChar(5, up);
    lcd_.createChar(6, down);
    lcd_.createChar(7, same);
  }

  void draw(uint32_t now) {
    if (!ready_) {
      return;
    }
    DisplayRows rows;
    if (page_ == Page::Home) {
      // {CA7458F1-DD77-495e-8C12-68D336D47AA2}
      DisplayRows::text(rows.first, "EnergieHaus");
    } else if (page_ == Page::Ip) {
      // Weitere Menupunkte -> IP Adresse melden {9CE69D22-A8F4-4dc9-84CD-42994039FB3F}.
      DisplayRows::text(rows.first, "WLAN IP-Adresse");
      const IPAddress ip = WiFi.localIP();
      if (WiFi.status() == WL_CONNECTED) {
        char address[16];
        snprintf(address, sizeof(address), "%u.%u.%u.%u", unsigned(ip[0]), unsigned(ip[1]),
                 unsigned(ip[2]), unsigned(ip[3]));
        DisplayRows::text(rows.second, address);
      } else {
        DisplayRows::text(rows.second, "Keine Verbindung");
      }
    } else {
      sensors_.render(page_, rows, now - pageChangedAt_);
    }
    writeRow(0, rows.first, previous_.first);
    writeRow(1, rows.second, previous_.second);
  }

  void writeRow(uint8_t row, const char (&value)[columns], char (&previous)[columns]) {
    if (memcmp(value, previous, columns) == 0) {
      return;
    }
    lcd_.setCursor(0, row);
    for (const auto cell : value) {
      if (lcd_.write(static_cast<uint8_t>(cell)) != 1) {
        return;
      }
    }
    memcpy(previous, value, columns);
  }

  SensorReadings& sensors_;
  hd44780_I2Cexp lcd_{lcdAddress};
  DisplayRows previous_;
  Page page_ = Page::Home;
  uint32_t pageChangedAt_ = 0;
  bool ready_ = false;
};

LedChase ledChase;
ButtonModule buttons;
Doorbell doorbell;
SensorReadings sensors;
Menu menu(sensors);
WindowControl window;
WebDashboard dashboard;
}  // namespace

void setup() {
  Serial.begin(115200);
  ledChase.begin();
  buttons.begin();
  doorbell.begin();
  const bool busReady = Wire.begin(sdaPin, sclPin, busHz);
  Wire.setTimeOut(30);
  const uint8_t rfidVersion = sensors.begin(busReady);
  const int lcdStatus = menu.begin(busReady);
#if __has_include(<EnergieHausWiFi.h>)
  WiFi.mode(WIFI_STA);
  WiFi.setAutoReconnect(true);
  WiFi.onEvent([](arduino_event_id_t) {
    Serial.print("Dashboard: http://");
    Serial.println(WiFi.localIP());
  }, ARDUINO_EVENT_WIFI_STA_GOT_IP);
  WiFi.begin(energieHausWifiSsid, energieHausWifiPassword);
#endif
  dashboard.begin();
  Serial.printf("EnergieHaus ready I2C=%s LCD=%d RFID=0x%02X\n",
                busReady ? "OK" : "error", lcdStatus, static_cast<unsigned>(rfidVersion));
}

void loop() {
  const uint32_t now = millis();
  const Navigation navigation = buttons.update(now);
  ledChase.update(now, doorbell.update(buttons.bothHeld()));
  window.update(now);
  Uid uid;
  if (sensors.pollRfid(now, uid)) {
    window.onTag(uid, millis());
  }
  menu.update(now, navigation);
  if (dashboard.sampleDue(now)) {
    dashboard.record(sensors.snapshot(now));
  }
  delay(1);
}
