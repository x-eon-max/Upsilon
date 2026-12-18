#ifndef ION_DEVICE_N0120_CONFIG_EXTERNAL_FLASH_H
#define ION_DEVICE_N0120_CONFIG_EXTERNAL_FLASH_H

#include <stdint.h>

namespace Ion {
namespace Device {
namespace ExternalFlash {
namespace Config {

constexpr static uint32_t StartAddress = 0x90000000;
constexpr static uint32_t EndAddress = 0x90800000;

constexpr static int NumberOf4KSectors = 8;
constexpr static int NumberOf32KSectors = 1;
constexpr static int NumberOf64KSectors = 128 - 1;
constexpr static int NumberOfSectors = NumberOf4KSectors + NumberOf32KSectors + NumberOf64KSectors;

}
}
}
}

#endif
