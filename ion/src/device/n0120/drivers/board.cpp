#include <drivers/board.h>
#include <drivers/backlight.h>
#include <drivers/battery.h>
#include <drivers/cache.h>
#include <drivers/console.h>
#include <drivers/display.h>
#include <drivers/keyboard.h>
#include <drivers/led.h>
#include <drivers/swd.h>
#include <drivers/timing.h>
#include <drivers/usb.h>
#include <ion/board.h>
#include <ion/timing.h>
#include <regs/regs.h>
#include <assert.h>

typedef void (*ISR)(void);
extern ISR InitialisationVector[];

namespace Ion {
namespace Device {
namespace Board {

using namespace Regs;

namespace {

constexpr uint32_t k_rccCrHsion   = 1u << 0;
constexpr uint32_t k_rccCrHsirdy  = 1u << 2;
constexpr uint32_t k_rccCrCsion   = 1u << 7;
constexpr uint32_t k_rccCrCsirdy  = 1u << 8;
constexpr uint32_t k_rccCrPll1on  = 1u << 24;
constexpr uint32_t k_rccCrPll1rdy = 1u << 25;

constexpr uint32_t k_pwrCsr1Actvosrdy = 1u << 13;
constexpr uint32_t k_pwrD3crVosrdy    = 1u << 13;

constexpr uint32_t k_syscfgCccsrEn    = 1u << 0;
constexpr uint32_t k_syscfgCccsrReady = 1u << 8;
constexpr uint32_t k_syscfgPmcrPc3so  = 1u << 27;

constexpr uint32_t k_ahb1Adc12En      = 1u << 5;
constexpr uint32_t k_ahb1Usb1otghsEn  = 1u << 25;

constexpr uint32_t k_ahb2RngEn        = 1u << 6;
constexpr uint32_t k_ahb2Sram1En      = 1u << 29;
constexpr uint32_t k_ahb2Sram2En      = 1u << 30;

constexpr uint32_t k_ahb3FmcEn        = 1u << 12;
constexpr uint32_t k_ahb3Octospi1En   = 1u << 14;

constexpr uint32_t k_ahb4GpioaEn      = 1u << 0;
constexpr uint32_t k_ahb4GpiobEn      = 1u << 1;
constexpr uint32_t k_ahb4GpiocEn      = 1u << 2;
constexpr uint32_t k_ahb4GpiodEn      = 1u << 3;
constexpr uint32_t k_ahb4GpioeEn      = 1u << 4;
constexpr uint32_t k_ahb4GpiojEn      = 1u << 9;
constexpr uint32_t k_ahb4CrcEn        = 1u << 19;
constexpr uint32_t k_ahb4Adc3En       = 1u << 24;

constexpr uint32_t k_apb1lTim3En      = 1u << 1;
constexpr uint32_t k_apb1hCrsEn       = 1u << 1;

constexpr uint32_t k_apb4SyscfgEn     = 1u << 1;
constexpr uint32_t k_apb4VrefEn       = 1u << 15;
constexpr uint32_t k_apb4RtcapbEn     = 1u << 16;

bool isClockConfiguredFor540MHz() {
  uint32_t cfgr      = H725::read32(H725::RCC_BASE + H725::RCC_CFGR);
  uint32_t cr        = H725::read32(H725::RCC_BASE + H725::RCC_CR);
  uint32_t pllckselr = H725::read32(H725::RCC_BASE + H725::RCC_PLLCKSELR);
  uint32_t pllcfgr   = H725::read32(H725::RCC_BASE + H725::RCC_PLLCFGR);
  uint32_t pll1divr  = H725::read32(H725::RCC_BASE + H725::RCC_PLL1DIVR);
  uint32_t pll1fracr = H725::read32(H725::RCC_BASE + H725::RCC_PLL1FRACR);
  uint32_t d1cfgr    = H725::read32(H725::RCC_BASE + H725::RCC_D1CFGR);
  uint32_t d2cfgr    = H725::read32(H725::RCC_BASE + H725::RCC_D2CFGR);
  uint32_t d3cfgr    = H725::read32(H725::RCC_BASE + H725::RCC_D3CFGR);
  uint32_t d1ccipr   = H725::read32(H725::RCC_BASE + H725::RCC_D1CCIPR);
  uint32_t pwrCr3    = H725::read32(H725::PWR_BASE + H725::PWR_CR3);
  uint32_t pwrCsr1   = H725::read32(H725::PWR_BASE + H725::PWR_CSR1);
  uint32_t pwrD3cr   = H725::read32(H725::PWR_BASE + H725::PWR_D3CR);
  uint32_t flashAcr  = H725::read32(H725::FLASH_BASE + H725::FLASH_ACR);

  return (cfgr & 0x7u) == 3u                     // SW == PLL1
      && ((cfgr >> 3) & 0x7u) == 3u              // SWS == PLL1
      && (cr & k_rccCrCsion) != 0u               // CSION
      && (cr & k_rccCrPll1on) != 0u              // PLL1ON
      && (cr & k_rccCrPll1rdy) != 0u             // PLL1RDY
      && (pllckselr & 0x3u) == 1u                // PLLSRC == CSI
      && ((pllckselr >> 4) & 0x3Fu) == 2u        // DIVM1 == 2
      && (pllcfgr & (1u << 16)) != 0u            // DIVP1EN
      && (pllcfgr & (1u << 17)) != 0u            // DIVQ1EN
      && (pllcfgr & (1u << 18)) == 0u            // DIVR1EN disabled
      && (pllcfgr & (1u << 0)) == 0u             // PLL1FRACEN disabled
      && (pllcfgr & (1u << 1)) == 0u             // PLL1VCOSEL == WideVCO
      && ((pllcfgr >> 2) & 0x3u) == 1u           // PLL1RGE == 2-4 MHz
      && ((pll1fracr >> 3) & 0x1FFFu) == 0u      // FRACN1 == 0
      && (pll1divr & 0x1FFu) == 269u             // DIVN1 == 269 (x270)
      && ((pll1divr >> 9) & 0x7Fu) == 0u         // DIVP1 == div1
      && ((pll1divr >> 16) & 0x7Fu) == 3u        // DIVQ1 == div4
      && ((d1cfgr >> 8) & 0x8u) == 0u            // D1CPRE == div1
      && (d1cfgr & 0xFu) == 8u                   // HPRE == div2
      && ((d1cfgr >> 4) & 0x7u) == 4u            // D1PPRE == div2
      && ((d2cfgr >> 4) & 0x7u) == 4u            // D2PPRE1 == div2
      && ((d2cfgr >> 8) & 0x7u) == 4u            // D2PPRE2 == div2
      && ((d3cfgr >> 4) & 0x7u) == 4u            // D3PPRE == div2
      && (pwrCr3 & 0x3Fu) == 4u                  // Internal SMPS supply (SDEN)
      && (pwrCsr1 & k_pwrCsr1Actvosrdy) != 0u    // ACTVOSRDY
      && ((pwrD3cr >> 14) & 0x3u) == 0u          // VOS == VOS0
      && (pwrD3cr & k_pwrD3crVosrdy) != 0u       // VOSRDY
      && (flashAcr & 0xFu) == 3u                 // LATENCY == 3
      && ((flashAcr >> 4) & 0x3u) == 3u          // WRHIGHFREQ == 3
      && ((d1ccipr >> 4) & 0x3u) == 1u           // OCTOSPISEL == PLL1Q
      && (d1ccipr & 0x3u) == 1u;                 // FMCSEL == PLL1Q
}

void initCompensationCell() {
  H725::modify32(H725::RCC_BASE + H725::RCC_APB4ENR, 0u, k_apb4SyscfgEn);
  (void)H725::read32(H725::RCC_BASE + H725::RCC_APB4ENR);
  H725::modify32(H725::SYSCFG_BASE + H725::SYSCFG_CCCSR, 0u, k_syscfgCccsrEn);
  while ((H725::read32(H725::SYSCFG_BASE + H725::SYSCFG_CCCSR) & k_syscfgCccsrReady) == 0u) {
  }
}

void shutdownCompensationCell() {
  if ((H725::read32(H725::RCC_BASE + H725::RCC_APB4ENR) & k_apb4SyscfgEn) != 0u) {
    H725::modify32(H725::SYSCFG_BASE + H725::SYSCFG_CCCSR, k_syscfgCccsrEn, 0u);
  }
}

bool sampleStrapWithPullDown(uint32_t pin) {
  uint32_t moder = H725::read32(H725::GPIOC_BASE + H725::GPIO_MODER);
  uint32_t pupdr = H725::read32(H725::GPIOC_BASE + H725::GPIO_PUPDR);
  uint32_t savedMode = (moder >> (pin * 2u)) & 3u;
  uint32_t savedPull = (pupdr >> (pin * 2u)) & 3u;

  H725::setField(H725::GPIOC_BASE, H725::GPIO_MODER, pin * 2u, 2u, 0u); // Input
  H725::setField(H725::GPIOC_BASE, H725::GPIO_PUPDR, pin * 2u, 2u, 2u); // Pull-down
  Ion::Timing::usleep(1000);
  bool high = (H725::read32(H725::GPIOC_BASE + H725::GPIO_IDR) & (1u << pin)) != 0u;

  H725::setField(H725::GPIOC_BASE, H725::GPIO_MODER, pin * 2u, 2u, savedMode);
  H725::setField(H725::GPIOC_BASE, H725::GPIO_PUPDR, pin * 2u, 2u, savedPull);
  return high;
}

PCBVersion detectPCBRevisionFromStraps() {
  H725::modify32(H725::RCC_BASE + H725::RCC_APB4ENR, 0u, k_apb4SyscfgEn);
  H725::modify32(H725::RCC_BASE + H725::RCC_AHB4ENR, 0u, k_ahb4GpiocEn);
  (void)H725::read32(H725::RCC_BASE + H725::RCC_AHB4ENR);

  // Reconnect PC3_C while probing, then restore the analog switch state.
  bool switchOpen = (H725::read32(H725::SYSCFG_BASE + H725::SYSCFG_PMCR) & k_syscfgPmcrPc3so) != 0u;
  H725::modify32(H725::SYSCFG_BASE + H725::SYSCFG_PMCR, k_syscfgPmcrPc3so, 0u);

  bool pc3 = sampleStrapWithPullDown(3u);
  bool pc11 = sampleStrapWithPullDown(11u);

  if (switchOpen) {
    H725::modify32(H725::SYSCFG_BASE + H725::SYSCFG_PMCR, 0u, k_syscfgPmcrPc3so);
  }

  if (pc3 && !pc11) {
    return 415;
  }
  if (!pc3 && pc11) {
    return 425;
  }
  return 0;
}

} // namespace

void initFPU() {
  CORTEX.CPACR()->setAccess(10, CORTEX::CPACR::Access::Full);
  CORTEX.CPACR()->setAccess(11, CORTEX::CPACR::Access::Full);
  Cache::dsb();
  Cache::isb();
}

void bootloaderMPU() {
}

void initMPU() {
  // 1. Disable the MPU
  Cache::dmb();
  CORTEX.SHCRS()->setMEMFAULTENA(false);
  MPU.CTRL()->setENABLE(false);

  // 2.1 Configure MPU regions for the FMC memory area (LCD controller)
  int sector = 0;
  MPU.RNR()->setREGION(sector++);
  MPU.RBAR()->setADDR(0x60000000u);
  MPU.RASR()->setSIZE(MPU::RASR::RegionSize::_256MB);
  MPU.RASR()->setAP(MPU::RASR::AccessPermission::NoAccess);
  MPU.RASR()->setXN(true);
  MPU.RASR()->setTEX(2);
  MPU.RASR()->setS(false);
  MPU.RASR()->setC(false);
  MPU.RASR()->setB(false);
  MPU.RASR()->setENABLE(true);

  MPU.RNR()->setREGION(sector++);
  MPU.RBAR()->setADDR(0x60000000u);
  MPU.RASR()->setSIZE(MPU::RASR::RegionSize::_32B);
  MPU.RASR()->setXN(true);
  MPU.RASR()->setAP(MPU::RASR::AccessPermission::RW);
  MPU.RASR()->setTEX(2);
  MPU.RASR()->setS(false);
  MPU.RASR()->setC(false);
  MPU.RASR()->setB(false);
  MPU.RASR()->setENABLE(true);

  MPU.RNR()->setREGION(sector++);
  MPU.RBAR()->setADDR(0x60020000u);
  MPU.RASR()->setSIZE(MPU::RASR::RegionSize::_32B);
  MPU.RASR()->setXN(true);
  MPU.RASR()->setAP(MPU::RASR::AccessPermission::RW);
  MPU.RASR()->setTEX(2);
  MPU.RASR()->setS(false);
  MPU.RASR()->setC(false);
  MPU.RASR()->setB(false);
  MPU.RASR()->setENABLE(true);

  // 2.2 Configure MPU regions for OCTOSPI1 (8 MiB external flash)
  MPU.RNR()->setREGION(sector++);
  MPU.RBAR()->setADDR(0x90000000u);
  MPU.RASR()->setSIZE(MPU::RASR::RegionSize::_256MB);
  MPU.RASR()->setAP(MPU::RASR::AccessPermission::NoAccess);
  MPU.RASR()->setXN(true);
  MPU.RASR()->setTEX(0);
  MPU.RASR()->setS(false);
  MPU.RASR()->setC(false);
  MPU.RASR()->setB(false);
  MPU.RASR()->setENABLE(true);

  MPU.RNR()->setREGION(sector++);
  MPU.RBAR()->setADDR(0x90000000u);
  MPU.RASR()->setSIZE(MPU::RASR::RegionSize::_8MB);
  MPU.RASR()->setAP(MPU::RASR::AccessPermission::RW);
  MPU.RASR()->setXN(false);
  MPU.RASR()->setTEX(0);
  MPU.RASR()->setS(false);
  MPU.RASR()->setC(true);
  MPU.RASR()->setB(false);
  MPU.RASR()->setENABLE(true);

  // 2.3 Clear remaining regions up to 8
  while (sector < 8) {
    MPU.RNR()->setREGION(sector++);
    MPU.RBAR()->setADDR(0u);
    MPU.RASR()->setENABLE(false);
  }
  assert(sector == 8);

  // 2.4 Enable MPU with privileged default background map
  MPU.CTRL()->setPRIVDEFENA(true);
  MPU.CTRL()->setENABLE(true);

  Cache::dsb();
  Cache::isb();
}

void initClocks() {
  /* Preserve a running 540 MHz PLL1 when entering from the LibreCalc bootloader
   * or waking from Trampoline::Suspend. */
  if (!isClockConfiguredFor540MHz()) {
    // Switch FMC kernel clock to HCLK3 while PLL1 is stopped
    H725::setField(H725::RCC_BASE, H725::RCC_D1CCIPR, 0u, 2u, 0u);

    // Enable HSI and switch SYSCLK to HSI
    H725::modify32(H725::RCC_BASE + H725::RCC_CR, 0u, k_rccCrHsion);
    while ((H725::read32(H725::RCC_BASE + H725::RCC_CR) & k_rccCrHsirdy) == 0u) {
    }
    H725::setField(H725::RCC_BASE, H725::RCC_CFGR, 0u, 3u, 0u);
    while (((H725::read32(H725::RCC_BASE + H725::RCC_CFGR) >> 3) & 0x7u) != 0u) {
    }

    // Stop PLL1
    H725::modify32(H725::RCC_BASE + H725::RCC_CR, k_rccCrPll1on, 0u);
    while ((H725::read32(H725::RCC_BASE + H725::RCC_CR) & k_rccCrPll1rdy) != 0u) {
    }

    // Configure internal SMPS supply (SDEN=1, LDOEN=0, BYPASS=0, SDEXTHP=0, SDLEVEL=0)
    H725::modify32(H725::PWR_BASE + H725::PWR_CR3, 0x3Fu, 0x04u);
    while ((H725::read32(H725::PWR_BASE + H725::PWR_CSR1) & k_pwrCsr1Actvosrdy) == 0u) {
    }

    // Select VOS0 (D3CR.VOS = 0)
    H725::setField(H725::PWR_BASE, H725::PWR_D3CR, 14u, 2u, 0u);
    while ((H725::read32(H725::PWR_BASE + H725::PWR_D3CR) & k_pwrD3crVosrdy) == 0u) {
    }

    // Set flash latency=3, wrhighfreq=3 for 270 MHz AXI clock at VOS0
    H725::modify32(H725::FLASH_BASE + H725::FLASH_ACR, 0x3Fu, 3u | (3u << 4));
    while ((H725::read32(H725::FLASH_BASE + H725::FLASH_ACR) & 0x3Fu) != (3u | (3u << 4))) {
    }

    // Enable CSI (4 MHz)
    H725::modify32(H725::RCC_BASE + H725::RCC_CR, 0u, k_rccCrCsion);
    while ((H725::read32(H725::RCC_BASE + H725::RCC_CR) & k_rccCrCsirdy) == 0u) {
    }

    // PLL1 source = CSI, DIVM1 = 2 (2 MHz VCO input)
    H725::setField(H725::RCC_BASE, H725::RCC_PLLCKSELR, 0u, 2u, 1u);
    H725::setField(H725::RCC_BASE, H725::RCC_PLLCKSELR, 4u, 6u, 2u);

    // Wide VCO, 2-4 MHz input range (PLL1RGE=1), DIVP1EN=1, DIVQ1EN=1, DIVR1EN=0, FRACEN=0
    H725::modify32(
      H725::RCC_BASE + H725::RCC_PLLCFGR,
      (1u << 0) | (1u << 1) | (3u << 2) | (1u << 16) | (1u << 17) | (1u << 18),
      (1u << 2) | (1u << 16) | (1u << 17)
    );
    H725::setField(H725::RCC_BASE, H725::RCC_PLL1FRACR, 3u, 13u, 0u);

    // DIVN1 = 269 (x270 -> 540 MHz), DIVP1 = 0 (/1 -> 540 MHz), DIVQ1 = 3 (/4 -> 135 MHz)
    H725::setField(H725::RCC_BASE, H725::RCC_PLL1DIVR, 0u, 9u, 269u);
    H725::setField(H725::RCC_BASE, H725::RCC_PLL1DIVR, 9u, 7u, 0u);
    H725::setField(H725::RCC_BASE, H725::RCC_PLL1DIVR, 16u, 7u, 3u);

    // Bus dividers: D1CPRE=/1, HPRE=/2 (270 MHz), D1PPRE=/2, D2PPRE1=/2, D2PPRE2=/2, D3PPRE=/2
    H725::setField(H725::RCC_BASE, H725::RCC_D1CFGR, 8u, 4u, 0u);
    H725::setField(H725::RCC_BASE, H725::RCC_D1CFGR, 0u, 4u, 8u);
    H725::setField(H725::RCC_BASE, H725::RCC_D1CFGR, 4u, 3u, 4u);
    H725::setField(H725::RCC_BASE, H725::RCC_D2CFGR, 4u, 3u, 4u);
    H725::setField(H725::RCC_BASE, H725::RCC_D2CFGR, 8u, 3u, 4u);
    H725::setField(H725::RCC_BASE, H725::RCC_D3CFGR, 4u, 3u, 4u);

    // Enable PLL1 and wait for lock
    H725::modify32(H725::RCC_BASE + H725::RCC_CR, 0u, k_rccCrPll1on);
    while ((H725::read32(H725::RCC_BASE + H725::RCC_CR) & k_rccCrPll1rdy) == 0u) {
    }

    // Select PLL1Q (135 MHz) for FMC and OCTOSPI1 before switching SYSCLK
    H725::setField(H725::RCC_BASE, H725::RCC_D1CCIPR, 0u, 2u, 1u); // FMCSEL = PLL1Q
    H725::setField(H725::RCC_BASE, H725::RCC_D1CCIPR, 4u, 2u, 1u); // OCTOSPISEL = PLL1Q

    // Switch SYSCLK to PLL1
    H725::setField(H725::RCC_BASE, H725::RCC_CFGR, 0u, 3u, 3u);
    while (((H725::read32(H725::RCC_BASE + H725::RCC_CFGR) >> 3) & 0x7u) != 3u) {
    }
  }

  // Enable SYSCFG, VREF, RTCAPB clocks and I/O compensation cell
  H725::modify32(H725::RCC_BASE + H725::RCC_APB4ENR, 0u, k_apb4SyscfgEn | k_apb4VrefEn | k_apb4RtcapbEn);
  (void)H725::read32(H725::RCC_BASE + H725::RCC_APB4ENR);
  initCompensationCell();

  // Enable GPIOA..E, GPIOJ, ADC3
  H725::modify32(
    H725::RCC_BASE + H725::RCC_AHB4ENR,
    0u,
    k_ahb4GpioaEn | k_ahb4GpiobEn | k_ahb4GpiocEn | k_ahb4GpiodEn | k_ahb4GpioeEn | k_ahb4GpiojEn | k_ahb4Adc3En
  );
  // Enable FMC, OCTOSPI1
  H725::modify32(H725::RCC_BASE + H725::RCC_AHB3ENR, 0u, k_ahb3FmcEn | k_ahb3Octospi1En);
  // Enable SRAM1, SRAM2
  H725::modify32(H725::RCC_BASE + H725::RCC_AHB2ENR, 0u, k_ahb2Sram1En | k_ahb2Sram2En);
  // Enable ADC12, USB1OTGHS
  H725::modify32(H725::RCC_BASE + H725::RCC_AHB1ENR, 0u, k_ahb1Adc12En | k_ahb1Usb1otghsEn);
  // Enable TIM3
  H725::modify32(H725::RCC_BASE + H725::RCC_APB1LENR, 0u, k_apb1lTim3En);
  (void)H725::read32(H725::RCC_BASE + H725::RCC_AHB4ENR);
}

void shutdownClocks(bool keepLEDAwake) {
  // Disable CRS
  H725::modify32(H725::RCC_BASE + H725::RCC_APB1HENR, k_apb1hCrsEn, 0u);

  // Keep TIM3 only if LED stays awake
  if (keepLEDAwake) {
    H725::modify32(H725::RCC_BASE + H725::RCC_APB1LENR, 0u, k_apb1lTim3En);
  } else {
    H725::modify32(H725::RCC_BASE + H725::RCC_APB1LENR, k_apb1lTim3En, 0u);
  }

  // Disable ADC12, USB1OTGHS
  H725::modify32(H725::RCC_BASE + H725::RCC_AHB1ENR, k_ahb1Adc12En | k_ahb1Usb1otghsEn, 0u);

  // Disable RNG (keep SRAM1/SRAM2 enabled for retention across Stop)
  H725::modify32(H725::RCC_BASE + H725::RCC_AHB2ENR, k_ahb2RngEn, 0u);

  // Disable FMC, keep OCTOSPI1 enabled for XIP external flash
  H725::modify32(H725::RCC_BASE + H725::RCC_AHB3ENR, k_ahb3FmcEn, k_ahb3Octospi1En);

  // Disable VREF, RTCAPB APB interface clocks (keep SYSCFG enabled for EXTI wakeup)
  H725::modify32(H725::RCC_BASE + H725::RCC_APB4ENR, k_apb4VrefEn | k_apb4RtcapbEn, k_apb4SyscfgEn);

  // Keep GPIOB, GPIOD, GPIOJ for OCTOSPI1 (and GPIOC if LED stays awake)
  uint32_t keepGpio = k_ahb4GpiobEn | k_ahb4GpiodEn | k_ahb4GpiojEn;
  uint32_t clearAhb4 = k_ahb4GpioaEn | k_ahb4GpioeEn | k_ahb4CrcEn | k_ahb4Adc3En;
  if (keepLEDAwake) {
    keepGpio |= k_ahb4GpiocEn;
  } else {
    clearAhb4 |= k_ahb4GpiocEn;
  }
  H725::modify32(H725::RCC_BASE + H725::RCC_AHB4ENR, clearAhb4, keepGpio);
}

void init() {
  initMPU();
  initClocks();

  // Relocate interrupt vector table to 1024-byte-aligned AXI SRAM
  CORTEX.VTOR()->setVTOR((void *)&InitialisationVector);

  // Enable L1 instruction and data caches
  Cache::enable();
}

void initPeripherals(bool initBacklight) {
  initCompensationCell();
  Display::init();
  if (initBacklight) {
    Backlight::init();
  }
  Keyboard::init();
  LED::init();
  Battery::init();
  USB::init();
  Console::init();
  SWD::init();
  Timing::init();
}

void shutdownPeripherals(bool keepLEDAwake) {
  Timing::shutdown();
  SWD::shutdown();
  Console::shutdown();
  USB::shutdown();
  Battery::shutdown();
  if (!keepLEDAwake) {
    LED::shutdown();
  }
  Keyboard::shutdown();
  Backlight::shutdown();
  Display::shutdown();
  shutdownCompensationCell();
}

static Frequency sStandardFrequency = Frequency::High;

Frequency standardFrequency() {
  return sStandardFrequency;
}

void setStandardFrequency(Frequency f) {
  sStandardFrequency = f;
}

void setClockFrequency(Frequency f) {
  // Keep PLL1/HPRE steady at 540/270 MHz to avoid disturbing OCTOSPI/FMC/TIM3 timings.
  (void)f;
}

PCBVersion readPCBVersionInMemory() {
  return ~H725::read32(H725::MetadataStart);
}

PCBVersion pcbVersion() {
  uint32_t raw = H725::read32(H725::MetadataStart);
  if (raw != 0u && raw != 0xFFFFFFFFu) {
    return ~raw;
  }
  return detectPCBRevisionFromStraps();
}

void writePCBVersion(PCBVersion version) {
  // Safe no-op: protect internal flash metadata managed by the LibreCalc bootloader.
  (void)version;
}

void lockPCBVersion() {
  // Safe no-op: protect internal flash metadata managed by the LibreCalc bootloader.
}

bool pcbVersionIsLocked() {
  return true;
}

void jumpToInternalBootloader() {
}

}
}
}

namespace Ion {
namespace Board {

void lockUnlockedPCBVersion() {
  // Safe no-op on N0120 under LibreCalc bootloader.
}

}
}
