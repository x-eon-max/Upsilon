#include <drivers/led.h>
#include <ion/led.h>
#include <ion/battery.h>
#include <ion/exam_mode.h>
#include <ion/usb.h>
#include <regs/stm32h725.h>

/* RGB LED driver for NumWorks N0120 (STM32H725).
 *
 * Uses TIM3 (0x40000400, kernel clock = HCLK = 270 MHz at 540 MHz CPU):
 *   CH1 -> PB4 (AF2) Red
 *   CH2 -> PB5 (AF2) Green
 *   CH3 -> PC8 (AF2) Blue
 *
 * Driven in PWM Mode 2 (active-high, compare = period - on_ticks), matching
 * LibreCalc. When the LED is off (KDColorBlack), TIM3 is stopped and all three
 * pins are placed in Analog mode to minimize power consumption.
 */

namespace Ion {
namespace Device {
namespace LED {

namespace {

struct LEDPin {
  uint32_t port;
  uint32_t pin;
};

constexpr LEDPin k_rgbPins[3] = {
  {H725::GPIOB_BASE, 4u}, // Red   (TIM3_CH1, AF2)
  {H725::GPIOB_BASE, 5u}, // Green (TIM3_CH2, AF2)
  {H725::GPIOC_BASE, 8u}, // Blue  (TIM3_CH3, AF2)
};

constexpr uint32_t k_rccAhb4GpioBCEn = (1u << 1) | (1u << 2); // GPIOBEN | GPIOCEN
constexpr uint32_t k_rccApb1lTim3En  = (1u << 1);             // TIM3EN
constexpr uint32_t k_rccApb1lTim3Rst = (1u << 1);             // TIM3RST

// TIM3 kernel clock = 2 * PCLK1 = HCLK = 270 MHz (CPU 540 MHz / 2)
// 255 PWM steps at ~1.137 kHz for ultra-smooth LED breathing & color cycling
constexpr uint32_t k_tim3ClockHz  = 270000000u;
constexpr uint32_t k_pwmPeriod    = 255u;
constexpr uint32_t k_pwmPrescaler = 930u;

// TIM3_CCMR1: OC1M = PWM Mode 2 (7), OC1PE = 1, OC2M = PWM Mode 2 (7), OC2PE = 1
constexpr uint32_t k_ccmr1Pwm2 = (7u << 4) | (1u << 3) | (7u << 12) | (1u << 11);
// TIM3_CCMR2: OC3M = PWM Mode 2 (7), OC3PE = 1
constexpr uint32_t k_ccmr2Pwm2 = (7u << 4) | (1u << 3);
// TIM3_CCER: CC1E | CC2E | CC3E
constexpr uint32_t k_ccerAll   = (1u << 0) | (1u << 4) | (1u << 8);
// TIM3_CR1: ARPE | CEN
constexpr uint32_t k_cr1Enable = (1u << 7) | (1u << 0);

bool sInitialized = false;
bool sEnabled = false;
uint32_t sCurrentPsc = k_pwmPrescaler;
uint32_t sCurrentArr = k_pwmPeriod - 1u;

static void setPinsMode(uint32_t mode) {
  for (const LEDPin & p : k_rgbPins) {
    H725::setField(p.port, H725::GPIO_MODER, p.pin * 2u, 2u, mode);
  }
}

static uint32_t dutyToCompare(float duty, uint32_t periodTicks) {
  if (duty <= 0.0f) {
    return periodTicks;
  }
  if (duty >= 1.0f) {
    return 0u;
  }
  uint32_t onTicks = static_cast<uint32_t>(duty * static_cast<float>(periodTicks) + 0.5f);
  return (onTicks >= periodTicks) ? 0u : (periodTicks - onTicks);
}

} // anonymous namespace

void init() {
  if (sInitialized && sEnabled) {
    // Preserve active LED state (e.g. exam mode blinking across suspend loop)
    H725::modify32(H725::RCC_BASE + H725::RCC_AHB4ENR, 0, k_rccAhb4GpioBCEn);
    H725::modify32(H725::RCC_BASE + H725::RCC_APB1LENR, 0, k_rccApb1lTim3En);
    (void)H725::read32(H725::RCC_BASE + H725::RCC_APB1LENR);
    return;
  }
  initGPIO();
  initTimer();
  sInitialized = true;
}

void shutdown() {
  shutdownTimer();
  shutdownGPIO();
  sInitialized = false;
  sEnabled = false;
}

void initGPIO() {
  H725::modify32(H725::RCC_BASE + H725::RCC_AHB4ENR, 0, k_rccAhb4GpioBCEn);
  (void)H725::read32(H725::RCC_BASE + H725::RCC_AHB4ENR);

  // Configure PB4, PB5, PC8 for AF2 (TIM3), push-pull, low speed, no pull,
  // starting in Analog mode until a non-black color is requested.
  for (const LEDPin & p : k_rgbPins) {
    H725::setField(p.port, H725::GPIO_OTYPER, p.pin, 1u, 0u);
    H725::setField(p.port, H725::GPIO_OSPEEDR, p.pin * 2u, 2u, 0u);
    H725::setField(p.port, H725::GPIO_PUPDR, p.pin * 2u, 2u, 0u);
    H725::setAlternateFunction(p.port, p.pin, 2u);
    H725::setField(p.port, H725::GPIO_MODER, p.pin * 2u, 2u, 3u); // Analog
  }
}

void shutdownGPIO() {
  if ((H725::read32(H725::RCC_BASE + H725::RCC_AHB4ENR) & k_rccAhb4GpioBCEn) == k_rccAhb4GpioBCEn) {
    for (const LEDPin & p : k_rgbPins) {
      H725::setField(p.port, H725::GPIO_MODER, p.pin * 2u, 2u, 3u); // Analog
      H725::setField(p.port, H725::GPIO_PUPDR, p.pin * 2u, 2u, 0u); // No pull
    }
  }
}

void initTimer() {
  H725::modify32(H725::RCC_BASE + H725::RCC_APB1LENR, 0, k_rccApb1lTim3En);
  (void)H725::read32(H725::RCC_BASE + H725::RCC_APB1LENR);

  // Reset TIM3 to a known state
  H725::modify32(H725::RCC_BASE + H725::RCC_APB1LRSTR, 0, k_rccApb1lTim3Rst);
  H725::modify32(H725::RCC_BASE + H725::RCC_APB1LRSTR, k_rccApb1lTim3Rst, 0);

  sCurrentPsc = k_pwmPrescaler;
  sCurrentArr = k_pwmPeriod - 1u;

  H725::write32(H725::TIM3_BASE + H725::TIM_PSC, sCurrentPsc);
  H725::write32(H725::TIM3_BASE + H725::TIM_ARR, sCurrentArr);
  H725::write32(H725::TIM3_BASE + H725::TIM_CCMR1, k_ccmr1Pwm2);
  H725::write32(H725::TIM3_BASE + H725::TIM_CCMR2, k_ccmr2Pwm2);
  H725::write32(H725::TIM3_BASE + H725::TIM_CCR1, k_pwmPeriod);
  H725::write32(H725::TIM3_BASE + H725::TIM_CCR2, k_pwmPeriod);
  H725::write32(H725::TIM3_BASE + H725::TIM_CCR3, k_pwmPeriod);
  H725::write32(H725::TIM3_BASE + H725::TIM_EGR, 1u); // UG
  H725::write32(H725::TIM3_BASE + H725::TIM_SR, 0u);
  H725::write32(H725::TIM3_BASE + H725::TIM_CCER, 0u);
  H725::write32(H725::TIM3_BASE + H725::TIM_CR1, 0u);
  sEnabled = false;
}

void shutdownTimer() {
  if ((H725::read32(H725::RCC_BASE + H725::RCC_APB1LENR) & k_rccApb1lTim3En) != 0) {
    H725::write32(H725::TIM3_BASE + H725::TIM_CCER, 0u);
    H725::write32(H725::TIM3_BASE + H725::TIM_CR1, 0u);
  }
  sEnabled = false;
}

void setPeriodAndDutyCycles(Mode mode, float dutyCycleRed, float dutyCycleGreen, float dutyCycleBlue, uint16_t period) {
  if (!sInitialized) {
    init();
  }

  if (dutyCycleRed <= 0.0f && dutyCycleGreen <= 0.0f && dutyCycleBlue <= 0.0f) {
    if (sEnabled) {
      H725::write32(H725::TIM3_BASE + H725::TIM_CCER, 0u);
      H725::write32(H725::TIM3_BASE + H725::TIM_CR1, 0u);
      setPinsMode(3u); // Analog
      sEnabled = false;
    }
    return;
  }

  uint32_t psc = k_pwmPrescaler;
  uint32_t periodTicks = k_pwmPeriod;

  if (mode == Mode::Blink) {
    uint32_t periodMs = (period == 0) ? 1u : static_cast<uint32_t>(period);
    if (periodMs <= 6553u) {
      // 10 kHz timer clock (10 ticks per ms)
      psc = k_tim3ClockHz / 10000u - 1u;
      periodTicks = periodMs * 10u;
    } else {
      // 5 kHz timer clock (5 ticks per ms), capped at 16-bit ARR
      psc = k_tim3ClockHz / 5000u - 1u;
      periodTicks = periodMs * 5u;
      if (periodTicks > 65535u) {
        periodTicks = 65535u;
      }
    }
  }

  uint32_t arr = periodTicks - 1u;
  bool timingChanged = (psc != sCurrentPsc) || (arr != sCurrentArr);

  H725::write32(H725::TIM3_BASE + H725::TIM_CCR1, dutyToCompare(dutyCycleRed, periodTicks));
  H725::write32(H725::TIM3_BASE + H725::TIM_CCR2, dutyToCompare(dutyCycleGreen, periodTicks));
  H725::write32(H725::TIM3_BASE + H725::TIM_CCR3, dutyToCompare(dutyCycleBlue, periodTicks));

  if (timingChanged || !sEnabled) {
    H725::write32(H725::TIM3_BASE + H725::TIM_PSC, psc);
    H725::write32(H725::TIM3_BASE + H725::TIM_ARR, arr);
    H725::write32(H725::TIM3_BASE + H725::TIM_EGR, 1u); // Load PSC/ARR immediately
    H725::write32(H725::TIM3_BASE + H725::TIM_SR, 0u);
    sCurrentPsc = psc;
    sCurrentArr = arr;
  }

  if (!sEnabled) {
    setPinsMode(2u); // Alternate Function (AF2 -> TIM3)
    H725::write32(H725::TIM3_BASE + H725::TIM_CCER, k_ccerAll);
    H725::write32(H725::TIM3_BASE + H725::TIM_CR1, k_cr1Enable);
    sEnabled = true;
  }
}

}
}
}

