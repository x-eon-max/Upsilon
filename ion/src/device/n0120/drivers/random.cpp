#include <stdint.h>
#include <regs/stm32h725.h>

namespace Ion {

using namespace Device::H725;

static constexpr uint32_t k_rngTimeout = 1000000u;
static constexpr uint32_t k_rngMaxRetries = 8u;

static uint32_t fallbackRandom() {
  static uint32_t state = 0x9E3779B9u;
  state ^= read32(DWT_CYCCNT_ADDR);
  state ^= state << 13;
  state ^= state >> 17;
  state ^= state << 5;
  return state;
}

uint32_t random() {
  // Ensure HSI48 is running (RCC_CR.HSI48ON = bit 12, HSI48RDY = bit 13)
  if ((read32(RCC_BASE + RCC_CR) & (1u << 13)) == 0) {
    modify32(RCC_BASE + RCC_CR, 0, 1u << 12);
    for (uint32_t i = 0; i < k_rngTimeout && (read32(RCC_BASE + RCC_CR) & (1u << 13)) == 0; i++) {
    }
  }

  // Select HSI48 as RNG kernel clock (RCC_D2CCIP2R.RNGSEL = 0)
  setField(RCC_BASE, RCC_D2CCIP2R, 8, 2, 0u);

  // Enable RNG peripheral clock (RCC_AHB2ENR.RNGEN = bit 6)
  bool initialRNGEngineState = (read32(RCC_BASE + RCC_AHB2ENR) & (1u << 6)) != 0;
  if (!initialRNGEngineState) {
    modify32(RCC_BASE + RCC_AHB2ENR, 0, 1u << 6);
    (void)read32(RCC_BASE + RCC_AHB2ENR);
  }

  // Clear any pending error flags and enable RNG
  modify32(RNG_BASE + RNG_SR, (1u << 6) | (1u << 5), 0);
  modify32(RNG_BASE + RNG_CR, 0, 1u << 2);

  uint32_t result = 0;
  bool valid = false;

  for (uint32_t attempt = 0; attempt < k_rngMaxRetries && !valid; attempt++) {
    for (uint32_t i = 0; i < k_rngTimeout; i++) {
      uint32_t sr = read32(RNG_BASE + RNG_SR);
      // Seed error (SEIS = bit 6, SECS = bit 2)
      if ((sr & ((1u << 6) | (1u << 2))) != 0) {
        // Clear SEIS/CEIS and perform conditioning soft reset (CONDRST = bit 30)
        modify32(RNG_BASE + RNG_SR, (1u << 6) | (1u << 5), 0);
        modify32(RNG_BASE + RNG_CR, 1u << 2, 1u << 30);
        for (uint32_t j = 0; j < 1000u && (read32(RNG_BASE + RNG_CR) & (1u << 30)) == 0; j++) {
        }
        modify32(RNG_BASE + RNG_CR, 1u << 30, 1u << 2);
        for (uint32_t j = 0; j < k_rngTimeout && (read32(RNG_BASE + RNG_CR) & (1u << 30)) != 0; j++) {
        }
        modify32(RNG_BASE + RNG_SR, (1u << 6) | (1u << 5), 0);
        break;
      }
      // Clock error (CEIS = bit 5)
      if ((sr & (1u << 5)) != 0) {
        modify32(RNG_BASE + RNG_SR, 1u << 5, 0);
        continue;
      }
      // Data ready (DRDY = bit 0) with no active error status
      if ((sr & (1u << 0)) != 0 && (sr & (1u << 1)) == 0) {
        result = read32(RNG_BASE + RNG_DR);
        valid = true;
        break;
      }
    }
  }

  // Disable RNG peripheral and restore clock enable state
  modify32(RNG_BASE + RNG_CR, 1u << 2, 0);
  if (!initialRNGEngineState) {
    modify32(RCC_BASE + RCC_AHB2ENR, 1u << 6, 0);
  }

  return valid ? result : fallbackRandom();
}

}
