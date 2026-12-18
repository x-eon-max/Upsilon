#include <ion/rtc.h>
#include <drivers/rtc.h>
#include <regs/regs.h>

namespace {

using namespace Ion::Device::H725;

constexpr int k_yearEpoch = 2000;
constexpr uint32_t k_rtcTimeout = 500000u;

// Default calendar date if uninitialized: 2026-01-01 (Thursday, WDU = 4)
// Using a non-zero year ensures RTC_ISR.INITS is set after initialization.
constexpr uint32_t k_defaultDR = 0x00268101u;

static inline uint32_t toBcd(int value) {
  return (static_cast<uint32_t>(value / 10) << 4) | static_cast<uint32_t>(value % 10);
}

static inline int fromBcd(uint32_t bcd) {
  return static_cast<int>(((bcd >> 4) & 0xFu) * 10u + (bcd & 0xFu));
}

static inline int clampInt(int value, int minValue, int maxValue) {
  if (value < minValue) {
    return minValue;
  }
  if (value > maxValue) {
    return maxValue;
  }
  return value;
}

static int dayOfWeek(int y, int m, int d) {
  static const int t[] = {0, 3, 2, 5, 0, 3, 5, 1, 4, 6, 2, 4};
  y -= (m < 3);
  return ((y + y / 4 - y / 100 + y / 400 + t[m - 1] + (d - 1)) % 7) + 1;
}

static void ensureRtcApbClock() {
  modify32(RCC_BASE + RCC_APB4ENR, 0, 1u << 16);
  (void)read32(RCC_BASE + RCC_APB4ENR);
}

static void setBackupDomainWriteEnable(bool enable) {
  if (enable) {
    modify32(PWR_BASE + PWR_CR1, 0, 1u << 8);
    for (uint32_t i = 0; i < k_rtcTimeout && (read32(PWR_BASE + PWR_CR1) & (1u << 8)) == 0; i++) {
    }
  } else {
    modify32(PWR_BASE + PWR_CR1, 1u << 8, 0);
  }
}

static void unlockRtcRegisters() {
  write32(RTC_BASE + RTC_WPR, 0xCAu);
  write32(RTC_BASE + RTC_WPR, 0x53u);
}

static void lockRtcRegisters() {
  write32(RTC_BASE + RTC_WPR, 0xFFu);
}

static void waitForShadowSync() {
  if ((read32(RTC_BASE + RTC_CR) & (1u << 5)) == 0) {
    // BYPSHAD == 0: wait for RSF (bit 5)
    for (uint32_t i = 0; i < k_rtcTimeout && (read32(RTC_BASE + RTC_ISR) & (1u << 5)) == 0; i++) {
    }
  }
}

}

namespace Ion {
namespace RTC {

Mode mode() {
  if ((read32(RCC_BASE + RCC_BDCR) & (1u << 15)) == 0) {
    return Mode::Disabled;
  }
  // N0120 has no HSE crystal; always report LSI when enabled.
  return Mode::LSI;
}

void setMode(Mode m) {
  bool wasEnabled = (mode() != Mode::Disabled);
  DateTime prevDateTime = dateTime();
  Ion::Device::RTC::init(m != Mode::Disabled, m == Mode::HSE);
  if (m != Mode::Disabled && wasEnabled) {
    setDateTime(prevDateTime);
  }
}

DateTime dateTime() {
  if (mode() == Mode::Disabled) {
    return DateTime { 0, 0, 0, 1, 1, k_yearEpoch, 6 };
  }

  ensureRtcApbClock();
  waitForShadowSync();

  // Reading RTC_TR locks the shadow registers; reading RTC_DR unlocks them.
  uint32_t tr = read32(RTC_BASE + RTC_TR);
  uint32_t dr = read32(RTC_BASE + RTC_DR);

  int sec = fromBcd(tr & 0x7Fu);
  int min = fromBcd((tr >> 8) & 0x7Fu);
  int hour = fromBcd((tr >> 16) & 0x3Fu);
  int mday = fromBcd(dr & 0x3Fu);
  int mon = fromBcd((dr >> 8) & 0x1Fu);
  int year = fromBcd((dr >> 16) & 0xFFu) + k_yearEpoch;
  uint32_t wdu = (dr >> 13) & 0x7u;
  int wday = (wdu > 0u) ? static_cast<int>(wdu - 1u) : 0;

  return DateTime { sec, min, hour, mday, mon, year, wday };
}

void setDateTime(DateTime dt) {
  if (mode() == Mode::Disabled) {
    return;
  }

  int sec = clampInt(dt.tm_sec, 0, 59);
  int min = clampInt(dt.tm_min, 0, 59);
  int hour = clampInt(dt.tm_hour, 0, 23);
  int mday = clampInt(dt.tm_mday, 1, 31);
  int mon = clampInt(dt.tm_mon, 1, 12);
  int year = clampInt(dt.tm_year, k_yearEpoch, k_yearEpoch + 99);
  int wdu = dayOfWeek(year, mon, mday);

  uint32_t tr = (toBcd(hour) << 16) | (toBcd(min) << 8) | toBcd(sec);
  uint32_t dr = (toBcd(year - k_yearEpoch) << 16) |
                (static_cast<uint32_t>(wdu) << 13) |
                (toBcd(mon) << 8) |
                toBcd(mday);

  ensureRtcApbClock();
  setBackupDomainWriteEnable(true);
  unlockRtcRegisters();

  // Enter initialization mode (INIT = bit 7) and wait for INITF (bit 6)
  modify32(RTC_BASE + RTC_ISR, 0, 1u << 7);
  for (uint32_t i = 0; i < k_rtcTimeout && (read32(RTC_BASE + RTC_ISR) & (1u << 6)) == 0; i++) {
  }

  // LSI 32 kHz -> 1 Hz (PREDIV_A = 127, PREDIV_S = 249)
  write32(RTC_BASE + RTC_PRER, 249u);
  write32(RTC_BASE + RTC_PRER, (127u << 16) | 249u);
  // 24-hour format (FMT = 0)
  modify32(RTC_BASE + RTC_CR, 1u << 6, 0);

  write32(RTC_BASE + RTC_TR, tr);
  write32(RTC_BASE + RTC_DR, dr);

  // Exit initialization mode (INIT = 0) and clear RSF (bit 5)
  modify32(RTC_BASE + RTC_ISR, (1u << 7) | (1u << 5), 0);
  waitForShadowSync();

  lockRtcRegisters();
  setBackupDomainWriteEnable(false);
}

}
}

