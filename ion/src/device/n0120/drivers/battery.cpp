#include <drivers/battery.h>
#include <ion/battery.h>
#include <ion/timing.h>
#include <regs/stm32h725.h>

namespace {

using namespace Ion::Device::H725;

constexpr uint32_t k_timeout            = 1000000u;
constexpr uint32_t k_calibrationTimeout = 32u * k_timeout;

// Pin assignments (NumWorks N0120)
constexpr uint32_t k_chargingPin        = 10u; // PC10, active-low input with pull-up
constexpr uint32_t k_voltagePin         = 0u;  // PB0, analog input (ADC1 channel 9)
constexpr uint32_t k_adcChannel         = 9u;

// RCC bit masks
constexpr uint32_t k_rccCrCsiOn         = 1u << 7;
constexpr uint32_t k_rccCrCsiRdy        = 1u << 8;
constexpr uint32_t k_rccAhb1Adc12En     = 1u << 5;
constexpr uint32_t k_rccAhb4GpiobEn     = 1u << 1;
constexpr uint32_t k_rccAhb4GpiocEn     = 1u << 2;
constexpr uint32_t k_rccApb4SyscfgEn    = 1u << 1;
constexpr uint32_t k_rccApb4VrefEn      = 1u << 15;

// VREFBUF_CSR bit masks
constexpr uint32_t k_vrefbufCsrEnvr     = 1u << 0;
constexpr uint32_t k_vrefbufCsrVrr      = 1u << 3;

// ADC1_ISR bit masks (16-bit ADC1 on STM32H725)
constexpr uint32_t k_adcIsrAdrdy        = 1u << 0;
constexpr uint32_t k_adcIsrEoc          = 1u << 2;
constexpr uint32_t k_adcIsrEos          = 1u << 3;
constexpr uint32_t k_adcIsrOvr          = 1u << 4;
constexpr uint32_t k_adcIsrLdordy       = 1u << 12;

// ADC1_CR bit masks (16-bit ADC1 on STM32H725)
constexpr uint32_t k_adcCrAden          = 1u << 0;
constexpr uint32_t k_adcCrAddis         = 1u << 1;
constexpr uint32_t k_adcCrAdstart       = 1u << 2;
constexpr uint32_t k_adcCrAdstp         = 1u << 4;
constexpr uint32_t k_adcCrBoostMask     = 3u << 8;
constexpr uint32_t k_adcCrAdcallin      = 1u << 16;
constexpr uint32_t k_adcCrAdvregen      = 1u << 28;
constexpr uint32_t k_adcCrDeeppwd       = 1u << 29;
constexpr uint32_t k_adcCrAdcaldif      = 1u << 30;
constexpr uint32_t k_adcCrAdcal         = 1u << 31;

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

} // namespace

namespace Ion {
namespace Battery {

bool isCharging() {
  return (read32(GPIOC_BASE + GPIO_IDR) & (1u << k_chargingPin)) == 0u;
}

Charge level() {
  static Charge previousLevel = Charge::FULL;

  // Get the current voltage
  float currentVoltage = voltage();

  constexpr static int numberOfChargeStates = 4;
  constexpr static int numberOfThresholds = numberOfChargeStates - 1;
  constexpr float hysteresis = 0.04f;
  const float thresholds[numberOfThresholds] = {3.6f + hysteresis, 3.7f, 3.8f}; // We do not want to lower the threshold for empty battery, so we add the hysteresis to it
  int nextLevel = -1;
  for (int i = 0; i < numberOfThresholds; i++) {
    if (currentVoltage < thresholds[i] + hysteresis * (i < (int)previousLevel ? -1.0f : 1.0f)) {
      nextLevel = i;
      break;
    }
  }
  if (nextLevel < 0) {
    nextLevel = (int)Charge::FULL;
  }
  previousLevel = (Charge)nextLevel;
  return previousLevel;
}

float voltage() {
  if ((read32(RCC_BASE + RCC_AHB1ENR) & k_rccAhb1Adc12En) == 0u) {
    return 0.0f;
  }
  uint32_t cr = read32(ADC1_BASE + ADC_CR);
  if ((cr & k_adcCrAden) == 0u) {
    return 0.0f;
  }
  if ((cr & k_adcCrAdstart) != 0u) {
    if (!waitUntilClear(ADC1_BASE + ADC_CR, k_adcCrAdstart, k_timeout)) {
      return 0.0f;
    }
  }

  write32(ADC1_BASE + ADC_ISR, k_adcIsrEoc | k_adcIsrEos | k_adcIsrOvr);
  modify32(ADC1_BASE + ADC_CR, 0u, k_adcCrAdstart);
  if (!waitUntilSet(ADC1_BASE + ADC_ISR, k_adcIsrEoc, k_timeout)) {
    return 0.0f;
  }

  uint32_t dr = read32(ADC1_BASE + ADC_DR) & 0xFFFFu;
  // 2.5 V internal reference (VREFBUF) and 2:1 battery voltage divider, 16-bit ADC.
  return static_cast<float>(dr) * 5.0f / 65535.0f;
}

}
}

