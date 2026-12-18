#include <drivers/internal_flash.h>

namespace Ion {
namespace Device {
namespace InternalFlash {

/* Internal flash (0x08000000..0x08080000) hosts the LibreCalc bootloader.
 * Keep all operations strictly read-only / no-ops so Upsilon never modifies
 * internal flash. */

void MassErase() {
}

int SectorAtAddress(uint32_t address) {
  (void)address;
  return -1;
}

void EraseSector(int i) {
  (void)i;
}

void WriteMemory(uint8_t * destination, uint8_t * source, size_t length) {
  (void)destination;
  (void)source;
  (void)length;
}

void EnableProtection() {
}

void DisableProtection() {
}

void SetSectorProtection(int i, bool protect) {
  (void)i;
  (void)protect;
}

void EnableSessionLock() {
}

void EnableFlashInterrupt() {
}

void ClearErrors() {
}

}
}
}
