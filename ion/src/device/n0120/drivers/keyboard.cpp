#include "keyboard.h"
#include <drivers/board.h>
#include <ion/timing.h>
#include <regs/stm32h725.h>

namespace Ion {
namespace Device {
namespace Keyboard {

using namespace H725;

namespace {

constexpr uint8_t k_rowPins[NumberOfRows] = {1, 0, 2, 3, 6, 7, 8, 10, 15};
constexpr uint8_t k_revisedColumnPins[NumberOfColumns] = {1, 9, 11, 4, 5, 6};
constexpr uint8_t k_legacyColumnPins[NumberOfColumns] = {1, 2, 3, 4, 5, 6};

constexpr uint32_t k_allRowPinsMask =
    (1u << 1) | (1u << 0) | (1u << 2) | (1u << 3) | (1u << 6) |
    (1u << 7) | (1u << 8) | (1u << 10) | (1u << 15);

/* Undefined key numbers in layout_B3 are: 7, 9, 10, 11, 35, 41, 47 and 53.
 * Force those bits to zero in whatever value Ion::Keyboard::scan() returns. */
constexpr uint64_t k_validKeysMask = 0x1F7DF7FFFFF17FULL;

constexpr uint32_t k_timeout = 1000000u;

// RCC bit masks
constexpr uint32_t k_rccCrCsiOn        = 1u << 7;
constexpr uint32_t k_rccCrCsiRdy       = 1u << 8;
constexpr uint32_t k_rccAhb4GpioaEn    = 1u << 0;
constexpr uint32_t k_rccAhb4GpiocEn    = 1u << 2;
constexpr uint32_t k_rccAhb4Adc3En     = 1u << 24;
constexpr uint32_t k_rccApb4SyscfgEn   = 1u << 1;
constexpr uint32_t k_rccApb4VrefEn     = 1u << 15;

// PWR wake-up bit masks (WKUP1 = PA0)
constexpr uint32_t k_pwrWkupEn1        = 1u << 0;
constexpr uint32_t k_pwrWkupC1         = 1u << 0;

// SYSCFG_PMCR analog switch open bits for PC2_C / PC3_C
constexpr uint32_t k_syscfgPmcrPc2So   = 1u << 26;
constexpr uint32_t k_syscfgPmcrPc3So   = 1u << 27;

// VREFBUF_CSR bit masks
constexpr uint32_t k_vrefbufCsrEnvr    = 1u << 0;
constexpr uint32_t k_vrefbufCsrVrr     = 1u << 3;

// ADC3_ISR bit masks
constexpr uint32_t k_adcIsrAdrdy       = 1u << 0;
constexpr uint32_t k_adcIsrEoc         = 1u << 2;
constexpr uint32_t k_adcIsrEos         = 1u << 3;
constexpr uint32_t k_adcIsrOvr         = 1u << 4;

// ADC3_CR bit masks (12-bit ADC3 on STM32H725)
constexpr uint32_t k_adcCrAden         = 1u << 0;
constexpr uint32_t k_adcCrAddis        = 1u << 1;
constexpr uint32_t k_adcCrAdstart      = 1u << 2;
constexpr uint32_t k_adcCrAdstp        = 1u << 4;
constexpr uint32_t k_adcCrAdvregen     = 1u << 28;
constexpr uint32_t k_adcCrDeeppwd      = 1u << 29;
constexpr uint32_t k_adcCrAdcaldif     = 1u << 30;
constexpr uint32_t k_adcCrAdcal        = 1u << 31;

bool s_revisedPcb = false;

inline const uint8_t * columnPins() {
  return s_revisedPcb ? k_revisedColumnPins : k_legacyColumnPins;
}

bool waitUntilSet(uint32_t address, uint32_t mask, uint32_t maxIterations) {
  for (uint32_t i = 0; i < maxIterations; i++) {
    if ((read32(address) & mask) != 0u) {
      return true;
    }
  }
  return false;
}

bool waitUntilClear(uint32_t address, uint32_t mask, uint32_t maxIterations) {
  for (uint32_t i = 0; i < maxIterations; i++) {
    if ((read32(address) & mask) == 0u) {
      return true;
    }
  }
  return false;
}

bool readAnalogColumns(uint16_t samples[2]) {
  if ((read32(RCC_BASE + RCC_AHB4ENR) & k_rccAhb4Adc3En) == 0u) {
    return false;
  }
  if ((read32(ADC3_BASE + ADC_CR) & k_adcCrAden) == 0u) {
    return false;
  }

  write32(ADC3_BASE + ADC_ISR, k_adcIsrEoc | k_adcIsrEos | k_adcIsrOvr);
  modify32(ADC3_BASE + ADC_CR, 0u, k_adcCrAdstart);

  for (uint8_t i = 0; i < 2; i++) {
    if (!waitUntilSet(ADC3_BASE + ADC_ISR, k_adcIsrEoc, k_timeout)) {
      return false;
    }
    samples[i] = static_cast<uint16_t>(read32(ADC3_BASE + ADC_DR) & 0xFFFFu);
  }

  if (!waitUntilSet(ADC3_BASE + ADC_ISR, k_adcIsrEos, k_timeout)) {
    return false;
  }
  return true;
}

void initLegacyADC() {
  modify32(RCC_BASE + RCC_APB4ENR, 0u, k_rccApb4SyscfgEn | k_rccApb4VrefEn);
  modify32(RCC_BASE + RCC_AHB4ENR, 0u, k_rccAhb4Adc3En);
  (void)read32(RCC_BASE + RCC_AHB4ENR);

  // PC2_C / PC3_C are the legacy analog columns; open the analog switches to disconnect the digital pads.
  modify32(SYSCFG_BASE + SYSCFG_PMCR, 0u, k_syscfgPmcrPc2So | k_syscfgPmcrPc3So);

  if ((read32(ADC3_BASE + ADC_CR) & k_adcCrAdstart) != 0u) {
    modify32(ADC3_BASE + ADC_CR, 0u, k_adcCrAdstp);
    if (!waitUntilClear(ADC3_BASE + ADC_CR, k_adcCrAdstart, k_timeout)) {
      return;
    }
  }
  if ((read32(ADC3_BASE + ADC_CR) & k_adcCrAden) != 0u) {
    modify32(ADC3_BASE + ADC_CR, 0u, k_adcCrAddis);
    if (!waitUntilClear(ADC3_BASE + ADC_CR, k_adcCrAden, k_timeout)) {
      return;
    }
  }

  // Use the fixed 4 MHz CSI clock (CKPERSEL = CSI, ADCSEL = per_ck).
  modify32(RCC_BASE + RCC_CR, 0u, k_rccCrCsiOn);
  if (!waitUntilSet(RCC_BASE + RCC_CR, k_rccCrCsiRdy, k_timeout)) {
    return;
  }
  setField(RCC_BASE, RCC_D1CCIPR, 28u, 2u, 1u);
  setField(RCC_BASE, RCC_D3CCIPR, 16u, 2u, 2u);
  write32(ADC3_COMMON_BASE + ADC_CCR, 0u);

  // Enable internal 2.5 V voltage reference buffer (ENVR = 1, HIZ = 0, VRS = 0).
  write32(VREFBUF_BASE + VREFBUF_CSR, k_vrefbufCsrEnvr);
  if (!waitUntilSet(VREFBUF_BASE + VREFBUF_CSR, k_vrefbufCsrVrr, k_timeout)) {
    return;
  }

  // Exit deep-power-down and enable ADC3 voltage regulator.
  modify32(ADC3_BASE + ADC_CR, k_adcCrDeeppwd, 0u);
  modify32(ADC3_BASE + ADC_CR, 0u, k_adcCrAdvregen);
  Timing::usleep(20);

  // Single-ended calibration.
  modify32(ADC3_BASE + ADC_CR, k_adcCrAdcaldif, 0u);
  modify32(ADC3_BASE + ADC_CR, 0u, k_adcCrAdcal);
  if (!waitUntilClear(ADC3_BASE + ADC_CR, k_adcCrAdcal, k_timeout)) {
    return;
  }
  Timing::usleep(1);

  // 12-bit, single sequence of 2 conversions (CH0 = PC2_C, CH1 = PC3_C), 2.5 cycles, software trigger.
  write32(ADC3_BASE + ADC_IER, 0u);
  write32(ADC3_BASE + ADC_CFGR, 0u);
  write32(ADC3_BASE + ADC_CFGR2, 0u);
  write32(ADC3_BASE + ADC_SQR1, (1u << 0) | (0u << 6) | (1u << 12));
  write32(ADC3_BASE + ADC_SMPR1, 0u); // SMP0 = 0 (2.5 cycles), SMP1 = 0 (2.5 cycles)

  write32(ADC3_BASE + ADC_ISR, k_adcIsrAdrdy);
  modify32(ADC3_BASE + ADC_CR, 0u, k_adcCrAden);
  (void)waitUntilSet(ADC3_BASE + ADC_ISR, k_adcIsrAdrdy, k_timeout);
}

} // namespace

void init() {
  // Disable PA0 standby wake-up pin so PA0 operates normally as a keyboard row.
  modify32(PWR_BASE + PWR_WKUPEPR, k_pwrWkupEn1, 0u);
  write32(PWR_BASE + PWR_WKUPCR, k_pwrWkupC1);

  // Ensure GPIOA and GPIOC peripheral clocks are enabled.
  modify32(RCC_BASE + RCC_AHB4ENR, 0u, k_rccAhb4GpioaEn | k_rccAhb4GpiocEn);
  (void)read32(RCC_BASE + RCC_AHB4ENR);

  // Configure 9 row pins on GPIOA as open-drain outputs, released high.
  for (uint8_t i = 0; i < NumberOfRows; i++) {
    uint32_t pin = k_rowPins[i];
    write32(GPIOA_BASE + GPIO_BSRR, 1u << pin);
    setField(GPIOA_BASE, GPIO_OTYPER, pin, 1u, 1u);
    setField(GPIOA_BASE, GPIO_PUPDR, pin * 2u, 2u, 0u);
    setField(GPIOA_BASE, GPIO_MODER, pin * 2u, 2u, 1u);
  }

  s_revisedPcb = (Board::pcbVersion() >= 420u);

  // Configure 6 column pins on GPIOC as inputs with pull-up.
  const uint8_t * columns = columnPins();
  for (uint8_t i = 0; i < NumberOfColumns; i++) {
    uint32_t pin = columns[i];
    setField(GPIOC_BASE, GPIO_PUPDR, pin * 2u, 2u, 1u);
    setField(GPIOC_BASE, GPIO_MODER, pin * 2u, 2u, 0u);
  }

  if (!s_revisedPcb) {
    initLegacyADC();
  }
}

void shutdown() {
  // Put keyboard row and column pins into analog mode with no pull to minimize leakage.
  for (uint8_t i = 0; i < NumberOfRows; i++) {
    uint32_t pin = k_rowPins[i];
    setField(GPIOA_BASE, GPIO_MODER, pin * 2u, 2u, 3u);
    setField(GPIOA_BASE, GPIO_PUPDR, pin * 2u, 2u, 0u);
  }

  const uint8_t * columns = columnPins();
  for (uint8_t i = 0; i < NumberOfColumns; i++) {
    uint32_t pin = columns[i];
    setField(GPIOC_BASE, GPIO_MODER, pin * 2u, 2u, 3u);
    setField(GPIOC_BASE, GPIO_PUPDR, pin * 2u, 2u, 0u);
  }

  if (!s_revisedPcb && ((read32(RCC_BASE + RCC_AHB4ENR) & k_rccAhb4Adc3En) != 0u)) {
    if ((read32(ADC3_BASE + ADC_CR) & k_adcCrAdstart) != 0u) {
      modify32(ADC3_BASE + ADC_CR, 0u, k_adcCrAdstp);
      (void)waitUntilClear(ADC3_BASE + ADC_CR, k_adcCrAdstart, k_timeout);
    }
    if ((read32(ADC3_BASE + ADC_CR) & k_adcCrAden) != 0u) {
      modify32(ADC3_BASE + ADC_CR, 0u, k_adcCrAddis);
      (void)waitUntilClear(ADC3_BASE + ADC_CR, k_adcCrAden, k_timeout);
    }
    modify32(ADC3_BASE + ADC_CR, k_adcCrAdvregen, k_adcCrDeeppwd);
    modify32(RCC_BASE + RCC_AHB4ENR, k_rccAhb4Adc3En, 0u);
  }
}

void activateRow(uint8_t row) {
  if (row >= NumberOfRows) {
    return;
  }
  uint32_t rowBit = 1u << k_rowPins[row];
  uint32_t releaseOtherRows = k_allRowPinsMask & ~rowBit;
  // Atomically release all other rows high and drive the target row low.
  write32(GPIOA_BASE + GPIO_BSRR, releaseOtherRows | (rowBit << 16u));
  Timing::usleep(100);
}

bool columnIsActive(uint8_t column) {
  if (column >= NumberOfColumns) {
    return false;
  }
  uint32_t pin = columnPins()[column];
  return (read32(GPIOC_BASE + GPIO_IDR) & (1u << pin)) == 0u;
}

static uint64_t scanRaw() {
  const uint8_t * columns = columnPins();
  uint64_t state = 0;

  // Release all rows high before scanning.
  write32(GPIOA_BASE + GPIO_BSRR, k_allRowPinsMask);

  for (uint8_t row = 0; row < NumberOfRows; row++) {
    uint32_t rowPin = k_rowPins[row];
    write32(GPIOA_BASE + GPIO_BSRR, 1u << (rowPin + 16u));
    Timing::usleep(100);

    uint32_t input = read32(GPIOC_BASE + GPIO_IDR);
    uint64_t pressed = 0;
    for (uint8_t column = 0; column < NumberOfColumns; column++) {
      if ((input & (1u << columns[column])) == 0u) {
        pressed |= static_cast<uint64_t>(1u) << column;
      }
    }

    if (!s_revisedPcb) {
      uint16_t low[2] = {0xFFFFu, 0xFFFFu};
      uint16_t high[2] = {0u, 0u};
      bool lowOk = readAnalogColumns(low);
      // Temporarily drive the row push-pull high to distinguish pressed keys from floating pads.
      setField(GPIOA_BASE, GPIO_OTYPER, rowPin, 1u, 0u);
      write32(GPIOA_BASE + GPIO_BSRR, 1u << rowPin);
      Timing::usleep(5);
      bool highOk = readAnalogColumns(high);
      setField(GPIOA_BASE, GPIO_OTYPER, rowPin, 1u, 1u);

      pressed &= ~static_cast<uint64_t>(0x6u);
      if (lowOk && highOk) {
        for (uint8_t col = 0; col < 2; col++) {
          if (low[col] < 0x400u && high[col] >= 0xC00u) {
            pressed |= static_cast<uint64_t>(1u) << (col + 1u);
          }
        }
      }
    }

    state |= pressed << (row * NumberOfColumns);
    write32(GPIOA_BASE + GPIO_BSRR, 1u << rowPin);
  }

  return state & k_validKeysMask;
}

}
}
}

namespace Ion {
namespace Keyboard {

State scan() {
  return State(Ion::Device::Keyboard::scanRaw());
}

}
}
