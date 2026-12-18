#ifndef ION_DEVICE_N0120_DRIVERS_TRAMPOLINE_H
#define ION_DEVICE_N0120_DRIVERS_TRAMPOLINE_H

#include <stdint.h>

namespace Ion {
namespace Device {
namespace Trampoline {

/* LibreCalc places the Epsilon-compatible trampoline table at 0x0807FC00
 * (see LibreCalc/bootloader/src/epsilon_compat.rs). */
constexpr int Suspend = 0;
constexpr int ExternalFlashEraseSector = 1;
constexpr int ExternalFlashWriteMemory = 2;

uint32_t address(int index);

}
}
}

#endif