namespace Ion {
namespace Device {
namespace RTC {

void init(bool enable, bool useHighPrecisionClock) {
  // N0120 has no HSE crystal; ignore useHighPrecisionClock and always use LSI.
  (void)useHighPrecisionClock;

  setBackupDomainWriteEnable(true);
  ensureRtcApbClock();

  if (!enable) {
    modify32(RCC_BASE + RCC_BDCR, 1u << 15, 0);
    setBackupDomainWriteEnable(false);
    return;
  }

  // Enable LSI (32 kHz) and wait for LSIRDY
  modify32(RCC_BASE + RCC_CSR, 0, 1u << 0);
  for (uint32_t i = 0; i < k_rtcTimeout && (read32(RCC_BASE + RCC_CSR) & (1u << 1)) == 0; i++) {
  }

  uint32_t bdcr = read32(RCC_BASE + RCC_BDCR);
  uint32_t rtcSel = (bdcr >> 8) & 0x3u;
  if (rtcSel != 0x2u) {
    if (rtcSel != 0x0u) {
      // RTCSEL can only be changed after a backup domain reset
      modify32(RCC_BASE + RCC_BDCR, 0, 1u << 16);
      (void)read32(RCC_BASE + RCC_BDCR);
      modify32(RCC_BASE + RCC_BDCR, 1u << 16, 0);
      setBackupDomainWriteEnable(true);
      modify32(RCC_BASE + RCC_CSR, 0, 1u << 0);
      for (uint32_t i = 0; i < k_rtcTimeout && (read32(RCC_BASE + RCC_CSR) & (1u << 1)) == 0; i++) {
      }
    }
    modify32(RCC_BASE + RCC_BDCR, 0x3u << 8, (0x2u << 8) | (1u << 15));
  } else if ((bdcr & (1u << 15)) == 0) {
    modify32(RCC_BASE + RCC_BDCR, 0, 1u << 15);
  }

  unlockRtcRegisters();

  // Preserve running calendar if already initialized (INITS = bit 4)
  if ((read32(RTC_BASE + RTC_ISR) & (1u << 4)) == 0) {
    modify32(RTC_BASE + RTC_ISR, 0, 1u << 7);
    for (uint32_t i = 0; i < k_rtcTimeout && (read32(RTC_BASE + RTC_ISR) & (1u << 6)) == 0; i++) {
    }

    write32(RTC_BASE + RTC_PRER, 249u);
    write32(RTC_BASE + RTC_PRER, (127u << 16) | 249u);
    modify32(RTC_BASE + RTC_CR, 1u << 6, 0);
    write32(RTC_BASE + RTC_TR, 0u);
    write32(RTC_BASE + RTC_DR, k_defaultDR);

    modify32(RTC_BASE + RTC_ISR, 1u << 7, 0);
  }

  // Clear RSF and wait for shadow register synchronization
  modify32(RTC_BASE + RTC_ISR, 1u << 5, 0);
  waitForShadowSync();

  lockRtcRegisters();
  setBackupDomainWriteEnable(false);
}

}
}
}
