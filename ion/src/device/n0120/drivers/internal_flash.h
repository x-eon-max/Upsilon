#ifndef ION_DEVICE_N0120_INTERNAL_FLASH_H
#define ION_DEVICE_N0120_INTERNAL_FLASH_H

#include <stddef.h>
#include <stdint.h>

namespace Ion {
namespace Device {
namespace InternalFlash {

void MassErase();

int SectorAtAddress(uint32_t address);
void EraseSector(int i);

void WriteMemory(uint8_t * destination, uint8_t * source, size_t length);

void EnableProtection();
void DisableProtection();
void SetSectorProtection(int i, bool protect);
void EnableSessionLock();
void EnableFlashInterrupt();
void ClearErrors();

typedef uint32_t MemoryAccessType;

}
}
}

#endif
