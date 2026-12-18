#include <drivers/usb.h>
#include <ion/usb.h>
#include <regs/regs.h>

namespace Ion {
namespace USB {

using namespace Device::Regs;
using namespace Device::H725;

bool isPlugged() {
  return (read32(GPIOA_BASE + GPIO_IDR) & (1u << 9)) != 0;
}

bool isEnumerated() {
  return OTG.GINTSTS()->getENUMDNE();
}

void clearEnumerationInterrupt() {
  // GINTSTS is rc_w1; write only ENUMDNE (bit 13) to avoid clearing other flags.
  OTG.GINTSTS()->set(1u << 13);
}

void enable() {
  // Exit soft-disconnected state
  OTG.DCTL()->setSDIS(false);
}

void disable() {
  // Enter soft-disconnected state
  OTG.DCTL()->setSDIS(true);
}

}
}

namespace Ion {
namespace Device {
namespace USB {

using namespace Regs;
using namespace H725;

static constexpr uint32_t k_otgTimeout = 5000000u;

bool useAlternateFunctionVbus() {
  return false;
}

void initVbus() {
  // Enable GPIOA clock
  modify32(RCC_BASE + RCC_AHB4ENR, 0, 1u << 0);
  (void)read32(RCC_BASE + RCC_AHB4ENR);

  // PA9: floating input (MODER = 0b00, PUPDR = 0b00) for VBUS detection
  setField(GPIOA_BASE, GPIO_MODER, 18, 2, 0u);
  setField(GPIOA_BASE, GPIO_PUPDR, 18, 2, 0u);
}

void initGPIO() {
  initVbus();

  // PA11 (DM) and PA12 (DP): AF10 (OTG1_HS), push-pull, very high speed, no pull
  setAlternateFunction(GPIOA_BASE, 11, 10);
  setAlternateFunction(GPIOA_BASE, 12, 10);
  modify32(GPIOA_BASE + GPIO_OTYPER, (1u << 11) | (1u << 12), 0);
  setField(GPIOA_BASE, GPIO_OSPEEDR, 22, 4, 0xFu);
  setField(GPIOA_BASE, GPIO_PUPDR, 22, 4, 0u);
  setField(GPIOA_BASE, GPIO_MODER, 22, 4, 0xAu);
}

void shutdownGPIO() {
  if ((read32(RCC_BASE + RCC_AHB4ENR) & (1u << 0)) == 0) {
    return;
  }
  // Put PA9, PA11, PA12 into analog mode with no pull to minimize leakage
  setField(GPIOA_BASE, GPIO_MODER, 18, 2, 0x3u);
  setField(GPIOA_BASE, GPIO_PUPDR, 18, 2, 0u);
  setField(GPIOA_BASE, GPIO_MODER, 22, 4, 0xFu);
  setField(GPIOA_BASE, GPIO_PUPDR, 22, 4, 0u);
}

void initOTG() {
  // 1. Enable HSI48 and wait for HSI48RDY
  modify32(RCC_BASE + RCC_CR, 0, 1u << 12);
  for (uint32_t i = 0; i < k_otgTimeout && (read32(RCC_BASE + RCC_CR) & (1u << 13)) == 0; i++) {
  }

  // 2. Select HSI48 as USB kernel clock (RCC_D2CCIP2R.USBSEL = 3)
  setField(RCC_BASE, RCC_D2CCIP2R, 20, 2, 3u);

  // 3. Enable CRS clock (RCC_APB1HENR.CRSEN = bit 1) and enable AUTOTRIMEN | CEN
  modify32(RCC_BASE + RCC_APB1HENR, 0, 1u << 1);
  (void)read32(RCC_BASE + RCC_APB1HENR);
  modify32(CRS_BASE + CRS_CR, 0, (1u << 6) | (1u << 5));

  // 4. Enable USB 3.3V voltage level detector (PWR_CR3.USB33DEN = bit 24, USB33RDY = bit 26)
  modify32(PWR_BASE + PWR_CR3, 0, 1u << 24);
  for (uint32_t i = 0; i < k_otgTimeout && (read32(PWR_BASE + PWR_CR3) & (1u << 26)) == 0; i++) {
  }

  // 5. Enable OTG1_HS clock and disable ULPI low-power clock
  modify32(RCC_BASE + RCC_AHB1ENR, 0, 1u << 25);
  modify32(RCC_BASE + RCC_AHB1LPENR, 1u << 26, 0);
  (void)read32(RCC_BASE + RCC_AHB1ENR);

  // 6. Configure OTG1_HS core identically to LibreCalc/bootloader/src/boot.rs
  OTG.PCGCCTL()->set(0);
  for (uint32_t i = 0; i < k_otgTimeout && !OTG.GRSTCTL()->getAHBIDL(); i++) {
  }

  // Select internal Full-Speed PHY (PHYSEL = 1) and force device mode (FDMOD = 1)
  OTG.GUSBCFG()->set((1u << 6) | (1u << 30));
  for (volatile uint32_t i = 0; i < 1000u; i++) {
    asm volatile("nop");
  }
  for (uint32_t i = 0; i < k_otgTimeout && !OTG.GRSTCTL()->getAHBIDL(); i++) {
  }

  // Core soft reset
  OTG.GRSTCTL()->set(1u);
  for (uint32_t i = 0; i < k_otgTimeout && OTG.GRSTCTL()->getCSRST(); i++) {
  }

  // Enable internal FS transceiver (PWRDWN = 1) and VBUS sensing (VBDEN = 1)
  OTG.GCCFG()->set((1u << 16) | (1u << 21));

  // Turnaround time = 6
  OTG.GUSBCFG()->setTRDT(6);

  // Full-speed device mode (DSPD = 3)
  OTG.DCFG()->set(0);
  OTG.DCFG()->setDSPD(OTG::DCFG::DSPD::FullSpeed);

  // RxFIFO size = 128 32-bit words
  OTG.GRXFSIZ()->set(128u);

  // Unmask global interrupts
  OTG.GAHBCFG()->set(1u);

  // Unmask ENUMDNEM, RXFLVLM, and IEPINT
  class OTG::GINTMSK intMask(0);
  intMask.setENUMDNEM(true);
  intMask.setRXFLVLM(true);
  intMask.setIEPINT(true);
  OTG.GINTMSK()->set(intMask);

  // Unmask IN interrupts for endpoint 0 and transfer complete interrupt
  OTG.DAINTMSK()->set(1u);
  OTG.DIEPMSK()->set(1u);
}

void shutdownOTG() {
  if ((read32(RCC_BASE + RCC_AHB1ENR) & (1u << 25)) == 0) {
    return;
  }
  // Already shut down (PHY clock stopped); avoid spinning on CSRST on double-shutdown.
  if (OTG.PCGCCTL()->getSTPPCLK()) {
    return;
  }

  // Core soft reset
  OTG.GRSTCTL()->setCSRST(true);
  for (uint32_t i = 0; i < k_otgTimeout && OTG.GRSTCTL()->getCSRST(); i++) {
  }

  // Enter soft-disconnected state
  OTG.DCTL()->setSDIS(true);

  // Stop the PHY clock
  OTG.PCGCCTL()->setSTPPCLK(true);

  // Stop VBUS sensing and power down the transceiver
  OTG.GCCFG()->setVBDEN(false);
  OTG.GCCFG()->setPWRDWN(false);
}

void init() {
  initGPIO();
  initOTG();
}

void shutdown() {
  shutdownOTG();
  shutdownGPIO();
}

}
}
}
