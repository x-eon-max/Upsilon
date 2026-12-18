#include <ion/battery.h>
#include <ion/keyboard.h>
#include <ion/led.h>
#include <ion/power.h>
#include <ion/rtc.h>
#include <ion/timing.h>
#include <ion/usb.h>
#include <drivers/battery.h>
#include <drivers/board.h>
#include <drivers/events_keyboard_platform.h>
#include <drivers/keyboard.h>
#include <drivers/led.h>
#include <drivers/power.h>
#include <drivers/reset.h>
#include <drivers/trampoline.h>
#include <drivers/usb.h>
#include <drivers/wakeup.h>
#include <regs/regs.h>

namespace Ion {
namespace Device {
namespace Power {

void standbyConfiguration();
uint32_t lastWakeUpPending();

}
}
}

namespace Ion {
namespace Power {

void suspend(bool checkIfOnOffKeyReleased) {
  bool isLEDActive = Ion::LED::getColor() != KDColorBlack;
  bool plugged = USB::isPlugged();

  if (checkIfOnOffKeyReleased) {
    Device::Power::waitUntilOnOffKeyReleased();
  }

  /* First, shutdown all peripherals except LED. Indeed, the charging pin state
   * might change when we shutdown peripherals that draw current. */
  Device::Board::shutdownPeripherals(true);

  while (1) {
    // Update LED color according to plug and charge state
    Device::Battery::initGPIO();
    Device::USB::initGPIO();
    Device::LED::init();
    isLEDActive = LED::updateColorWithPlugAndCharge() != KDColorBlack;

    bool stayInSleep = isLEDActive || Ion::RTC::mode() == Ion::RTC::Mode::HSE;

    // Configure low-power mode
    if (stayInSleep) {
      Device::Power::sleepConfiguration();
    } else {
      Device::Power::stopConfiguration();
    }

    // Shutdown all peripherals (except LED if active)
    Device::Board::shutdownPeripherals(isLEDActive);

    /* Wake up on:
     * - Power key (PA0, EXTI0)
     * - Plug/Unplug USB (PA9, EXTI9)
     * - Stop charging (PC10, EXTI10) */
    Device::Power::configWakeUp();

    Device::Power::internalFlashSuspend(stayInSleep);

    bool wokeByOnOff = (Device::Power::lastWakeUpPending() & (1u << 0)) != 0u;

    // Check power key
    Device::Keyboard::init();
    Keyboard::State scan = Keyboard::scan();
    Ion::Keyboard::State OnlyOnOffKeyDown = Keyboard::State(Keyboard::Key::OnOff);

    // Check plugging state
    Device::USB::initGPIO();
    if (wokeByOnOff || scan == OnlyOnOffKeyDown || (!plugged && USB::isPlugged())) {
      // Wake up
      break;
    } else {
      /* The wake up event can be an unplug event or a battery charging event.
       * In both cases, we want to update static observed states like
       * sLastUSBPlugged or sLastBatteryCharging. */
      Events::getPlatformEvent();
    }
    plugged = USB::isPlugged();
  }

  // Reset normal frequency and restore all peripherals (including LCD & backlight)
  Device::Board::setStandardFrequency(Device::Board::Frequency::High);
  Device::Board::initPeripherals(true);
  // Wait until the wake-up On/Off press is released so Upsilon doesn't immediately re-suspend
  Device::Power::waitUntilOnOffKeyReleased();
  // Update LED according to plug and charge state
  LED::updateColorWithPlugAndCharge();
  /* If the USB has been unplugged while sleeping, the USB should have been
   * soft disabled but as part of the USB peripheral was asleep, this could
   * not be done before. */
  if (USB::isPlugged()) {
    USB::disable();
  }
}

void standby() {
  Device::Power::waitUntilOnOffKeyReleased();
  Device::Board::shutdownPeripherals();
  Device::Power::standbyConfiguration();
  Device::Power::internalFlashStandby();
}

}
}

