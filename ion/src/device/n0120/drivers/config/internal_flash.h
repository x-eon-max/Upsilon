#ifndef ION_DEVICE_N0120_CONFIG_INTERNAL_FLASH_H
#define ION_DEVICE_N0120_CONFIG_INTERNAL_FLASH_H

#include <stdint.h>

namespace Ion {
namespace Device {
namespace InternalFlash {
namespace Config {

/* Internal flash hosts the LibreCalc bootloader (0x08000000..0x08080000).
 * Report 0 writable sectors so DFU / Flash::WriteMemory never modifies
 * internal flash and external flash sector indices map 1:1 to 0..135. */
constexpr static uint32_t StartAddress = 0x08000000;
constexpr static uint32_t EndAddress = 0x08000000;
constexpr static int NumberOfSectors = 0;

}
}
}
}

#endif
