#include <Arduino.h>
#include <cstring>

namespace {
constexpr uint8_t TX_PIN = 17;  // Тільки до входу логічного аналізатора.
constexpr uint32_t UART_BAUD = 9600;
constexpr uint32_t CONSOLE_BAUD = 115200;
constexpr uint8_t PATTERNS[] = {0x00, 0x0F, 0x55, 0xFF};
constexpr unsigned FRAME_BITS = 10;  // 8N1, старт LOW і стоп HIGH.
constexpr unsigned BLOCK_SECONDS = 2;
constexpr unsigned FRAMES_PER_BLOCK = UART_BAUD * BLOCK_SECONDS / FRAME_BITS;
constexpr unsigned GAP_MS = 20;
}  // namespace

void setup() {
  Serial.begin(CONSOLE_BAUD);
  Serial1.begin(UART_BAUD, SERIAL_8N1, -1, TX_PIN);
}

void loop() {
  static size_t index = 0;
  const uint8_t pattern = PATTERNS[index];
  const unsigned highBits = 1 + __builtin_popcount(pattern);  // Ураховуємо стоп-біт.
  Serial.printf("TX GPIO%u | %lu 8N1 | 0x%02X | %u кадрів | очікуваний HIGH %u%%\n",
                unsigned(TX_PIN), static_cast<unsigned long>(UART_BAUD), unsigned(pattern),
                FRAMES_PER_BLOCK, highBits * 100 / FRAME_BITS);

  uint8_t chunk[64];
  static_assert(FRAMES_PER_BLOCK % sizeof(chunk) == 0);
  std::memset(chunk, pattern, sizeof(chunk));
  for (size_t sent = 0; sent < FRAMES_PER_BLOCK; sent += sizeof(chunk)) {
    Serial1.write(chunk, sizeof(chunk));
  }
  Serial1.flush();
  delay(GAP_MS);  // Пауза HIGH позначає межу блоків. Її виключаємо з вимірювання.
  index = (index + 1) % (sizeof(PATTERNS) / sizeof(PATTERNS[0]));
}