namespace Ion {
namespace Device {
namespace Power {

using namespace Device::Regs;

namespace {

constexpr uint32_t k_pwrCr1Lpds   = 1u << 0;
constexpr uint32_t k_pwrCpucrPdds = (1u << 0) | (1u << 1) | (1u << 2); // PDDS_D1 | PDDS_D2 | PDDS_D3
constexpr uint32_t k_pwrCpucrCssf = 1u << 9;
constexpr uint32_t k_extiWakeMask = (1u << 0) | (1u << 9) | (1u << 10);

uint32_t s_lastWakeUpPending = 0u;

void clearWakeUpEXTI() {
  s_lastWakeUpPending = H725::read32(H725::EXTI_BASE + H725::EXTI_CPUPR1) & k_extiWakeMask;
  H725::modify32(H725::EXTI_BASE + H725::EXTI_CPUEMR1, k_extiWakeMask, 0u);
  H725::modify32(H725::EXTI_BASE + H725::EXTI_RTSR1, k_extiWakeMask, 0u);
  H725::modify32(H725::EXTI_BASE + H725::EXTI_FTSR1, k_extiWakeMask, 0u);
  H725::write32(H725::EXTI_BASE + H725::EXTI_CPUPR1, k_extiWakeMask);
}

} // namespace

uint32_t lastWakeUpPending() {
  return s_lastWakeUpPending;
}

void configWakeUp() {
  Device::WakeUp::onOnOffKeyDown();
  Device::WakeUp::onUSBPlugging();
  Device::WakeUp::onChargingEvent();
}

void waitUntilOnOffKeyReleased() {
  // Wait until power key is released to avoid waking immediately after suspend
  bool isPowerDown = true;
  while (isPowerDown) {
    Ion::Keyboard::State scan = Ion::Keyboard::scan();
    isPowerDown = scan.keyDown(Ion::Keyboard::Key::OnOff);
  }
  Ion::Timing::msleep(100);
}

void stopConfiguration() {
  // Clear PDDS_D1/D2/D3 (select Stop mode instead of Standby) and clear Stop/Standby flags
  H725::modify32(H725::PWR_BASE + H725::PWR_CPUCR, k_pwrCpucrPdds, k_pwrCpucrCssf);
  // Select SVOS3 (bits 15:14 = 3) with LPDS = 0, matching LibreCalc's N0120 Stop mode
  H725::modify32(H725::PWR_BASE + H725::PWR_CR1, (3u << 14) | k_pwrCr1Lpds, 3u << 14);
  // Disable Standby WKUP1 so PA0 acts purely as an EXTI0 wake-up line in Stop mode
  H725::modify32(H725::PWR_BASE + H725::PWR_WKUPEPR, 1u, 0u);
  H725::write32(H725::PWR_BASE + H725::PWR_WKUPCR, 1u);
  CORTEX.SCR()->setSLEEPDEEP(true);
}

void sleepConfiguration() {
  Device::Board::setStandardFrequency(Device::Board::Frequency::Low);
  Device::Board::setClockFrequency(Device::Board::standardFrequency());
  CORTEX.SCR()->setSLEEPDEEP(false);
}

void standbyConfiguration() {
  // Put keypad lines in analog mode with no pulls to avoid standby leakage / false wakeup
  Device::Keyboard::shutdown();

  // Select Standby for D1, D2, D3 domains and clear status flags
  H725::modify32(H725::PWR_BASE + H725::PWR_CPUCR, 0u, k_pwrCpucrPdds | k_pwrCpucrCssf);
  // Enable WKUP1 (PA0) rising edge with internal pull-down (WKUPEN1=1, WKUPPUPD1=2)
  H725::write32(H725::PWR_BASE + H725::PWR_WKUPEPR, 1u | (2u << 16));
  // Clear WKUP1 pending flag
  H725::write32(H725::PWR_BASE + H725::PWR_WKUPCR, 1u);

  CORTEX.SCR()->setSLEEPDEEP(true);
}

void enterLowPowerMode() {
  if (CORTEX.SCR()->getSLEEPDEEP()) {
    // Stop mode executes via LibreCalc's internal-flash trampoline so OCTOSPI1 can be safely stopped.
    (*reinterpret_cast<void (**)(void)>(Ion::Device::Trampoline::address(Ion::Device::Trampoline::Suspend)))();
    CORTEX.SCR()->setSLEEPDEEP(false);
  } else {
    // Sleep mode keeps PLL1 and TIM3 running so the LED continues blinking.
    asm volatile(
      "dsb sy \n"
      "sev    \n"
      "wfe    \n"
      "wfe    \n"
      ::: "memory"
    );
  }
}

void __attribute__((noinline)) internalFlashSuspend(bool isLEDActive) {
  Device::Board::shutdownClocks(isLEDActive);

  if (isLEDActive) {
    CORTEX.SCR()->setSLEEPDEEP(false);
  }
  Device::Power::enterLowPowerMode();

  Device::Board::initClocks();
  clearWakeUpEXTI();
}

void __attribute__((noinline)) internalFlashStandby() {
  Device::Board::shutdownClocks();
  // Ensure WKUP1 flag is clear immediately before entering Standby
  H725::write32(H725::PWR_BASE + H725::PWR_WKUPCR, 1u);
  asm volatile(
    "dsb sy \n"
    "sev    \n"
    "wfe    \n"
    "wfe    \n"
    ::: "memory"
  );
  Device::Reset::core();
}

}
}
}
