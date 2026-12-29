#include <Arduino.h>
#include "Debounce.h"

namespace {
constexpr uint8_t BUTTON_PIN = 16;
constexpr uint32_t BAUD = 115200;
enum class Mode : uint8_t { Raw = 1, Time, State, Polling };
Mode mode = Mode::Polling;  // До першого selectMode() обробник ще не підключено.

debounce::TimeFilter timeFilter;
debounce::StateFilter stateFilter;
debounce::PollFilter pollFilter;
uint32_t lastPollUs = 0;
uint32_t count = 0;

// Черга зберігає час кожного спаду, навіть коли loop() друкує попередній.
struct Edge {
  uint32_t number;
  uint32_t timeUs;
};
constexpr unsigned CAPACITY = 64;
Edge edges[CAPACITY];
portMUX_TYPE mux = portMUX_INITIALIZER_UNLOCKED;
volatile uint32_t rawCount = 0;
volatile uint32_t lost = 0;
volatile unsigned head = 0, tail = 0;
volatile bool pending = false;

// Завдання 1 і 2. Фільтрація та друк відбуваються в основному циклі.
void ARDUINO_ISR_ATTR countFalling() {
  const uint32_t now = micros();
  portENTER_CRITICAL_ISR(&mux);
  const uint32_t number = rawCount + 1;
  rawCount = number;
  const unsigned next = (head + 1) % CAPACITY;
  if (next == tail) {
    lost = lost + 1;
  } else {
    edges[head] = {number, now};
    head = next;
  }
  portEXIT_CRITICAL_ISR(&mux);
}

// Завдання 3. Переривання лише повідомляє про подію.
void ARDUINO_ISR_ATTR signalFalling() {
  portENTER_CRITICAL_ISR(&mux);
  pending = true;
  portEXIT_CRITICAL_ISR(&mux);
}

void reportStatus() {
  portENTER_CRITICAL(&mux);
  const uint32_t raw = rawCount;
  const uint32_t dropped = lost;
  portEXIT_CRITICAL(&mux);
  Serial.printf("STATUS mode=%u level=%d raw=%lu count=%lu lost=%lu\n",
                unsigned(mode), digitalRead(BUTTON_PIN), raw,
                mode == Mode::Raw ? raw : count, dropped);
}

void selectMode(Mode next) {
  const auto irq = digitalPinToInterrupt(BUTTON_PIN);
  if (mode != Mode::Polling) detachInterrupt(irq);
  portENTER_CRITICAL(&mux);
  rawCount = 0;
  lost = 0;
  head = 0;
  tail = 0;
  pending = false;
  portEXIT_CRITICAL(&mux);
  count = 0;
  timeFilter = {};
  stateFilter = {};
  pollFilter = {};
  mode = next;
  if (mode == Mode::Raw || mode == Mode::Time) {
    attachInterrupt(irq, countFalling, FALLING);
  } else if (mode == Mode::State) {
    attachInterrupt(irq, signalFalling, FALLING);
  } else {
    // Завдання 4. Обробник GPIO від'єднано.
    lastPollUs = micros();
  }
  reportStatus();
}

void processEdge() {
  Edge edge{};
  portENTER_CRITICAL(&mux);
  const bool ready = tail != head;
  if (ready) {
    edge = edges[tail];
    tail = (tail + 1) % CAPACITY;
  }
  portEXIT_CRITICAL(&mux);
  if (!ready) return;

  if (mode == Mode::Raw) {
    count = edge.number;
  } else if (timeFilter.falling(edge.timeUs)) {
    ++count;
  }
  Serial.printf("EDGE us=%lu raw=%lu count=%lu\n", edge.timeUs, edge.number, count);
}

void processLevel() {
  const uint32_t now = micros();
  bool accepted;
  if (mode == Mode::Polling) {
    if (now - lastPollUs < debounce::POLL_US) return;
    lastPollUs = now;
    accepted = pollFilter.update(now, digitalRead(BUTTON_PIN) == LOW);
  } else {
    portENTER_CRITICAL(&mux);
    const bool event = pending;
    pending = false;
    portEXIT_CRITICAL(&mux);
    if (event) stateFilter.signal();
    accepted = stateFilter.update(now, digitalRead(BUTTON_PIN) == LOW);
  }
  if (accepted) Serial.printf("PRESS us=%lu count=%lu\n", now, ++count);
}
}  // namespace

void setup() {
  Serial.begin(BAUD);
  pinMode(BUTTON_PIN, INPUT);  // Зовнішня підтяжка 10 кОм до 3V3 в обох схемах.
  Serial.println("1 RAW | 2 TIME | 3 STATE | 4 POLLING | ? STATUS");
  selectMode(Mode::Raw);
}

void loop() {
  if (Serial.available()) {
    const int cmd = Serial.read();
    if (cmd >= '1' && cmd <= '4') selectMode(static_cast<Mode>(cmd - '0'));
    if (cmd == '?') reportStatus();
  }
  if (mode == Mode::Raw || mode == Mode::Time) processEdge();
  else processLevel();
}
