#include <stddef.h>
#include <stdint.h>
#include <string.h>
#include <regs/stm32h725.h>

namespace Ion {

using namespace Device::H725;

static constexpr uint32_t k_crcInitOffset = 0x10u;
static constexpr uint32_t k_crcPolOffset  = 0x14u;

uint32_t crc32Byte(const uint8_t * data, size_t length) {
  bool initialCRCEngineState = (read32(RCC_BASE + RCC_AHB4ENR) & (1u << 19)) != 0;
  if (!initialCRCEngineState) {
    modify32(RCC_BASE + RCC_AHB4ENR, 0, 1u << 19);
    (void)read32(RCC_BASE + RCC_AHB4ENR);
  }

  // Standard Upsilon CRC32: polynomial 0x04C11DB7, initial value 0xFFFFFFFF, no reversal
  write32(CRC_BASE + k_crcInitOffset, 0xFFFFFFFFu);
  write32(CRC_BASE + k_crcPolOffset, 0x04C11DB7u);
  write32(CRC_BASE + CRC_CR, 1u); // POLYSIZE=32-bit, REV_IN=0, REV_OUT=0, RESET=1

  const uint8_t * end = data + length;
  size_t wordCount = length / sizeof(uint32_t);

  for (size_t i = 0; i < wordCount; i++) {
    uint32_t word;
    memcpy(&word, data, sizeof(uint32_t));
    write32(CRC_BASE + CRC_DR, word);
    data += sizeof(uint32_t);
  }

  volatile uint8_t * drByte = reinterpret_cast<volatile uint8_t *>(static_cast<uintptr_t>(CRC_BASE + CRC_DR));
  while (data < end) {
    *drByte = *data++;
  }

  uint32_t result = read32(CRC_BASE + CRC_DR);

  if (!initialCRCEngineState) {
    modify32(RCC_BASE + RCC_AHB4ENR, 1u << 19, 0);
  }
  return result;
}

uint32_t crc32Word(const uint32_t * data, size_t length) {
  return crc32Byte(reinterpret_cast<const uint8_t *>(data), length * sizeof(uint32_t));
}

}
