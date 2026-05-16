#include <Arduino.h>
#include <LiquidCrystal.h>

// Parallel LCD 16x2 (HD44780, 4-bit mode)
// Pins: RS, EN, D4, D5, D6, D7
// LCD pins: RS, EN, D4, D5, D6, D7
// Remapped D4..D7 to ESP32 pins that are commonly available on devkits
LiquidCrystal lcd(18, 19, 21, 22, 23, 25);

// Hardware configuration
constexpr uint8_t PIN_SENSOR_1 = 27;
constexpr uint8_t PIN_SENSOR_2 = 26;
constexpr uint8_t PIN_RESET_BUTTON = 33;
constexpr uint8_t PIN_WARNING_LED = 32;

// Most IR obstacle sensors are active LOW.
constexpr bool SENSOR_ACTIVE_LOW = true;

// Distance between the two sensors (meters).
constexpr float SENSOR_DISTANCE_M = 0.20f;

// Speed threshold for the warning LED (m/s).
constexpr float SPEED_LIMIT_MPS = 1.00f;

// Timeout if sensor 2 not triggered within 5 seconds.
constexpr uint32_t MEASUREMENT_TIMEOUT_US = 5000000UL;

constexpr uint32_t BUTTON_DEBOUNCE_MS = 40;

enum class MeasureState : uint8_t {
  Idle,
  WaitingSecondSensor,
  ResultReady,
  Timeout
};

enum class DisplayMode : uint8_t {
  Startup,
  Idle,
  Waiting,
  Result,
  Timeout
};

portMUX_TYPE stateMux = portMUX_INITIALIZER_UNLOCKED;

volatile MeasureState measureState = MeasureState::Idle;
volatile uint32_t startMicrosValue = 0;
volatile uint32_t stopMicrosValue = 0;

float measuredSpeedMps = 0.0f;
uint32_t measuredElapsedUs = 0;
bool warningLedState = false;
DisplayMode currentDisplayMode = DisplayMode::Startup;

bool lastButtonRaw = HIGH;
bool lastButtonStable = HIGH;
uint32_t lastButtonChangeMs = 0;

// Return true when the sensor input is in its active state.
static inline bool isSensorActive(uint8_t pin) {
  const uint8_t activeLevel = SENSOR_ACTIVE_LOW ? LOW : HIGH;
  return digitalRead(pin) == activeLevel;
}

// Clear all measurement data and turn off the warning LED.
void resetMeasurement() {
  portENTER_CRITICAL(&stateMux);
  measureState = MeasureState::Idle;
  startMicrosValue = 0;
  stopMicrosValue = 0;
  portEXIT_CRITICAL(&stateMux);

  measuredSpeedMps = 0.0f;
  measuredElapsedUs = 0;
  warningLedState = false;
  digitalWrite(PIN_WARNING_LED, LOW);
}

// Show the idle/start screen on the LCD.
void showIdleScreen() {
  lcd.clear();
  lcd.setCursor(0, 0);
  lcd.print("ESP32 SPEED MTR");
  lcd.setCursor(0, 1);
  lcd.print("Press RESET");
}

// Show the waiting screen while the object is traveling to sensor 2.
void showWaitingScreen() {
  lcd.clear();
  lcd.setCursor(0, 0);
  lcd.print("Measuring...");
  lcd.setCursor(0, 1);
  lcd.print("Wait sensor 2");
}

// Show the measured speed and warning status.
void showResultScreen() {
  lcd.clear();

  char line1[17];
  char line2[17];

  snprintf(line1, sizeof(line1), "V=%0.2fm/s", measuredSpeedMps);
  snprintf(line2, sizeof(line2), "%s", warningLedState ? "ALARM! RESET" : "OK - RESET");

  lcd.setCursor(0, 0);
  lcd.print(line1);
  lcd.setCursor(0, 1);
  lcd.print(line2);
}

// Show a timeout message when the second sensor is not triggered in time.
void showTimeoutScreen() {
  lcd.clear();
  lcd.setCursor(0, 0);
  lcd.print("TIMEOUT");
  lcd.setCursor(0, 1);
  lcd.print("Check sensors");
}

// Update the LCD only when the visible mode changes.
void renderDisplay(DisplayMode mode) {
  if (mode == currentDisplayMode) {
    return;
  }

  currentDisplayMode = mode;

  switch (mode) {
    case DisplayMode::Startup:
    case DisplayMode::Idle:
      showIdleScreen();
      break;
    case DisplayMode::Waiting:
      showWaitingScreen();
      break;
    case DisplayMode::Result:
      showResultScreen();
      break;
    case DisplayMode::Timeout:
      showTimeoutScreen();
      break;
  }
}

