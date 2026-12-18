#include <drivers/display.h>
#include <drivers/cache.h>
#include <ion/display.h>
#include <ion/timing.h>
#include <regs/stm32h725.h>

/* ST7789V LCD controller driver for NumWorks N0120 (STM32H725).
 * Interfaces over STM32H7 FMC Bank 1 (16-bit non-multiplexed SRAM, extended
 * timing mode A):
 *   CommandAddress = 0x60000000
 *   DataAddress    = 0x60020000
 */

namespace Ion {
namespace Display {

using namespace Device::Display;

void pushRect(KDRect r, const KDColor * pixels) {
  if (r.width() <= 0 || r.height() <= 0) {
    return;
  }
  setDrawingArea(r, Orientation::Landscape);
  pushPixels(pixels, static_cast<size_t>(r.width()) * static_cast<size_t>(r.height()));
}

void pushRectUniform(KDRect r, KDColor c) {
  if (r.width() <= 0 || r.height() <= 0) {
    return;
  }
  setDrawingArea(r, Orientation::Portrait);
  pushColor(c, static_cast<size_t>(r.width()) * static_cast<size_t>(r.height()));
}

void pullRect(KDRect r, KDColor * pixels) {
  if (r.width() <= 0 || r.height() <= 0) {
    return;
  }
  setDrawingArea(r, Orientation::Landscape);
  pullPixels(pixels, static_cast<size_t>(r.width()) * static_cast<size_t>(r.height()));
}

bool waitForVBlank() {
  /* Wait up to 50 ms for the tearing-effect signal on PB1 to transition from
   * low to high (start of panel refresh). */
  constexpr uint64_t timeoutDelta = 50;
  uint64_t startTime = Timing::millis();
  bool wasLow = false;

  while (Timing::millis() - startTime < timeoutDelta) {
    bool isHigh = (Device::H725::read32(Device::H725::GPIOB_BASE + Device::H725::GPIO_IDR) & (1u << 1)) != 0;
    if (!wasLow) {
      wasLow = !isHigh;
    } else if (isHigh) {
      return true;
    }
  }
  return false;
}

void POSTPushMulticolor(int rootNumberTiles, int tileSize) {
  for (int i = 0; i < rootNumberTiles; i++) {
    for (int j = 0; j < rootNumberTiles; j++) {
      uint16_t k = (i + j) % 16;
      uint16_t color = static_cast<uint16_t>(1u << k);
      setDrawingArea(KDRect(i * tileSize, j * tileSize, tileSize, tileSize), Orientation::Landscape);
      pushColorAndContraryPixels(color, tileSize * tileSize);
    }
  }
}

int displayUniformTilingSize10(KDColor c) {
  constexpr int stampHeight = 10;
  constexpr int stampWidth = 10;
  static_assert(Ion::Display::Width % stampWidth == 0, "Stamps must tesselate the display");
  static_assert(Ion::Display::Height % stampHeight == 0, "Stamps must tesselate the display");

  {
    KDColor stamp[stampWidth * stampHeight];
    for (int i = 0; i < stampWidth * stampHeight; i++) {
      stamp[i] = c;
    }

    for (int i = 0; i < Ion::Display::Width / stampWidth; i++) {
      for (int j = 0; j < Ion::Display::Height / stampHeight; j++) {
        Ion::Display::pushRect(KDRect(i * stampWidth, j * stampHeight, stampWidth, stampHeight), stamp);
      }
    }
  }

  int numberOfInvalidPixels = 0;
  constexpr int stampHeightPull = 80;
  constexpr int stampWidthPull = 80;
  KDColor stamp[stampWidthPull * stampHeightPull];

  for (int i = 0; i < Ion::Display::Width / stampWidthPull; i++) {
    for (int j = 0; j < Ion::Display::Height / stampHeightPull; j++) {
      for (int k = 0; k < stampWidthPull * stampHeightPull; k++) {
        stamp[k] = KDColorBlack;
      }
      Ion::Display::pullRect(KDRect(i * stampWidthPull, j * stampHeightPull, stampWidthPull, stampHeightPull), stamp);
      for (int k = 0; k < stampWidthPull * stampHeightPull; k++) {
        if (stamp[k] != c) {
          numberOfInvalidPixels++;
          break;
        }
      }
    }
  }

  return numberOfInvalidPixels;
}

int displayColoredTilingSize10() {
  /* Draw a tiled pattern:
   * On first pass, red / blue / red / blue...
   * On second pass, blue / green / blue / green...
   * On third pass, green / red / green / red...
   * And so on. */

  constexpr int stampSize = 10;
  constexpr int numberOfStamps = 3;
  static_assert(Ion::Display::Width % stampSize == 0, "Stamps must tesselate the display");
  static_assert(Ion::Display::Height % stampSize == 0, "Stamps must tesselate the display");

  KDColor stamps[numberOfStamps][stampSize * stampSize];
  constexpr KDColor colorForStamp[numberOfStamps] = {KDColorRed, KDColorBlue, KDColorGreen};
  for (int i = 0; i < numberOfStamps; i++) {
    KDColor c = colorForStamp[i];
    KDColor * stamp = stamps[i];
    for (int j = 0; j < stampSize * stampSize; j++) {
      stamp[j] = c;
    }
  }

  int numberOfHorizontalTiles = Ion::Display::Width / stampSize;
  int numberOfVerticalTiles = Ion::Display::Height / stampSize;

  constexpr int numberOfPasses = 150;
  int numberOfInvalidPixels = 0;

  constexpr int stampHeightPull = 1;
  constexpr int stampWidthPull = 1;
  KDColor resultStamp[stampWidthPull * stampHeightPull];

  for (int p = 0; p < numberOfPasses; p++) {
    int firstColorIndex = p % numberOfStamps;
    int secondColorIndex = (p + 1) % numberOfStamps;
    KDColor * firstStamp = stamps[firstColorIndex];
    KDColor * secondStamp = stamps[secondColorIndex];

    for (int j = 0; j < numberOfVerticalTiles; j++) {
      for (int i = 0; i < numberOfHorizontalTiles; i++) {
        KDRect tile(i * stampSize, j * stampSize, stampSize, stampSize);
        Ion::Display::pushRect(tile, (i + j) % 2 == 0 ? firstStamp : secondStamp);
      }
    }

    for (int j = 0; j < numberOfVerticalTiles; j++) {
      for (int i = 0; i < numberOfHorizontalTiles; i++) {
        KDRect tile((i + 1) * stampSize - stampWidthPull, (j + 1) * stampSize - stampHeightPull, stampWidthPull, stampHeightPull);
        Ion::Display::pullRect(tile, resultStamp);
        KDColor c = colorForStamp[(i + j) % 2 == 0 ? firstColorIndex : secondColorIndex];
        for (int k = 0; k < stampWidthPull * stampHeightPull; k++) {
          if (resultStamp[k] != c) {
            numberOfInvalidPixels++;
          }
        }
      }
    }
  }
  return numberOfInvalidPixels;
}

}
}

