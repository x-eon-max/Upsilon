#ifndef ION_DEVICE_N0120_REGS_STM32H725_H
#define ION_DEVICE_N0120_REGS_STM32H725_H

#include <stdint.h>

namespace Ion {
namespace Device {
namespace H725 {

// Low-level volatile MMIO helpers
static inline uint32_t read32(uint32_t address) {
  return *reinterpret_cast<volatile uint32_t *>(address);
}

static inline void write32(uint32_t address, uint32_t value) {
  *reinterpret_cast<volatile uint32_t *>(address) = value;
}

static inline void modify32(uint32_t address, uint32_t clearMask, uint32_t setMask) {
  uint32_t val = read32(address);
  write32(address, (val & ~clearMask) | setMask);
}

static inline void setField(uint32_t base, uint32_t offset, uint32_t shift, uint32_t width, uint32_t value) {
  uint32_t mask = ((1u << width) - 1u) << shift;
  modify32(base + offset, mask, (value << shift) & mask);
}

static inline void setAlternateFunction(uint32_t gpioBase, uint32_t pin, uint32_t af) {
  uint32_t offset = 0x20u + (pin / 8u) * 4u;
  setField(gpioBase, offset, (pin % 8u) * 4u, 4u, af);
}

// Memory map constants
constexpr uint32_t InternalFlashStart = 0x08000000u;
constexpr uint32_t InternalFlashEnd   = 0x08080000u;
constexpr uint32_t MetadataStart      = 0x0807FA00u;
constexpr uint32_t TrampolineStart    = 0x0807FC00u;

constexpr uint32_t ExternalFlashStart = 0x90000000u;
constexpr uint32_t ExternalFlashEnd   = 0x90800000u;

constexpr uint32_t DTCMStart          = 0x20000000u;
constexpr uint32_t DTCMEnd            = 0x20020000u;
constexpr uint32_t AxiSramStart       = 0x24000000u;
constexpr uint32_t AxiSramEnd         = 0x24050000u;

constexpr uint32_t UniqueDeviceIdAddr = 0x1FF1E800u;

// Peripheral base addresses (STM32H725 / RM0468)
constexpr uint32_t TIM2_BASE        = 0x40000000u;
constexpr uint32_t TIM3_BASE        = 0x40000400u;
constexpr uint32_t CRS_BASE         = 0x40008400u;
constexpr uint32_t ADC1_BASE        = 0x40022000u;
constexpr uint32_t ADC12_COMMON_BASE = 0x40022300u;
constexpr uint32_t OTG1_HS_BASE     = 0x40040000u;
constexpr uint32_t RNG_BASE         = 0x48021800u;
constexpr uint32_t FLASH_BASE       = 0x52002000u;
constexpr uint32_t FMC_BASE         = 0x52004000u;
constexpr uint32_t OCTOSPI1_BASE    = 0x52005000u;
constexpr uint32_t EXTI_BASE        = 0x58000000u;
constexpr uint32_t SYSCFG_BASE      = 0x58000400u;
constexpr uint32_t VREFBUF_BASE     = 0x58003C00u;
constexpr uint32_t RTC_BASE         = 0x58004000u;
constexpr uint32_t GPIOA_BASE       = 0x58020000u;
constexpr uint32_t GPIOB_BASE       = 0x58020400u;
constexpr uint32_t GPIOC_BASE       = 0x58020800u;
constexpr uint32_t GPIOD_BASE       = 0x58020C00u;
constexpr uint32_t GPIOE_BASE       = 0x58021000u;
constexpr uint32_t GPIOJ_BASE       = 0x58022400u;
constexpr uint32_t RCC_BASE         = 0x58024400u;
constexpr uint32_t PWR_BASE         = 0x58024800u;
constexpr uint32_t CRC_BASE         = 0x58024C00u;
constexpr uint32_t ADC3_BASE        = 0x58026000u;
constexpr uint32_t ADC3_COMMON_BASE = 0x58026300u;

// Cortex-M7 DWT / CoreDebug registers
constexpr uint32_t DEMCR_ADDR       = 0xE000EDFCu;
constexpr uint32_t DWT_CTRL_ADDR    = 0xE0001000u;
constexpr uint32_t DWT_CYCCNT_ADDR  = 0xE0001004u;
constexpr uint32_t DWT_LAR_ADDR     = 0xE0001FB0u;

// GPIO register offsets
constexpr uint32_t GPIO_MODER   = 0x00u;
constexpr uint32_t GPIO_OTYPER  = 0x04u;
constexpr uint32_t GPIO_OSPEEDR = 0x08u;
constexpr uint32_t GPIO_PUPDR   = 0x0Cu;
constexpr uint32_t GPIO_IDR     = 0x10u;
constexpr uint32_t GPIO_ODR     = 0x14u;
constexpr uint32_t GPIO_BSRR    = 0x18u;
constexpr uint32_t GPIO_AFRL    = 0x20u;
constexpr uint32_t GPIO_AFRH    = 0x24u;

// RCC register offsets
constexpr uint32_t RCC_CR        = 0x00u;
constexpr uint32_t RCC_CFGR      = 0x10u;
constexpr uint32_t RCC_D1CFGR    = 0x18u;
constexpr uint32_t RCC_D2CFGR    = 0x1Cu;
constexpr uint32_t RCC_D3CFGR    = 0x20u;
constexpr uint32_t RCC_PLLCKSELR = 0x28u;
constexpr uint32_t RCC_PLLCFGR   = 0x2Cu;
constexpr uint32_t RCC_PLL1DIVR  = 0x30u;
constexpr uint32_t RCC_PLL1FRACR = 0x34u;
constexpr uint32_t RCC_D1CCIPR   = 0x4Cu;
constexpr uint32_t RCC_D2CCIP2R  = 0x54u;
constexpr uint32_t RCC_D3CCIPR   = 0x58u;
constexpr uint32_t RCC_BDCR      = 0x70u;
constexpr uint32_t RCC_CSR       = 0x74u;
constexpr uint32_t RCC_APB1LRSTR = 0x90u;
constexpr uint32_t RCC_AHB3ENR   = 0xD4u;
constexpr uint32_t RCC_AHB1ENR   = 0xD8u;
constexpr uint32_t RCC_AHB2ENR   = 0xDCu;
constexpr uint32_t RCC_AHB4ENR   = 0xE0u;
constexpr uint32_t RCC_APB1LENR  = 0xE8u;
constexpr uint32_t RCC_APB1HENR  = 0xECu;
constexpr uint32_t RCC_APB4ENR   = 0xF4u;
constexpr uint32_t RCC_AHB1LPENR = 0x100u;

// PWR register offsets
constexpr uint32_t PWR_CR1     = 0x00u;
constexpr uint32_t PWR_CSR1    = 0x04u;
constexpr uint32_t PWR_CR3     = 0x0Cu;
constexpr uint32_t PWR_CPUCR   = 0x10u;
constexpr uint32_t PWR_D3CR    = 0x18u;
constexpr uint32_t PWR_WKUPCR  = 0x20u;
constexpr uint32_t PWR_WKUPEPR = 0x28u;

// FLASH register offsets
constexpr uint32_t FLASH_ACR = 0x00u;

// SYSCFG register offsets
constexpr uint32_t SYSCFG_PMCR    = 0x04u;
constexpr uint32_t SYSCFG_EXTICR1 = 0x08u;
constexpr uint32_t SYSCFG_CCCSR   = 0x20u;

// EXTI register offsets
constexpr uint32_t EXTI_RTSR1   = 0x00u;
constexpr uint32_t EXTI_FTSR1   = 0x04u;
constexpr uint32_t EXTI_CPUIMR1 = 0x80u;
constexpr uint32_t EXTI_CPUEMR1 = 0x84u;
constexpr uint32_t EXTI_CPUPR1  = 0x88u;

// FMC register offsets
constexpr uint32_t FMC_BCR1  = 0x00u;
constexpr uint32_t FMC_BTR1  = 0x04u;
constexpr uint32_t FMC_BWTR1 = 0x104u;

// OCTOSPI1 register offsets
constexpr uint32_t OCTOSPI_CR = 0x00u;

// TIM register offsets
constexpr uint32_t TIM_CR1   = 0x00u;
constexpr uint32_t TIM_SR    = 0x10u;
constexpr uint32_t TIM_EGR   = 0x14u;
constexpr uint32_t TIM_CCMR1 = 0x18u;
constexpr uint32_t TIM_CCMR2 = 0x1Cu;
constexpr uint32_t TIM_CCER  = 0x20u;
constexpr uint32_t TIM_PSC   = 0x28u;
constexpr uint32_t TIM_ARR   = 0x2Cu;
constexpr uint32_t TIM_CCR1  = 0x34u;
constexpr uint32_t TIM_CCR2  = 0x38u;
constexpr uint32_t TIM_CCR3  = 0x3Cu;

// ADC register offsets (STM32H725 ADC1/ADC3)
constexpr uint32_t ADC_ISR   = 0x00u;
constexpr uint32_t ADC_IER   = 0x04u;
constexpr uint32_t ADC_CR    = 0x08u;
constexpr uint32_t ADC_CFGR  = 0x0Cu;
constexpr uint32_t ADC_CFGR2 = 0x10u;
constexpr uint32_t ADC_SMPR1 = 0x14u;
constexpr uint32_t ADC_PCSEL = 0x1Cu;
constexpr uint32_t ADC_SQR1  = 0x30u;
constexpr uint32_t ADC_DR    = 0x40u;
constexpr uint32_t ADC_CCR   = 0x08u; // Relative to ADCx_COMMON_BASE

// VREFBUF register offsets
constexpr uint32_t VREFBUF_CSR = 0x00u;

// RTC register offsets
constexpr uint32_t RTC_TR   = 0x00u;
constexpr uint32_t RTC_DR   = 0x04u;
constexpr uint32_t RTC_CR   = 0x08u;
constexpr uint32_t RTC_ISR  = 0x0Cu;
constexpr uint32_t RTC_PRER = 0x10u;
constexpr uint32_t RTC_WPR  = 0x24u;

// CRS register offsets
constexpr uint32_t CRS_CR = 0x00u;

// CRC register offsets
constexpr uint32_t CRC_DR = 0x00u;
constexpr uint32_t CRC_CR = 0x08u;

// RNG register offsets
constexpr uint32_t RNG_CR = 0x00u;
constexpr uint32_t RNG_SR = 0x04u;
constexpr uint32_t RNG_DR = 0x08u;

}
}
}

#endif