namespace Ion {
namespace Device {
namespace Battery {

void initGPIO() {
  modify32(RCC_BASE + RCC_AHB4ENR, 0u, k_rccAhb4GpiocEn);
  (void)read32(RCC_BASE + RCC_AHB4ENR);

  // PC10: active-low battery charging indicator, input with pull-up.
  setField(GPIOC_BASE, GPIO_MODER, k_chargingPin * 2u, 2u, 0u);
  setField(GPIOC_BASE, GPIO_PUPDR, k_chargingPin * 2u, 2u, 1u);
}

void initADC() {
  modify32(RCC_BASE + RCC_AHB4ENR, 0u, k_rccAhb4GpiobEn);
  (void)read32(RCC_BASE + RCC_AHB4ENR);
  modify32(RCC_BASE + RCC_APB4ENR, 0u, k_rccApb4SyscfgEn | k_rccApb4VrefEn);
  (void)read32(RCC_BASE + RCC_APB4ENR);
  modify32(RCC_BASE + RCC_AHB1ENR, 0u, k_rccAhb1Adc12En);
  (void)read32(RCC_BASE + RCC_AHB1ENR);

  // PB0: battery voltage divider input, analog mode, no pull.
  setField(GPIOB_BASE, GPIO_MODER, k_voltagePin * 2u, 2u, 3u);
  setField(GPIOB_BASE, GPIO_PUPDR, k_voltagePin * 2u, 2u, 0u);

  // Bootloader / LibreCalc may have already calibrated and enabled ADC1.
  if ((read32(ADC1_BASE + ADC_CR) & k_adcCrAden) != 0u) {
    (void)Ion::Battery::voltage();
    return;
  }

  // Use the fixed 4 MHz CSI clock (CKPERSEL = CSI, ADCSEL = per_ck, CCR = 0).
  modify32(RCC_BASE + RCC_CR, 0u, k_rccCrCsiOn);
  if (!waitUntilSet(RCC_BASE + RCC_CR, k_rccCrCsiRdy, k_timeout)) {
    return;
  }
  setField(RCC_BASE, RCC_D1CCIPR, 28u, 2u, 1u);
  setField(RCC_BASE, RCC_D3CCIPR, 16u, 2u, 2u);
  write32(ADC12_COMMON_BASE + ADC_CCR, 0u);

  // Enable internal 2.5 V reference buffer (ENVR = 1, HIZ = 0, VRS = 0).
  write32(VREFBUF_BASE + VREFBUF_CSR, k_vrefbufCsrEnvr);
  if (!waitUntilSet(VREFBUF_BASE + VREFBUF_CSR, k_vrefbufCsrVrr, k_timeout)) {
    return;
  }

  // Power up ADC1 voltage regulator with BOOST = 0 (<= 6.25 MHz).
  modify32(ADC1_BASE + ADC_CR, k_adcCrDeeppwd, 0u);
  modify32(ADC1_BASE + ADC_CR, k_adcCrBoostMask, k_adcCrAdvregen);
  if (!waitUntilSet(ADC1_BASE + ADC_ISR, k_adcIsrLdordy, k_timeout)) {
    return;
  }

  // Calibrate single-ended (with linearity calibration) and differential modes.
  for (int step = 0; step < 2; step++) {
    bool differential = (step == 1);
    uint32_t clearMask = k_adcCrAdcaldif | k_adcCrAdcallin;
    uint32_t setMask = differential ? k_adcCrAdcaldif : k_adcCrAdcallin;
    modify32(ADC1_BASE + ADC_CR, clearMask, setMask);
    modify32(ADC1_BASE + ADC_CR, 0u, k_adcCrAdcal);
    // Linearity calibration can take ~165,010 ADC cycles (~42 ms at 4 MHz).
    if (!waitUntilClear(ADC1_BASE + ADC_CR, k_adcCrAdcal, k_calibrationTimeout)) {
      return;
    }
  }
  // Allow at least 4 ADC clock cycles after calibration before setting ADEN.
  Timing::usleep(1);

  // 16-bit resolution, single conversion, channel 9, 810.5 cycles sampling time.
  write32(ADC1_BASE + ADC_IER, 0u);
  write32(ADC1_BASE + ADC_CFGR, 0u);
  modify32(ADC1_BASE + ADC_PCSEL, 0u, 1u << k_adcChannel);
  setField(ADC1_BASE, ADC_SMPR1, k_adcChannel * 3u, 3u, 7u);
  write32(ADC1_BASE + ADC_SQR1, k_adcChannel << 6u);

  write32(ADC1_BASE + ADC_ISR, k_adcIsrAdrdy);
  modify32(ADC1_BASE + ADC_CR, 0u, k_adcCrAden);
  if (!waitUntilSet(ADC1_BASE + ADC_ISR, k_adcIsrAdrdy, k_timeout)) {
    return;
  }

  (void)Ion::Battery::voltage();
}

void init() {
  initGPIO();
  initADC();
}

void shutdown() {
  if ((read32(RCC_BASE + RCC_AHB4ENR) & k_rccAhb4GpiocEn) != 0u) {
    setField(GPIOC_BASE, GPIO_MODER, k_chargingPin * 2u, 2u, 3u);
    setField(GPIOC_BASE, GPIO_PUPDR, k_chargingPin * 2u, 2u, 0u);
  }
  if ((read32(RCC_BASE + RCC_AHB4ENR) & k_rccAhb4GpiobEn) != 0u) {
    setField(GPIOB_BASE, GPIO_MODER, k_voltagePin * 2u, 2u, 3u);
    setField(GPIOB_BASE, GPIO_PUPDR, k_voltagePin * 2u, 2u, 0u);
  }

  if ((read32(RCC_BASE + RCC_AHB1ENR) & k_rccAhb1Adc12En) != 0u) {
    if ((read32(ADC1_BASE + ADC_CR) & k_adcCrAdstart) != 0u) {
      modify32(ADC1_BASE + ADC_CR, 0u, k_adcCrAdstp);
      (void)waitUntilClear(ADC1_BASE + ADC_CR, k_adcCrAdstart, k_timeout);
    }
    if ((read32(ADC1_BASE + ADC_CR) & k_adcCrAden) != 0u) {
      modify32(ADC1_BASE + ADC_CR, 0u, k_adcCrAddis);
      (void)waitUntilClear(ADC1_BASE + ADC_CR, k_adcCrAden, k_timeout);
    }
    modify32(ADC1_BASE + ADC_CR, k_adcCrAdvregen, k_adcCrDeeppwd);
    modify32(RCC_BASE + RCC_AHB1ENR, k_rccAhb1Adc12En, 0u);
  }
}

}
}
}
