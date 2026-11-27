#include <Arduino.h>
#include <Adafruit_SSD1306.h>
#include <Wire.h>

// Keep SRAM available for the OLED framebuffer on the ATmega328P.
#define RAW_BUFFER_LENGTH 100
#define EXCLUDE_EXOTIC_PROTOCOLS
#define EXCLUDE_UNIVERSAL_PROTOCOLS
// The AVR tone() implementation uses Timer2. Receive IR on Timer1.
#define IR_USE_AVR_TIMER1
#include <IRremote.hpp>

namespace {
// Ausgabe LEDs {F9EB6645-99E9-4f3c-A228-828402C0CFCD}.
constexpr uint8_t ledPins[] = {
  12,  // Red {256B3830-0D50-4849-827C-DC47D154471F}
  11,  // Yellow {C9EEDB73-1D99-4281-A8C7-6D86B6651180}
  10,  // Green {DDAD8E84-498E-4ce9-A5EE-7DD746C77C03}
};
constexpr uint8_t ledCount = sizeof(ledPins) / sizeof(ledPins[0]);

// Sensor display button allocation {FB06EB89-7AE8-43a4-928D-C3CD80F6B925} resolves to D9.
constexpr uint8_t buttonPin = 9;
// Piepser allocation {6FDC0679-BBF0-4730-B1C2-7F23758E8729}.
// Physical connector D7 to Speaker_in {E2C16B2A-FD85-429a-B0B9-A776F5674F92}.
constexpr uint8_t speakerPin = 7;

// Knopf {5FB7B635-FFE1-4e30-8D6B-83DAF2CB91A0}: D9 is HIGH when pressed, with an external pull-down.
constexpr unsigned long debounceMs = 25;

// Requirements {175DFE6A-3DAC-49bb-9B32-D899220C8522}
// and {691C0A29-2193-4279-B423-F4E5F45EC2A1}.
constexpr unsigned long ledOnMs = 1000;
constexpr unsigned long ledOffMs = 500;

// Interagieren {B6EA93CC-C7AB-44f7-A2CB-0B9CA74CA46F}.
// OLED {C3E757C5-DCD8-4260-B0C8-889261523346} and MPU6050
// {B1FE8180-2ABB-4807-9684-FCB9D41D06F4} share SDA=A4 and SCL=A5.
constexpr uint8_t oledAddress = 0x3C;
constexpr uint8_t mpuAddress = 0x68;
constexpr uint8_t humidityPin = A3;
constexpr uint8_t potentiometerPin = A6;
constexpr uint8_t lightSensorPin = A7;
constexpr uint8_t pirPin = 8;
// IR_value {FB74B9DA-4573-4823-8670-B7A9A6BEBF33}, allocated by
// {D3AE155B-0F3D-4a49-9FA5-29DEDE9EC622} and wired to D2.
constexpr uint8_t irPin = 2;
// LED chase control {B5D8D36D-4B43-4e60-B64F-02B2F13235F0} uses
// the X code from the remote {2319DB7C-A786-489a-9F6E-E0A1B3F5CB43}.
constexpr uint32_t remoteXCode = 0xBF40FF00UL;
// Menusteuerung remote events Right {4F419CF3-DC9A-4557-8F4E-12FE7B16F6F4}
// and Left {924C3ACD-5B3A-4cc6-8C4A-A2002A588D94}.
constexpr uint32_t remoteRightCode = 0xBC43FF00UL;
constexpr uint32_t remoteLeftCode = 0xBB44FF00UL;
constexpr uint8_t triggerPin = 6;
constexpr uint8_t echoPin = 5;
constexpr unsigned long fastSensorIntervalMs = 50;
constexpr unsigned long humidityIntervalMs = 2100;
constexpr unsigned long distanceIntervalMs = 100;
constexpr unsigned long humidityEdgeTimeoutUs = 120;
constexpr int unavailable = INT16_MIN;

constexpr unsigned long echoTimeoutUs = 25000;

// MPU6050 register map: identify the device, wake it, and select ±2 g.
constexpr uint8_t mpuWhoAmI = 0x75;
constexpr uint8_t mpuPowerManagement = 0x6B;
constexpr uint8_t mpuAccelerometerConfig = 0x1C;
constexpr uint8_t mpuAccelerationStart = 0x3B;
constexpr long accelerationCountsPerG = 16384;

Adafruit_SSD1306 display(128, 64, &Wire, -1);
unsigned long lastHumidityReadAt = 0;
int cachedHumidity = unavailable;
unsigned long lastDistanceReadAt = 0;
int cachedDistance = unavailable;
enum Reading : uint8_t {
  Humidity, Light, Potentiometer, Distance, AccelX, AccelY, AccelZ, Ir, Pir, ReadingCount
};

constexpr uint8_t pageReadings[] PROGMEM = {
  Ir, Humidity, Light, Potentiometer, Pir, Distance, AccelX, AccelY, AccelZ
};
static_assert(sizeof(pageReadings) == ReadingCount, "Each reading needs a page");

constexpr uint8_t historySize = 8;
constexpr uint8_t chartHeight = 24;
constexpr uint8_t missingPoint = UINT8_MAX;
constexpr uint8_t continuousReadingCount = Ir;
int currentReadings[continuousReadingCount];
int8_t trendDirections[continuousReadingCount];
uint8_t history[continuousReadingCount][historySize];

constexpr uint8_t eventCapacity = 4;
uint32_t irEvents[eventCapacity];
uint32_t pirEvents[eventCapacity];
uint8_t irEventCount = 0;
uint8_t pirEventCount = 0;
struct HistoryPosition {
  uint8_t next = 0;
  uint8_t count = 0;

