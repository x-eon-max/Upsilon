#include <drivers/backlight.h>
#include <ion/backlight.h>
#include <ion/timing.h>
#include <regs/stm32h725.h>

/* Backlight driver for NumWorks N0120 (STM32H725), controlling the RT9365
 * single-wire LED driver on PD3.
 *
 * The RT9365 supports 16 brightness levels (0..15):
 * - Driving EN (PD3) high for >= 50 us wakes the chip at full brightness (15).
 * - Each 20 us low / 20 us high pulse steps brightness down by 1, wrapping from
 *   0 back to 15.
 * - Driving EN low for >= 3 ms suspends the chip.
 *
 * Interrupts are masked during pulse trains so SysTick or other IRQs cannot
 * stretch a 20 us low pulse into a >= 3 ms shutdown pulse.
 */

namespace Ion {
namespace Backlight {

void setBrightness(uint8_t b) {
  Ion::Device::Backlight::setLevel(b >> 4);
}

uint8_t brightness() {
  return static_cast<uint8_t>(Ion::Device::Backlight::level() << 4);
}

void init() {
  Ion::Device::Backlight::init();
}

bool isInitialized() {
  return Ion::Device::Backlight::isInitialized();
}

void shutdown() {
  Ion::Device::Backlight::shutdown();
}

}
}

namespace Ion {
namespace Device {
namespace Backlight {

namespace {

constexpr uint32_t k_backlightPin = 3u; // PD3
constexpr uint32_t k_rccAhb4GpioDEn = (1u << 3);
constexpr uint8_t  k_maxLevel = 0x0Fu;
constexpr uint32_t k_wakeDurationUs = 50u;
constexpr uint32_t k_pulseDurationUs = 20u;
constexpr uint32_t k_suspendDurationMs = 3u;

uint8_t sLevel = k_maxLevel;

static inline uint32_t disableInterrupts() {
  uint32_t primask;
  asm volatile(
    "mrs %0, primask\n"
    "cpsid i\n"
    : "=r"(primask)
    :
    : "memory"
  );
  return primask;
}

static inline void restoreInterrupts(uint32_t primask) {
  asm volatile(
    "msr primask, %0\n"
    :
    : "r"(primask)
    : "memory"
  );
}

static inline void setPinHigh() {
  H725::write32(H725::GPIOD_BASE + H725::GPIO_BSRR, 1u << k_backlightPin);
}

static inline void setPinLow() {
  H725::write32(H725::GPIOD_BASE + H725::GPIO_BSRR, 1u << (k_backlightPin + 16u));
}

} // anonymous namespace

void init() {
  H725::modify32(H725::RCC_BASE + H725::RCC_AHB4ENR, 0, k_rccAhb4GpioDEn);
  (void)H725::read32(H725::RCC_BASE + H725::RCC_AHB4ENR);

  H725::setField(H725::GPIOD_BASE, H725::GPIO_OTYPER, k_backlightPin, 1u, 0u);       // Push-pull
  H725::setField(H725::GPIOD_BASE, H725::GPIO_OSPEEDR, k_backlightPin * 2u, 2u, 1u); // Medium speed
  H725::setField(H725::GPIOD_BASE, H725::GPIO_PUPDR, k_backlightPin * 2u, 2u, 0u);   // No pull
  H725::setField(H725::GPIOD_BASE, H725::GPIO_MODER, k_backlightPin * 2u, 2u, 1u);   // Output mode

  sLevel = k_maxLevel;
  resume();
}

bool isInitialized() {
  if ((H725::read32(H725::RCC_BASE + H725::RCC_AHB4ENR) & k_rccAhb4GpioDEn) == 0) {
    return false;
  }
  uint32_t mode = (H725::read32(H725::GPIOD_BASE + H725::GPIO_MODER) >> (k_backlightPin * 2u)) & 0x3u;
  return mode == 1u;
}

void shutdown() {
  if ((H725::read32(H725::RCC_BASE + H725::RCC_AHB4ENR) & k_rccAhb4GpioDEn) != 0) {
    setPinLow();
    H725::setField(H725::GPIOD_BASE, H725::GPIO_MODER, k_backlightPin * 2u, 2u, 3u); // Analog
    H725::setField(H725::GPIOD_BASE, H725::GPIO_PUPDR, k_backlightPin * 2u, 2u, 0u); // No pull
  }
}

void suspend() {
  setPinLow();
  Timing::msleep(k_suspendDurationMs);
}

void resume() {
  uint32_t primask = disableInterrupts();
  setPinHigh();
  Timing::usleep(k_wakeDurationUs);
  uint8_t targetLevel = sLevel;
  sLevel = k_maxLevel;
  setLevel(targetLevel);
  restoreInterrupts(primask);
}

void setLevel(uint8_t level) {
  if (level > k_maxLevel) {
    level = k_maxLevel;
  }
  // From sLevel = 12 to level 7 : 5 pulses
  // From sLevel = 5 to level 9 : 12 pulses (5 to 0, 1 to wrap to 15, 6 to 9)
  int pulses = static_cast<int>((sLevel + (k_maxLevel + 1u) - level) & k_maxLevel);
  sendPulses(pulses);
  sLevel = level;
}

uint8_t level() {
  return sLevel;
}

void sendPulses(int n) {
  if (n <= 0) {
    return;
  }
  uint32_t primask = disableInterrupts();
  for (int i = 0; i < n; i++) {
    setPinLow();
    Timing::usleep(k_pulseDurationUs);
    setPinHigh();
    Timing::usleep(k_pulseDurationUs);
  }
  restoreInterrupts(primask);
}

}
}
}