// Interrupt handler for sensor 1: start timing when the object enters.
void IRAM_ATTR sensor1ISR() {
  if (!isSensorActive(PIN_SENSOR_1)) {
    return;
  }

  portENTER_CRITICAL_ISR(&stateMux);
  if (measureState == MeasureState::Idle) {
    startMicrosValue = micros();
    measureState = MeasureState::WaitingSecondSensor;
  }
  portEXIT_CRITICAL_ISR(&stateMux);
}

// Interrupt handler for sensor 2: stop timing when the object reaches the second point.
void IRAM_ATTR sensor2ISR() {
  if (!isSensorActive(PIN_SENSOR_2)) {
    return;
  }

  portENTER_CRITICAL_ISR(&stateMux);
  if (measureState == MeasureState::WaitingSecondSensor) {
    stopMicrosValue = micros();
    measureState = MeasureState::ResultReady;
  }
  portEXIT_CRITICAL_ISR(&stateMux);
}

// Read and debounce the reset button, then clear the measurement when pressed.
void handleResetButton() {
  const uint32_t nowMs = millis();
  const bool rawReading = digitalRead(PIN_RESET_BUTTON);

  if (rawReading != lastButtonRaw) {
    lastButtonRaw = rawReading;
    lastButtonChangeMs = nowMs;
  }

  if ((nowMs - lastButtonChangeMs) >= BUTTON_DEBOUNCE_MS && rawReading != lastButtonStable) {
    lastButtonStable = rawReading;
    if (lastButtonStable == LOW) {
      resetMeasurement();
      renderDisplay(DisplayMode::Idle);
    }
  }
}

// Handle timing, timeout, speed calculation, LED control, and screen updates.
void updateMeasurementState() {
  MeasureState localState;
  uint32_t localStart;
  uint32_t localStop;

  portENTER_CRITICAL(&stateMux);
  localState = measureState;
  localStart = startMicrosValue;
  localStop = stopMicrosValue;
  portEXIT_CRITICAL(&stateMux);

  if (localState == MeasureState::WaitingSecondSensor) {
    const uint32_t elapsedSinceStart = micros() - localStart;
    if (elapsedSinceStart > MEASUREMENT_TIMEOUT_US) {
      portENTER_CRITICAL(&stateMux);
      if (measureState == MeasureState::WaitingSecondSensor) {
        measureState = MeasureState::Timeout;
      }
      portEXIT_CRITICAL(&stateMux);
    }
  }

  portENTER_CRITICAL(&stateMux);
  localState = measureState;
  portEXIT_CRITICAL(&stateMux);

  switch (localState) {
    case MeasureState::Idle:
      renderDisplay(DisplayMode::Idle);
      break;

    case MeasureState::WaitingSecondSensor:
      renderDisplay(DisplayMode::Waiting);
      break;

    case MeasureState::ResultReady: {
      const uint32_t elapsedUs = localStop - localStart;
      measuredElapsedUs = elapsedUs;

      const float elapsedSeconds = elapsedUs / 1000000.0f;
      measuredSpeedMps = SENSOR_DISTANCE_M / elapsedSeconds;
      warningLedState = measuredSpeedMps > SPEED_LIMIT_MPS;
      digitalWrite(PIN_WARNING_LED, warningLedState ? HIGH : LOW);

      renderDisplay(DisplayMode::Result);
      break;
    }

    case MeasureState::Timeout:
      warningLedState = false;
      digitalWrite(PIN_WARNING_LED, LOW);
      renderDisplay(DisplayMode::Timeout);
      break;
  }
}

// Configure pins, initialize the LCD, and attach sensor interrupts.
void setup() {
  pinMode(PIN_SENSOR_1, SENSOR_ACTIVE_LOW ? INPUT_PULLUP : INPUT_PULLDOWN);
  pinMode(PIN_SENSOR_2, SENSOR_ACTIVE_LOW ? INPUT_PULLUP : INPUT_PULLDOWN);
  pinMode(PIN_RESET_BUTTON, INPUT_PULLUP);
  pinMode(PIN_WARNING_LED, OUTPUT);
  digitalWrite(PIN_WARNING_LED, LOW);

  // Initialize parallel LCD (16 cols, 2 rows)
  lcd.begin(16, 2);
  renderDisplay(DisplayMode::Startup);

  attachInterrupt(digitalPinToInterrupt(PIN_SENSOR_1), sensor1ISR, CHANGE);
  attachInterrupt(digitalPinToInterrupt(PIN_SENSOR_2), sensor2ISR, CHANGE);

  resetMeasurement();
  renderDisplay(DisplayMode::Idle);
}

// Main loop: check the reset button and advance the measurement state machine.
void loop() {
  handleResetButton();
  updateMeasurementState();
  delay(5);
}