namespace Ion {
namespace LED {

using namespace Device::LED;

static KDColor sLedColor = KDColorBlack;

KDColor getColor() {
  return sLedColor;
}

void setColor(KDColor c) {
  sLedColor = c;

  uint16_t raw = static_cast<uint16_t>(c);
  float r = static_cast<float>((raw >> 11) & 0x1Fu) / 31.0f;
  float g = static_cast<float>((raw >> 5) & 0x3Fu) / 63.0f;
  float b = static_cast<float>(raw & 0x1Fu) / 31.0f;

  setPeriodAndDutyCycles(Mode::PWM, r, g, b);
}

void setBlinking(uint16_t periodInMilliseconds, float dutyCycle) {
  /* Project the current color onto 3 channels (on/off) and blink at the
   * requested period and duty cycle. */
  setPeriodAndDutyCycles(
    Mode::Blink,
    sLedColor.red() > 0 ? dutyCycle : 0.0f,
    sLedColor.green() > 0 ? dutyCycle : 0.0f,
    sLedColor.blue() > 0 ? dutyCycle : 0.0f,
    periodInMilliseconds
  );
}

KDColor updateColorWithPlugAndCharge() {
  KDColor ledColor = getColor();
  if (ExamMode::FetchExamMode() == 0) {
    if (USB::isPlugged()) {
      ledColor = Battery::isCharging() ? KDColorOrange : KDColorGreen;
    } else {
      ledColor = KDColorBlack;
    }
    setColor(ledColor);
  }
  return ledColor;
}

}
}
