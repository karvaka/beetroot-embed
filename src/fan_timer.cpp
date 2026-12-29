#include <Arduino.h>
#include <driver/gpio.h>
#include <driver/gptimer.h>
#include <numeric>

// Період вимірюється між двома послідовними увімкненнями.
#ifndef FAN_PERIOD_S
#define FAN_PERIOD_S 3600
#endif
#ifndef FAN_RUN_S
#define FAN_RUN_S 900
#endif

namespace {
constexpr gpio_num_t RELAY = GPIO_NUM_21;  // HIGH відкриває BC547B.
constexpr uint32_t TIMER_HZ = 1000000;
constexpr uint32_t BAUD = 115200;
constexpr uint8_t LED_BRIGHTNESS = 24;
static_assert(FAN_RUN_S > 0 && FAN_RUN_S < FAN_PERIOD_S,
              "Час роботи має бути додатним і меншим за період");

// Найбільший спільний дільник дає найдовший крок без округлення інтервалів.
constexpr uint32_t STEP_S = std::gcd(FAN_PERIOD_S, FAN_RUN_S);
constexpr uint32_t PERIOD_STEPS = FAN_PERIOD_S / STEP_S;
constexpr uint32_t RUN_STEPS = FAN_RUN_S / STEP_S;
constexpr uint64_t ALARM_TICKS = uint64_t{STEP_S} * TIMER_HZ;

bool ARDUINO_ISR_ATTR onAlarm(gptimer_handle_t, const gptimer_alarm_event_data_t *, void *) {
  // Змінна належить тільки цьому обробнику. Таймер перезавантажується апаратно.
  static uint32_t step = 0;
  ++step;
  if (step == RUN_STEPS) {
    gpio_set_level(RELAY, LOW);
  } else if (step == PERIOD_STEPS) {
    step = 0;
    gpio_set_level(RELAY, HIGH);
  }
  return false;  // Немає задач, які потрібно розбудити.
}

esp_err_t startFan() {
  static gptimer_handle_t timer = nullptr;
  if (timer) return ESP_ERR_INVALID_STATE;  // Повторний запуск не зсуває розклад.

  gptimer_config_t config{};
  config.clk_src = GPTIMER_CLK_SRC_DEFAULT;
  config.direction = GPTIMER_COUNT_UP;
  config.resolution_hz = TIMER_HZ;
  esp_err_t err = gptimer_new_timer(&config, &timer);
  if (err != ESP_OK) return err;

  gptimer_event_callbacks_t callbacks{};
  callbacks.on_alarm = onAlarm;
  gptimer_alarm_config_t alarm{};
  alarm.alarm_count = ALARM_TICKS;
  alarm.reload_count = 0;
  alarm.flags.auto_reload_on_alarm = true;

  err = gptimer_register_event_callbacks(timer, &callbacks, nullptr);
  if (err == ESP_OK) err = gptimer_set_alarm_action(timer, &alarm);
  if (err == ESP_OK) err = gptimer_enable(timer);
  if (err == ESP_OK) {
    err = gptimer_start(timer);
    if (err == ESP_OK) {
      // Перше увімкнення дозволене лише з уже запущеним таймером.
      err = gpio_set_level(RELAY, HIGH);
      if (err == ESP_OK) return ESP_OK;
      gptimer_stop(timer);
    }
    gptimer_disable(timer);
  }
  gptimer_del_timer(timer);
  timer = nullptr;
  return err;
}
}

void setup() {
  pinMode(RELAY, OUTPUT);
  digitalWrite(RELAY, LOW);
  Serial.begin(BAUD);
  const esp_err_t err = startFan();
  if (err != ESP_OK) {
    Serial.printf("Помилка запуску таймера вентилятора: %s\n", esp_err_to_name(err));
  }
}

void loop() {
  // Лише індикація. Реле працює за розкладом і без цього коду.
  static int previous = -1;
  const int level = gpio_get_level(RELAY);
  if (level == previous) return;
  previous = level;
  Serial.printf("%lu ms  GPIO21=%d  fan=%s\n", millis(), level, level ? "ON" : "OFF");
#ifdef RGB_BUILTIN
  rgbLedWrite(RGB_BUILTIN, 0, level ? LED_BRIGHTNESS : 0, 0);
#endif
}
