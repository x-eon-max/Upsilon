#include <drivers/wakeup.h>
#include <regs/regs.h>

namespace Ion {
namespace Device {
namespace WakeUp {

using namespace H725;

namespace {

constexpr uint32_t k_syscfgExticr3 = SYSCFG_EXTICR1 + 8u;
constexpr uint32_t k_apb4SyscfgEn  = 1u << 1;
constexpr uint32_t k_ahb4GpioaEn   = 1u << 0;
constexpr uint32_t k_ahb4GpiocEn   = 1u << 2;

} // namespace

void onOnOffKeyDown() {
  /* On N0120, OnOff is row 1 (PA0) and its column has a strong board pull-up on
   * both PCB revisions; pressing OnOff drives PA0 high (rising edge). */
  modify32(RCC_BASE + RCC_APB4ENR, 0u, k_apb4SyscfgEn);
  modify32(RCC_BASE + RCC_AHB4ENR, 0u, k_ahb4GpioaEn);
  (void)read32(RCC_BASE + RCC_AHB4ENR);

  // PA0: input with pull-down
  setField(GPIOA_BASE, GPIO_MODER, 0u * 2u, 2u, 0u);
  setField(GPIOA_BASE, GPIO_PUPDR, 0u * 2u, 2u, 2u);

  // SYSCFG_EXTICR1[3:0] = 0 (Port A for EXTI0)
  setField(SYSCFG_BASE, SYSCFG_EXTICR1, 0u, 4u, 0u);

  // Clear pending, trigger on rising edge only, enable CPU wake-up event
  write32(EXTI_BASE + EXTI_CPUPR1, 1u << 0);
  modify32(EXTI_BASE + EXTI_FTSR1, 1u << 0, 0u);
  modify32(EXTI_BASE + EXTI_RTSR1, 0u, 1u << 0);
  modify32(EXTI_BASE + EXTI_CPUEMR1, 0u, 1u << 0);
}

void onUSBPlugging() {
  // PA9: USB Vbus sensing (both rising and falling edges)
  modify32(RCC_BASE + RCC_APB4ENR, 0u, k_apb4SyscfgEn);
  modify32(RCC_BASE + RCC_AHB4ENR, 0u, k_ahb4GpioaEn);
  (void)read32(RCC_BASE + RCC_AHB4ENR);

  // PA9: input, no pull
  setField(GPIOA_BASE, GPIO_MODER, 9u * 2u, 2u, 0u);
  setField(GPIOA_BASE, GPIO_PUPDR, 9u * 2u, 2u, 0u);

  // SYSCFG_EXTICR3[7:4] = 0 (Port A for EXTI9)
  setField(SYSCFG_BASE, k_syscfgExticr3, 4u, 4u, 0u);

  // Clear pending, trigger on both rising and falling edges, enable CPU event
  write32(EXTI_BASE + EXTI_CPUPR1, 1u << 9);
  modify32(EXTI_BASE + EXTI_RTSR1, 0u, 1u << 9);
  modify32(EXTI_BASE + EXTI_FTSR1, 0u, 1u << 9);
  modify32(EXTI_BASE + EXTI_CPUEMR1, 0u, 1u << 9);
}

void onChargingEvent() {
  // PC10: active-low charging status (rising edge when battery stops charging)
  modify32(RCC_BASE + RCC_APB4ENR, 0u, k_apb4SyscfgEn);
  modify32(RCC_BASE + RCC_AHB4ENR, 0u, k_ahb4GpiocEn);
  (void)read32(RCC_BASE + RCC_AHB4ENR);

  // PC10: input with pull-up
  setField(GPIOC_BASE, GPIO_MODER, 10u * 2u, 2u, 0u);
  setField(GPIOC_BASE, GPIO_PUPDR, 10u * 2u, 2u, 1u);

  // SYSCFG_EXTICR3[11:8] = 2 (Port C for EXTI10)
  setField(SYSCFG_BASE, k_syscfgExticr3, 8u, 4u, 2u);

  // Clear pending, trigger on rising edge only, enable CPU event
  write32(EXTI_BASE + EXTI_CPUPR1, 1u << 10);
  modify32(EXTI_BASE + EXTI_FTSR1, 1u << 10, 0u);
  modify32(EXTI_BASE + EXTI_RTSR1, 0u, 1u << 10);
  modify32(EXTI_BASE + EXTI_CPUEMR1, 0u, 1u << 10);
}

}
}
}