  void advance() {
    next = (next + 1) % historySize;
    if (count < historySize) {
      ++count;
    }
  }
};

HistoryPosition fastHistory;
HistoryPosition humidityHistory;
HistoryPosition distanceHistory;

const HistoryPosition& positionFor(uint8_t reading) {
  if (reading == Humidity) {
    return humidityHistory;
  }
  return reading == Distance ? distanceHistory : fastHistory;
}

bool mpuReady = false;
bool displayReady = false;
bool sensorReadingsActive = false;
uint8_t menuPage = 0;  // Home is zero. Sensor pages start at one.

uint8_t activeReading() {
  return pgm_read_byte(&pageReadings[menuPage - 1]);
}
unsigned long lastSensorReadAt = 0;

enum class Phase { Idle, LedOn, LedOff };

Phase phase = Phase::Idle;
uint8_t ledIndex = 0;
unsigned long phaseStartedAt = 0;
unsigned long buttonChangedAt = 0;
bool lastButtonSample = false;
bool stableButtonPressed = false;

bool buttonJustPressed(unsigned long now) {
  const bool sample = digitalRead(buttonPin) == HIGH;
  if (sample != lastButtonSample) {
    lastButtonSample = sample;
    buttonChangedAt = now;
  }
  if (sample == stableButtonPressed || now - buttonChangedAt < debounceMs) {
    return false;
  }
  stableButtonPressed = sample;
  return stableButtonPressed;
}

uint32_t readRemotePress() {
  if (!IrReceiver.decode()) {
    return 0;
  }
  const auto& frame = IrReceiver.decodedIRData;
  constexpr uint8_t invalidFlags = IRDATA_FLAGS_WAS_OVERFLOW | IRDATA_FLAGS_PARITY_FAILED;
  constexpr uint8_t repeatFlags = IRDATA_FLAGS_IS_REPEAT | IRDATA_FLAGS_IS_AUTO_REPEAT;
  const bool validCode = frame.protocol != UNKNOWN &&
                         frame.numberOfBits > 0 && frame.numberOfBits <= 32 &&
                         !(frame.flags & invalidFlags);
  const uint32_t pressedCode = validCode && !(frame.flags & repeatFlags) ?
                               frame.decodedRawData : 0;
  IrReceiver.resume();
  return pressedCode;
}

bool readMpuRegisters(uint8_t firstRegister, uint8_t* data, uint8_t length) {
  Wire.beginTransmission(mpuAddress);
  Wire.write(firstRegister);
  if (Wire.endTransmission(false) != 0 || Wire.requestFrom(mpuAddress, length) != length) {
    return false;
  }
  for (uint8_t i = 0; i < length; ++i) {
    data[i] = Wire.read();
  }
  return true;
}

bool writeMpuRegister(uint8_t reg, uint8_t value) {
  Wire.beginTransmission(mpuAddress);
  Wire.write(reg);
  Wire.write(value);
  return Wire.endTransmission() == 0;
}

bool initializeMpu() {
  uint8_t deviceId;
  return readMpuRegisters(mpuWhoAmI, &deviceId, 1) && deviceId == 0x68 &&
         writeMpuRegister(mpuPowerManagement, 0) &&
         writeMpuRegister(mpuAccelerometerConfig, 0);
}

unsigned int analogPercent(uint8_t pin) {
  return (analogRead(pin) * 100UL + 511) / 1023;
}

int readDistanceCm(unsigned long now) {
  lastDistanceReadAt = now;
  digitalWrite(triggerPin, HIGH);
  delayMicroseconds(10);
  digitalWrite(triggerPin, LOW);
  const unsigned long echoUs = pulseInLong(echoPin, HIGH, echoTimeoutUs);
  const unsigned int distance = (echoUs + 29) / 58;
  cachedDistance = distance >= 2 && distance <= 400 ? static_cast<int>(distance) : unavailable;
  return cachedDistance;
}

bool waitForHumidityLevel(uint8_t level) {
  const unsigned long startedAt = micros();
  while (digitalRead(humidityPin) != level) {
    if (micros() - startedAt >= humidityEdgeTimeoutUs) {
      return false;
    }
  }
  return true;
}

int measureHumidity() {
  digitalWrite(humidityPin, LOW);
  pinMode(humidityPin, OUTPUT);
  delay(20);
  pinMode(humidityPin, INPUT_PULLUP);
  if (!waitForHumidityLevel(LOW) || !waitForHumidityLevel(HIGH) ||
      !waitForHumidityLevel(LOW)) {
    return unavailable;
  }

  // Stream the DHT11 data into five bytes to keep stack use low on the Nano.
  uint8_t data[5] = {};
  for (uint8_t bit = 0; bit < 40; ++bit) {
    if (!waitForHumidityLevel(HIGH)) {
      return unavailable;
    }
    const unsigned long highStartedAt = micros();
    if (!waitForHumidityLevel(LOW)) {
      return unavailable;
    }
    data[bit / 8] <<= 1;
    if (micros() - highStartedAt >= 48) {
      data[bit / 8] |= 1;
    }
  }

  const uint8_t checksum = data[0] + data[1] + data[2] + data[3];
  return data[4] == checksum && data[0] <= 100 ? data[0] : unavailable;
}

// Store each chart point as a pixel offset to conserve space for the OLED framebuffer.
void recordReading(uint8_t reading, int value, int minimum, int maximum) {
  const HistoryPosition& position = positionFor(reading);
  const int previousValue = currentReadings[reading];
  trendDirections[reading] = 0;
  if (value != unavailable && position.count && previousValue != unavailable) {
    trendDirections[reading] = value == previousValue ? 2 : (value > previousValue ? 1 : -1);
  }
  currentReadings[reading] = value;
  history[reading][position.next] = value == unavailable ? missingPoint :
      static_cast<uint8_t>((static_cast<long>(value) - minimum) * chartHeight /
                           (maximum - minimum));
}

void appendEvent(uint32_t* events, uint8_t& count, uint32_t value) {
  if (count == eventCapacity) {
    for (uint8_t i = 1; i < count; ++i) {
      events[i - 1] = events[i];
    }
    --count;
  }
  events[count++] = value;
}

bool samplePir() {
  const uint32_t value = digitalRead(pirPin) == HIGH;
  if (pirEventCount && pirEvents[pirEventCount - 1] == value) {
    return false;
  }
  appendEvent(pirEvents, pirEventCount, value);
  return true;
}

void sampleFastSensors() {
  recordReading(Light, analogPercent(lightSensorPin), 0, 100);
  recordReading(Potentiometer, analogPercent(potentiometerPin), 0, 100);

  uint8_t data[6];
  if (!mpuReady) {
    mpuReady = initializeMpu();
  }
  if (mpuReady) {
    mpuReady = readMpuRegisters(mpuAccelerationStart, data, sizeof(data));
  }
  for (uint8_t axis = 0; axis < 3; ++axis) {
    int value = unavailable;
    if (mpuReady) {
      const int16_t counts = (static_cast<uint16_t>(data[2 * axis]) << 8) | data[2 * axis + 1];
      value = counts * 1000L / accelerationCountsPerG;
    }
    recordReading(AccelX + axis, value, -2000, 2000);
  }

  fastHistory.advance();
}

void sampleHumidity(unsigned long now) {
  lastHumidityReadAt = now;
  cachedHumidity = measureHumidity();
  recordReading(Humidity, cachedHumidity, 0, 100);
  humidityHistory.advance();
}

// Monochrome trend arrows from {9593559A-2494-43e4-A464-B291AAD3AEFF}.
void drawTrend(int8_t direction) {
  constexpr uint8_t x = 118;
  constexpr uint8_t y = 19;
  if (direction == 2) {
    display.drawFastHLine(x, y + 3, 7, SSD1306_WHITE);
    display.drawLine(x + 3, y, x + 6, y + 3, SSD1306_WHITE);
    display.drawLine(x + 3, y + 6, x + 6, y + 3, SSD1306_WHITE);
  } else if (direction != 0) {
    const uint8_t tip = direction > 0 ? y : y + 6;
    display.drawFastVLine(x + 3, y, 7, SSD1306_WHITE);
    display.drawLine(x, y + 3, x + 3, tip, SSD1306_WHITE);
    display.drawLine(x + 6, y + 3, x + 3, tip, SSD1306_WHITE);
  }
}

const __FlashStringHelper* readingTitle(uint8_t reading) {
  switch (reading) {
    case Ir: return F("IR-Empfaenger");
    case Humidity: return F("DHT11 Feuchte");
    case Light: return F("LDR Helligkeit");
    case Potentiometer: return F("Potentiometer");
    case Pir: return F("PIR Bewegung");
    case Distance: return F("HC-SR04 Abstand");
    case AccelX: return F("MPU6050 X");
    case AccelY: return F("MPU6050 Y");
    default: return F("MPU6050 Z");
  }
}

void drawHistory(uint8_t reading) {
  display.drawRect(0, 34, 128, 30, SSD1306_WHITE);
  const HistoryPosition& position = positionFor(reading);
  const uint8_t firstSample = (position.next + historySize - position.count) % historySize;
  uint8_t previousPoint = missingPoint;
  for (uint8_t i = 0; i < position.count; ++i) {
    const uint8_t point = history[reading][(firstSample + i) % historySize];
    const uint8_t x = 8 + i * 16;
    if (point != missingPoint) {
      const uint8_t y = 60 - point;
      if (previousPoint != missingPoint) {
        display.drawLine(x - 16, 60 - previousPoint, x, y, SSD1306_WHITE);
      } else {
        display.drawPixel(x, y, SSD1306_WHITE);
      }
    }
    previousPoint = point;
  }
}

// Discrete values are shown in event order as specified by the sensor-page action.
void drawDiscreteReading(const uint32_t* events, uint8_t count) {
  if (count) {
    display.print(F("0x"));
    display.print(events[count - 1], HEX);
  } else {
    display.print(F("--"));
  }

  display.setTextSize(1);
  for (uint8_t i = 0; i < count; ++i) {
    display.setCursor(0, 32 + 8 * i);
    display.print(F("0x"));
    display.print(events[i], HEX);
  }
}

void drawContinuousReading(uint8_t reading) {
  const HistoryPosition& position = positionFor(reading);
  const uint8_t latest = (position.next + historySize - 1) % historySize;
  if (position.count == 0 || history[reading][latest] == missingPoint) {
    display.print(F("--"));
  } else {
    display.print(currentReadings[reading]);
    if (reading <= Potentiometer) {
      display.print(F("%"));
    } else if (reading == Distance) {
      display.print(F(" cm"));
    } else {
      display.print(F(" mg"));
    }
    drawTrend(trendDirections[reading]);
  }
  display.setTextSize(1);
  drawHistory(reading);
}

void showSensorPage(uint8_t reading) {
  display.clearDisplay();
  display.setCursor(0, 0);
  display.print(readingTitle(reading));
  display.setCursor(0, 14);
  display.setTextSize(2);
  if (reading == Ir) {
    drawDiscreteReading(irEvents, irEventCount);
  } else if (reading == Pir) {
    drawDiscreteReading(pirEvents, pirEventCount);
  } else {
    drawContinuousReading(reading);
  }
  display.display();
}

// Welcome melody {F1BEE574-09F7-45d3-94AA-CF4F544B2463}.
void playWelcomeMelody() {
  constexpr unsigned int notes[] = {523, 659, 784};
  constexpr unsigned long noteMs = 125;
  constexpr unsigned long gapMs = 25;
  pinMode(speakerPin, OUTPUT);
  digitalWrite(speakerPin, LOW);
  for (const unsigned int note : notes) {
    tone(speakerPin, note);
    delay(noteMs);
    noTone(speakerPin);
    delay(gapMs);
  }
}

// Menu click feedback {B253982D-F55E-444c-AA05-2BD82FA3FDCF}.
void playMenuClick() {
  constexpr unsigned int frequencyHz = 1000;
  constexpr unsigned long durationMs = 40;
  tone(speakerPin, frequencyHz, durationMs);
}

// Start screen {CA7458F1-DD77-495e-8C12-68D336D47AA2}.
void showHomeScreen() {
  display.clearDisplay();
  display.setTextSize(2);
  display.setCursor(4, 24);
  display.print(F("FunduinoAI"));
  display.setTextSize(1);
  display.display();
}

// One reading session serves all sensor pages {B2CC07A0-2785-47ed-9AD2-FC9805EF4FCF}.
void updateMenu(unsigned long now, uint32_t pressedCode, bool stopPressed) {
  if (!displayReady) {
    return;
  }

  const uint8_t previousPage = menuPage;
  if (pressedCode == remoteRightCode && menuPage < ReadingCount) {
    ++menuPage;
  } else if (pressedCode == remoteLeftCode && menuPage > 0) {
    --menuPage;
  }

  const bool pageChanged = menuPage != previousPage;
  if (pageChanged) {
    playMenuClick();
  }
  if (menuPage == 0) {
    if (pageChanged) {
      sensorReadingsActive = false;
      showHomeScreen();
    }
    return;
  }

  if (previousPage == 0) {
    sensorReadingsActive = true;
    fastHistory = HistoryPosition{};
    humidityHistory = HistoryPosition{};
    distanceHistory = HistoryPosition{};
    irEventCount = 0;
    pirEventCount = 0;
  } else if (stopPressed) {
    sensorReadingsActive = false;
  }

  const bool irEvent = sensorReadingsActive && pressedCode != 0;
  if (irEvent) {
    appendEvent(irEvents, irEventCount, pressedCode);
  }

  const bool fastSampleDue = sensorReadingsActive &&
      (fastHistory.count == 0 || now - lastSensorReadAt >= fastSensorIntervalMs);
  bool pirEvent = false;
  if (fastSampleDue) {
    lastSensorReadAt = now;
    sampleFastSensors();
    pirEvent = samplePir();
  }

  const bool distanceSampleDue = sensorReadingsActive &&
      now - lastDistanceReadAt >= distanceIntervalMs;
  if (distanceSampleDue) {
    recordReading(Distance, readDistanceCm(now), 0, 400);
    distanceHistory.advance();
  } else if (previousPage == 0 && cachedDistance != unavailable) {
    recordReading(Distance, cachedDistance, 0, 400);
    distanceHistory.advance();
  }

  const bool humiditySampleDue = sensorReadingsActive &&
      now - lastHumidityReadAt >= humidityIntervalMs;
  if (humiditySampleDue) {
    sampleHumidity(now);
  } else if (previousPage == 0 && cachedHumidity != unavailable) {
    recordReading(Humidity, cachedHumidity, 0, 100);
    humidityHistory.advance();
  }

  const uint8_t reading = activeReading();
  bool readingChanged = fastSampleDue;
  switch (reading) {
    case Ir: readingChanged = irEvent; break;
    case Pir: readingChanged = pirEvent; break;
    case Distance: readingChanged = distanceSampleDue; break;
    case Humidity: readingChanged = humiditySampleDue; break;
  }
  if (pageChanged || readingChanged) {
    showSensorPage(reading);
  }
}

// Activity LED Blinker {B3D99CB3-0EED-4070-87D3-7B8AC54BB495}.
void updateLedChase(unsigned long now, bool xPressed) {
  if (xPressed) {
    if (phase == Phase::Idle) {
      ledIndex = 0;
      digitalWrite(ledPins[ledIndex], HIGH);
      phase = Phase::LedOn;
    } else {
      digitalWrite(ledPins[ledIndex], LOW);
      phase = Phase::Idle;
    }
    phaseStartedAt = now;
    return;
  }

  const unsigned long elapsed = now - phaseStartedAt;
  if (phase == Phase::LedOn && elapsed >= ledOnMs) {
    digitalWrite(ledPins[ledIndex], LOW);
    phase = Phase::LedOff;
    phaseStartedAt = now;
  } else if (phase == Phase::LedOff && elapsed >= ledOffMs) {
    ledIndex = (ledIndex + 1) % ledCount;
    digitalWrite(ledPins[ledIndex], HIGH);
    phase = Phase::LedOn;
    phaseStartedAt = now;
  }
}
}  // namespace

