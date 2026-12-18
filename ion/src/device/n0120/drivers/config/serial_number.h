#ifndef ION_DEVICE_N0120_CONFIG_SERIAL_NUMBER_H
#define ION_DEVICE_N0120_CONFIG_SERIAL_NUMBER_H

#include <stdint.h>

namespace Ion {
namespace Device {
namespace SerialNumber {
namespace Config {

// STM32H725 96-bit Unique Device ID address (RM0468)
constexpr static uint32_t UniqueDeviceIDAddress = 0x1FF1E800;

}
}
}
}

#endif
