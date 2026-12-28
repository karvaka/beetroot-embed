#include <Arduino.h>
#include <cstdio>

namespace {
struct Config {
  static constexpr uint8_t LED_PIN = 4;
  static constexpr uint8_t BUTTON_PIN = 16;
  static constexpr uint32_t BLINK_INTERVAL_MS = 500;
  static constexpr uint32_t DEBOUNCE_MS = 30;
  static constexpr uint32_t SERIAL_BAUD = 921600;
  static constexpr uint32_t REPORT_EVERY = 1000;
  static constexpr uint32_t NS_PER_US = 1000;
  static constexpr int REPORT_BUFFER_BYTES = 24;
};

enum class LedState : uint8_t { Off, On };
enum class Mode : uint8_t { Blink, AlwaysOn, AlwaysOff };

class Led {
 public:
  static void init() {
    pinMode(Config::LED_PIN, OUTPUT);
    set(LedState::Off);
  }

  static void set(LedState state) {
    digitalWrite(Config::LED_PIN, state == LedState::On ? HIGH : LOW);
  }
};

// Тільки прапорець і його захист спільні для ISR та основного циклу.
volatile bool button = false;
portMUX_TYPE buttonMux = portMUX_INITIALIZER_UNLOCKED;

void ARDUINO_ISR_ATTR onButtonEdge() {
  portENTER_CRITICAL_ISR(&buttonMux);
  button = true;
  portEXIT_CRITICAL_ISR(&buttonMux);
}

bool buttonPressed(uint32_t nowMs) {
  static uint32_t lastEdgeMs = 0;
  static bool candidatePressed = false;
  static bool stablePressed = false;

  // Зчитуємо і скидаємо прапорець за одну критичну секцію.
  portENTER_CRITICAL(&buttonMux);
  const bool changed = button;
  button = false;
  portEXIT_CRITICAL(&buttonMux);

  if (changed) {
    candidatePressed = digitalRead(Config::BUTTON_PIN) == LOW;
    lastEdgeMs = nowMs;
  }

  // Підтверджуємо і натискання, і відпускання після стабільного рівня.
  if (candidatePressed == stablePressed || nowMs - lastEdgeMs < Config::DEBOUNCE_MS) {
    return false;
  }
  stablePressed = candidatePressed;
  return stablePressed;
}

void updateLed(uint32_t nowMs, bool pressed) {
  static Mode mode = Mode::Blink;
  static LedState state = LedState::Off;
  static uint32_t lastToggleMs = nowMs;

  if (pressed) {
    switch (mode) {
      case Mode::Blink:     mode = Mode::AlwaysOn;  break;
      case Mode::AlwaysOn:  mode = Mode::AlwaysOff; break;
      case Mode::AlwaysOff: mode = Mode::Blink;     break;
    }
    // При поверненні до блимання починаємо з повного інтервалу світіння.
    state = mode == Mode::AlwaysOff ? LedState::Off : LedState::On;
  } else if (mode == Mode::Blink && nowMs - lastToggleMs >= Config::BLINK_INTERVAL_MS) {
    state = state == LedState::Off ? LedState::On : LedState::Off;
  } else {
    return;
  }

  lastToggleMs = nowMs;
  Led::set(state);
}
}  // namespace

void setup() {
  Led::init();
  pinMode(Config::BUTTON_PIN, INPUT_PULLUP);
  attachInterrupt(digitalPinToInterrupt(Config::BUTTON_PIN), onButtonEdge, CHANGE);
  Serial.begin(Config::SERIAL_BAUD);
}

void loop() {
  static uint32_t startUs = micros();
  static uint32_t iterations = 0;

  const uint32_t nowMs = millis();
  updateLed(nowMs, buttonPressed(nowMs));

  // Вимірюємо цілий блок, щоб врахувати й ітерації коротші за 1 мкс.
  if (++iterations == Config::REPORT_EVERY) {
    const uint32_t elapsedUs = micros() - startUs;
    const uint32_t avgNs = uint64_t{elapsedUs} * Config::NS_PER_US / Config::REPORT_EVERY;
    char line[Config::REPORT_BUFFER_BYTES];
    const int length = std::snprintf(line, sizeof(line), "avg=%lu ns\n",
                                     static_cast<unsigned long>(avgNs));
    // Якщо UART зайнятий, не затримуємо обробку кнопки заради виводу.
    if (length > 0 && length < Config::REPORT_BUFFER_BYTES && Serial.availableForWrite() >= length) {
      Serial.write(line, length);
    }
    iterations = 0;
    startUs = micros();  // Друк не входить у наступний замір.
  }
}