void setup() {
  for (const uint8_t pin : ledPins) {
    digitalWrite(pin, LOW);
    pinMode(pin, OUTPUT);
  }
  playWelcomeMelody();
  IrReceiver.begin(irPin, DISABLE_LED_FEEDBACK);

  pinMode(buttonPin, INPUT);
  lastButtonSample = digitalRead(buttonPin) == HIGH;
  stableButtonPressed = lastButtonSample;
  buttonChangedAt = millis();

  pinMode(pirPin, INPUT);
  digitalWrite(triggerPin, LOW);
  pinMode(triggerPin, OUTPUT);
  pinMode(echoPin, INPUT);
  pinMode(humidityPin, INPUT_PULLUP);

  Wire.begin();
  Wire.setWireTimeout(3000, true);
  Wire.beginTransmission(oledAddress);
  if (Wire.endTransmission() == 0) {
    displayReady = display.begin(SSD1306_SWITCHCAPVCC, oledAddress, false, false);
  }
  if (displayReady) {
    display.setTextColor(SSD1306_WHITE);
    display.setTextWrap(false);
    showHomeScreen();
  }
}

void loop() {
  const unsigned long now = millis();
  const bool stopPressed = buttonJustPressed(now);
  const uint32_t pressedCode = readRemotePress();
  updateLedChase(now, pressedCode == remoteXCode);
  updateMenu(now, pressedCode, stopPressed);
}
