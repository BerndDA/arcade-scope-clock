#include "sid_bus.h"
#include <Arduino.h>
#include <SPI.h>
#include <soc/gpio_reg.h>

static const int PIN_PHI2 = 21, PIN_CS = 19, PIN_OE = 22, PIN_SCK = 18, PIN_SER = 23, PIN_RCLK = 13;
// The upper byte's two control bits (hardware/sid/README.md): the amplifier's
// enable and the SID's RES#; below them the register number
static const uint16_t CTL_AMP_EN = 1 << 14, CTL_RES_N = 1 << 13;

static SPIClass spi(VSPI);
static uint16_t ctl;
// The sound driver's timer and the tune player write from different tasks
static SemaphoreHandle_t lock;

static void shiftOut(uint16_t word) {
  REG_WRITE(GPIO_OUT_W1TC_REG, 1u << PIN_RCLK);
  spi.transfer16(word);
  REG_WRITE(GPIO_OUT_W1TS_REG, 1u << PIN_RCLK);   // rising edge: the 595s latch the word
}

void sidBusWrite(uint8_t reg, uint8_t val) {
  xSemaphoreTake(lock, portMAX_DELAY);
  shiftOut(ctl | (reg & 0x1F) << 8 | val);
  // CS# low for 2 us: always spans a whole PHI2 cycle, whose falling edge stores.
  // An interrupt in between only makes it longer, which stores the same value again.
  REG_WRITE(GPIO_OUT_W1TC_REG, 1u << PIN_CS);
  esp_rom_delay_us(2);
  REG_WRITE(GPIO_OUT_W1TS_REG, 1u << PIN_CS);
  xSemaphoreGive(lock);
}

void sidBusReset() {
  xSemaphoreTake(lock, portMAX_DELAY);
  ctl &= ~CTL_RES_N; shiftOut(ctl);
  esp_rom_delay_us(20);
  ctl |= CTL_RES_N; shiftOut(ctl);
  xSemaphoreGive(lock);
}

void sidBusBegin() {
  lock = xSemaphoreCreateMutex();
  pinMode(PIN_CS, OUTPUT); digitalWrite(PIN_CS, HIGH);
  pinMode(PIN_OE, OUTPUT); digitalWrite(PIN_OE, HIGH);   // 595 outputs off for now
  pinMode(PIN_RCLK, OUTPUT); digitalWrite(PIN_RCLK, HIGH);
  spi.begin(PIN_SCK, -1, PIN_SER, -1);
  spi.beginTransaction(SPISettings(8000000, MSBFIRST, SPI_MODE0));   // only this code uses the bus: kept open
  // 1. PHI2: 1 MHz from the LEDC, 4-bit duty at 16 MHz (80 MHz APB / 5), half high
  ledcAttach(PIN_PHI2, 1000000, 4);
  ledcWrite(PIN_PHI2, 8);
  // 2. RES# low, amplifier off, then let the 595s drive
  ctl = 0; shiftOut(ctl);
  digitalWrite(PIN_OE, LOW);
  // 3. Out of reset after more than ten PHI2 cycles
  esp_rom_delay_us(20);
  ctl = CTL_RES_N; shiftOut(ctl);
  // 4. Amplifier on 10 ms later, against the pop
  delay(10);
  ctl |= CTL_AMP_EN; shiftOut(ctl);
}
