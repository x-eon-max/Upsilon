#include <drivers/external_flash.h>
#include <drivers/config/external_flash.h>
#include <drivers/trampoline.h>

namespace Ion {
namespace Device {
namespace ExternalFlash {

void init() {
  // LibreCalc initializes and memory-maps OCTOSPI1 at 0x90000000 before boot.
}

void shutdown() {
  // External flash remains memory-mapped for XIP execution.
}

void MassErase() {
  // Mass erase is disabled under the LibreCalc bootloader.
}

int SectorAtAddress(uint32_t offset) {
  if (offset < 0x8000u) {
    return static_cast<int>(offset >> 12);
  }
  if (offset < 0x10000u) {
    return 8;
  }
  if (offset < FlashAddressSpaceSize) {
    return 8 + static_cast<int>(offset >> 16);
  }
  return -1;
}

void EraseSector(int i) {
  if (i < 0 || i >= Config::NumberOfSectors) {
    return;
  }
  typedef void (*EraseSectorFn)(uint32_t);
  EraseSectorFn eraseSector = *reinterpret_cast<EraseSectorFn const *>(
      static_cast<uintptr_t>(Trampoline::address(Trampoline::ExternalFlashEraseSector)));
  asm volatile("cpsid if" ::: "memory");
  eraseSector(static_cast<uint32_t>(i));
  asm volatile("cpsie if" ::: "memory");
}

void WriteMemory(uint8_t * destination, const uint8_t * source, size_t length) {
  if (length == 0) {
    return;
  }
  typedef void (*WriteMemoryFn)(uint8_t *, const uint8_t *, size_t);
  WriteMemoryFn writeMemory = *reinterpret_cast<WriteMemoryFn const *>(
      static_cast<uintptr_t>(Trampoline::address(Trampoline::ExternalFlashWriteMemory)));
  asm volatile("cpsid if" ::: "memory");
  writeMemory(destination, source, length);
  asm volatile("cpsie if" ::: "memory");
}

void JDECid(uint8_t * manufacturerID, uint8_t * memoryType, uint8_t * capacityType) {
  // Cannot unmap XIP external flash without a dedicated bootloader trampoline.
  if (manufacturerID != nullptr) {
    *manufacturerID = 0;
  }
  if (memoryType != nullptr) {
    *memoryType = 0;
  }
  if (capacityType != nullptr) {
    *capacityType = 0;
  }
}

void LockSlotA() {
}

void LockSlotB() {
}

}
}
}