namespace Ion {
namespace Device {
namespace Display {

namespace {

struct FMCPinConfig {
  uint32_t port;
  uint32_t pin;
  uint32_t af;
};

constexpr FMCPinConfig k_fmcPins[] = {
  {H725::GPIOA_BASE, 4, 12},
  {H725::GPIOA_BASE, 5, 12},
  {H725::GPIOB_BASE, 14, 12},
  {H725::GPIOB_BASE, 15, 12},
  {H725::GPIOC_BASE, 0, 1},
  {H725::GPIOC_BASE, 7, 9},
  {H725::GPIOC_BASE, 12, 1},
  {H725::GPIOD_BASE, 0, 12},
  {H725::GPIOD_BASE, 1, 12},
  {H725::GPIOD_BASE, 2, 1},
  {H725::GPIOD_BASE, 4, 12},
  {H725::GPIOD_BASE, 5, 12},
  {H725::GPIOD_BASE, 8, 12},
  {H725::GPIOD_BASE, 9, 12},
  {H725::GPIOD_BASE, 10, 12},
  {H725::GPIOD_BASE, 11, 12},
  {H725::GPIOD_BASE, 14, 12},
  {H725::GPIOD_BASE, 15, 12},
  {H725::GPIOE_BASE, 7, 12},
  {H725::GPIOE_BASE, 8, 12},
};

constexpr uint32_t k_rccAhb4GpioAE = (1u << 0) | (1u << 1) | (1u << 2) | (1u << 3) | (1u << 4);
constexpr uint32_t k_rccAhb3FmcEn  = (1u << 12);

// ST7789V Gate Control register is 0xB7 (GCTRL), distinct from shared display.h's 0xE4.
constexpr Command k_gateControlB7 = static_cast<Command>(0xB7);

constexpr uint8_t k_gammaTables[7][14] = {
  {0xA2, 0x0A, 0x11, 0x0A, 0x0C, 0x1A, 0x34, 0x22, 0x4D, 0x28, 0x15, 0x13, 0x29, 0x2D},
  {0xF0, 0x09, 0x0F, 0x08, 0x07, 0x03, 0x28, 0x11, 0x3C, 0x17, 0x12, 0x11, 0x28, 0x2D},
  {0xF0, 0x0D, 0x12, 0x09, 0x08, 0x14, 0x2D, 0x22, 0x43, 0x38, 0x17, 0x19, 0x2C, 0x30},
  {0xF0, 0x09, 0x0D, 0x0A, 0x09, 0x05, 0x29, 0x43, 0x40, 0x39, 0x18, 0x16, 0x2E, 0x2E},
  {0xC4, 0x0C, 0x13, 0x0C, 0x0E, 0x3C, 0x36, 0x44, 0x4F, 0x3A, 0x17, 0x15, 0x2B, 0x2F},
  {0xF0, 0x02, 0x08, 0x06, 0x07, 0x06, 0x31, 0x43, 0x48, 0x36, 0x12, 0x12, 0x2B, 0x34},
  {0xF0, 0x08, 0x0C, 0x0B, 0x09, 0x23, 0x31, 0x33, 0x47, 0x37, 0x14, 0x14, 0x2C, 0x32},
};

static inline void send_data(uint16_t d) {
  *DataAddress = d;
}

static inline uint16_t receive_data() {
  return *DataAddress;
}

template<typename... Args>
static inline void send_data(uint16_t d, Args... other) {
  send_data(d);
  send_data(other...);
}

static inline void send_command(Command c) {
  *CommandAddress = c;
}

template<typename... Args>
static inline void send_command(Command c, Args... d) {
  send_command(c);
  send_data(d...);
}

static void send_long_command(Command c, int length, const uint8_t * data) {
  send_command(c);
  for (int i = 0; i < length; i++) {
    send_data(data[i]);
  }
}

} // anonymous namespace

void init() {
  initGPIO();
  initFSMC();
  initPanel();
}

void shutdown() {
  shutdownPanel();
  shutdownFSMC();
  shutdownGPIO();
}

void initGPIO() {
  // Enable GPIOA..GPIOE peripheral clocks
  H725::modify32(H725::RCC_BASE + H725::RCC_AHB4ENR, 0, k_rccAhb4GpioAE);
  (void)H725::read32(H725::RCC_BASE + H725::RCC_AHB4ENR);

  // Configure N0120 FMC pins: Medium speed (1), Alternate Function mode (2), push-pull, no pull
  for (const FMCPinConfig & p : k_fmcPins) {
    H725::setField(p.port, H725::GPIO_OTYPER, p.pin, 1u, 0u);
    H725::setField(p.port, H725::GPIO_PUPDR, p.pin * 2u, 2u, 0u);
    H725::setField(p.port, H725::GPIO_OSPEEDR, p.pin * 2u, 2u, 1u);
    H725::setField(p.port, H725::GPIO_MODER, p.pin * 2u, 2u, 2u);
    H725::setAlternateFunction(p.port, p.pin, p.af);
  }

  // Power / Reset / Extended command control pins (PE4, PE5, PC13) output high
  H725::setField(H725::GPIOE_BASE, H725::GPIO_OTYPER, 4u, 1u, 0u);
  H725::setField(H725::GPIOE_BASE, H725::GPIO_PUPDR, 4u * 2u, 2u, 0u);
  H725::setField(H725::GPIOE_BASE, H725::GPIO_MODER, 4u * 2u, 2u, 1u);

  H725::setField(H725::GPIOE_BASE, H725::GPIO_OTYPER, 5u, 1u, 0u);
  H725::setField(H725::GPIOE_BASE, H725::GPIO_PUPDR, 5u * 2u, 2u, 0u);
  H725::setField(H725::GPIOE_BASE, H725::GPIO_MODER, 5u * 2u, 2u, 1u);

  H725::setField(H725::GPIOC_BASE, H725::GPIO_OTYPER, 13u, 1u, 0u);
  H725::setField(H725::GPIOC_BASE, H725::GPIO_PUPDR, 13u * 2u, 2u, 0u);
  H725::setField(H725::GPIOC_BASE, H725::GPIO_MODER, 13u * 2u, 2u, 1u);

  H725::write32(H725::GPIOE_BASE + H725::GPIO_BSRR, (1u << 4) | (1u << 5));
  H725::write32(H725::GPIOC_BASE + H725::GPIO_BSRR, 1u << 13);

  // Tearing Effect pin (PB1): Medium speed, input, no pull
  H725::setField(H725::GPIOB_BASE, H725::GPIO_OSPEEDR, 1u * 2u, 2u, 1u);
  H725::setField(H725::GPIOB_BASE, H725::GPIO_MODER, 1u * 2u, 2u, 0u);
  H725::setField(H725::GPIOB_BASE, H725::GPIO_PUPDR, 1u * 2u, 2u, 0u);

  Timing::msleep(120);
}

void shutdownGPIO() {
  for (const FMCPinConfig & p : k_fmcPins) {
    H725::setField(p.port, H725::GPIO_OSPEEDR, p.pin * 2u, 2u, 0u);
    H725::setField(p.port, H725::GPIO_MODER, p.pin * 2u, 2u, 3u);
    H725::setField(p.port, H725::GPIO_PUPDR, p.pin * 2u, 2u, 0u);
  }

  // PE4, PE5, PC13 -> Analog, no pull
  H725::setField(H725::GPIOE_BASE, H725::GPIO_MODER, 4u * 2u, 2u, 3u);
  H725::setField(H725::GPIOE_BASE, H725::GPIO_PUPDR, 4u * 2u, 2u, 0u);
  H725::setField(H725::GPIOE_BASE, H725::GPIO_MODER, 5u * 2u, 2u, 3u);
  H725::setField(H725::GPIOE_BASE, H725::GPIO_PUPDR, 5u * 2u, 2u, 0u);
  H725::setField(H725::GPIOC_BASE, H725::GPIO_MODER, 13u * 2u, 2u, 3u);
  H725::setField(H725::GPIOC_BASE, H725::GPIO_PUPDR, 13u * 2u, 2u, 0u);

  // PB1 (Tearing Effect) -> Analog, low speed, no pull
  H725::setField(H725::GPIOB_BASE, H725::GPIO_OSPEEDR, 1u * 2u, 2u, 0u);
  H725::setField(H725::GPIOB_BASE, H725::GPIO_MODER, 1u * 2u, 2u, 3u);
  H725::setField(H725::GPIOB_BASE, H725::GPIO_PUPDR, 1u * 2u, 2u, 0u);
}

void initFSMC() {
  // Enable FMC peripheral clock
  H725::modify32(H725::RCC_BASE + H725::RCC_AHB3ENR, 0, k_rccAhb3FmcEn);
  (void)H725::read32(H725::RCC_BASE + H725::RCC_AHB3ENR);

  // Configure FMC Bank 1 (16-bit SRAM, WREN, EXTMOD) and read/write timings
  H725::write32(H725::FMC_BASE + H725::FMC_BCR1, 0x00005010u);
  H725::write32(H725::FMC_BASE + H725::FMC_BTR1, 0x0000430Fu);
  H725::write32(H725::FMC_BASE + H725::FMC_BWTR1, 0x00000606u);

  // Enable memory bank 1 (MBKEN) and FMC controller (FMCEN)
  H725::modify32(H725::FMC_BASE + H725::FMC_BCR1, 0, (1u << 0) | (1u << 31));
  Cache::dsb();
}

void shutdownFSMC() {
  if ((H725::read32(H725::RCC_BASE + H725::RCC_AHB3ENR) & k_rccAhb3FmcEn) != 0u) {
    H725::modify32(H725::FMC_BASE + H725::FMC_BCR1, (1u << 0) | (1u << 31), 0);
    Cache::dsb();
  }
}

void initPanel() {
  send_command(Command::Reset);
  Timing::msleep(5);

  send_command(Command::SleepOut);
  Timing::msleep(120);

  uint32_t panelId = panelIdentifier();

  send_command(Command::PixelFormatSet, 0x55);      // 16-bit RGB565
  send_command(Command::TearingEffectLineOn, 0x00); // V-Blanking information only
  send_command(Command::MemoryAccessControl, 0xA0);

  int voltageVariant = -1;
  uint8_t frameRate = 0x05;
  int posGammaIndex = -1;
  int negGammaIndex = -1;

  switch (panelId) {
    case 0x4E4101:
    case 0x4E4105:
    case 0x4E4106:
    case 0x4E4801:
      frameRate = 0x1E;
      posGammaIndex = 0;
      negGammaIndex = 0;
      break;
    case 0x4E4102:
      voltageVariant = 0;
      frameRate = 0x05;
      posGammaIndex = 1;
      negGammaIndex = 1;
      break;
    case 0x4E4601:
      frameRate = 0x05;
      posGammaIndex = 4;
      negGammaIndex = 4;
      break;
    case 0x4E4901:
    case 0x4E4902:
      voltageVariant = 1;
      frameRate = 0x0F;
      posGammaIndex = 5;
      negGammaIndex = 6;
      break;
    case 0x4E5401:
      voltageVariant = 0;
      frameRate = 0x05;
      posGammaIndex = 2;
      negGammaIndex = 3;
      break;
    default:
      frameRate = 0x05;
      break;
  }

  if (voltageVariant >= 0) {
    // Gate control (0xB7), VCOM (0xBB), and VRH (0xC3) per panel family
    static constexpr uint8_t voltages[2][3] = {
      {0x35, 0x3C, 0x10},
      {0x57, 0x1C, 0x0F},
    };
    static constexpr uint8_t porchConfig[5] = {0x0C, 0x0C, 0x00, 0x33, 0x33};
    send_long_command(Command::PorchSetting, 5, porchConfig);
    send_command(Command::LMCControl, 0x2C);
    send_command(Command::VDVVRHEnable, 0x01);
    send_command(Command::VDVSet, 0x20);
    send_command(Command::PowerControl1, 0xA4, 0xA1);
    send_command(k_gateControlB7, voltages[voltageVariant][0]);
    send_command(Command::VCOMSetting, voltages[voltageVariant][1]);
    send_command(Command::VRHSet, voltages[voltageVariant][2]);
  }

  send_command(Command::FrameRateControl, frameRate);

  if (posGammaIndex >= 0 && negGammaIndex >= 0) {
    send_long_command(Command::PositiveVoltageGammaControl, 14, k_gammaTables[posGammaIndex]);
    send_long_command(Command::NegativeVoltageGammaControl, 14, k_gammaTables[negGammaIndex]);
  }

  send_command(Command::DisplayInversionOn);
  send_command(Command::DisplayOn);
  Timing::msleep(20);
}

void shutdownPanel() {
  /* Guard against double-shutdown (e.g. inside Ion::Power::suspend()):
   * writing to 0x60000000 while FMC is disabled causes a BusFault on STM32H725. */
  if ((H725::read32(H725::RCC_BASE + H725::RCC_AHB3ENR) & k_rccAhb3FmcEn) == 0u) {
    return;
  }
  constexpr uint32_t k_fmcEnabledMask = (1u << 0) | (1u << 31); // MBKEN | FMCEN
  if ((H725::read32(H725::FMC_BASE + H725::FMC_BCR1) & k_fmcEnabledMask) != k_fmcEnabledMask) {
    return;
  }
  send_command(Command::DisplayOff);
  send_command(Command::SleepIn);
  Timing::msleep(5);
}

void setDrawingArea(KDRect r, Orientation o) {
  uint16_t x_start, x_end, y_start, y_end;

  if (o == Orientation::Landscape) {
    send_command(Command::MemoryAccessControl, 0xA0);
    x_start = static_cast<uint16_t>(r.x());
    x_end = static_cast<uint16_t>(r.x() + r.width() - 1);
    y_start = static_cast<uint16_t>(r.y());
    y_end = static_cast<uint16_t>(r.y() + r.height() - 1);
  } else {
    send_command(Command::MemoryAccessControl, 0x00);
    x_start = static_cast<uint16_t>(r.y());
    x_end = static_cast<uint16_t>(r.y() + r.height() - 1);
    y_start = static_cast<uint16_t>(Ion::Display::Width - (r.x() + r.width()));
    y_end = static_cast<uint16_t>(Ion::Display::Width - r.x() - 1);
  }

  send_command(
    Command::ColumnAddressSet,
    static_cast<uint16_t>(x_start >> 8),
    static_cast<uint16_t>(x_start & 0xFF),
    static_cast<uint16_t>(x_end >> 8),
    static_cast<uint16_t>(x_end & 0xFF)
  );

  send_command(
    Command::PageAddressSet,
    static_cast<uint16_t>(y_start >> 8),
    static_cast<uint16_t>(y_start & 0xFF),
    static_cast<uint16_t>(y_end >> 8),
    static_cast<uint16_t>(y_end & 0xFF)
  );
}

void pushPixels(const KDColor * pixels, size_t numberOfPixels) {
  send_command(Command::MemoryWrite);
  while (numberOfPixels > 8) {
    send_data(*pixels++);
    send_data(*pixels++);
    send_data(*pixels++);
    send_data(*pixels++);
    send_data(*pixels++);
    send_data(*pixels++);
    send_data(*pixels++);
    send_data(*pixels++);
    numberOfPixels -= 8;
  }
  while (numberOfPixels--) {
    send_data(*pixels++);
  }
}

void pushColor(KDColor color, size_t numberOfPixels) {
  send_command(Command::MemoryWrite);
  uint16_t rawColor = static_cast<uint16_t>(color);
  while (numberOfPixels--) {
    send_data(rawColor);
  }
}

void pullPixels(KDColor * pixels, size_t numberOfPixels) {
  if (numberOfPixels == 0) {
    return;
  }
  send_command(Command::PixelFormatSet, 0x06);
  send_command(Command::MemoryRead);

  (void)receive_data(); // First read is dummy data, per datasheet
  while (true) {
    if (numberOfPixels == 0) {
      break;
    }
    uint16_t one = receive_data();
    uint16_t two = receive_data();
    uint16_t firstPixel = static_cast<uint16_t>((one & 0xF800u) | ((one & 0xFCu) << 3) | ((two & 0xF800u) >> 11));
    *pixels++ = KDColor::RGB16(firstPixel);
    numberOfPixels--;

    if (numberOfPixels == 0) {
      break;
    }
    uint16_t three = receive_data();
    uint16_t secondPixel = static_cast<uint16_t>(((two & 0xF8u) << 8) | ((three & 0xFC00u) >> 5) | ((three & 0xF8u) >> 3));
    *pixels++ = KDColor::RGB16(secondPixel);
    numberOfPixels--;
  }
  send_command(Command::PixelFormatSet, 0x55);
}

uint32_t panelIdentifier() {
  send_command(Command::ReadDisplayID);
  (void)receive_data(); // Dummy read, per datasheet
  uint8_t id1 = static_cast<uint8_t>(receive_data());
  uint8_t id2 = static_cast<uint8_t>(receive_data());
  uint8_t id3 = static_cast<uint8_t>(receive_data());

  return (static_cast<uint32_t>(id1) << 16) | (static_cast<uint32_t>(id2) << 8) | id3;
}

void pushColorAndContraryPixels(uint16_t value, int count) {
  send_command(Command::MemoryWrite);
  uint16_t color = value;
  while (count-- > 0) {
    send_data(color);
    color ^= 0xFFFFu;
  }
}

}
}
}
