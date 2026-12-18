#ifndef ION_DEVICE_N0120_DRIVERS_KEYBOARD_H
#define ION_DEVICE_N0120_DRIVERS_KEYBOARD_H

#include <ion/keyboard.h>
#include <stdint.h>

namespace Ion {
namespace Device {
namespace Keyboard {

using namespace Ion::Keyboard;

constexpr uint8_t NumberOfRows = 9;
constexpr uint8_t NumberOfColumns = 6;

void init();
void shutdown();

inline uint8_t rowForKey(Key key) {
  return static_cast<uint8_t>(key) / NumberOfColumns;
}

inline uint8_t columnForKey(Key key) {
  return static_cast<uint8_t>(key) % NumberOfColumns;
}

void activateRow(uint8_t row);
bool columnIsActive(uint8_t column);

}
}
}

#endif
