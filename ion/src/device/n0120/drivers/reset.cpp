#include <drivers/reset.h>
#include <drivers/board.h>
#include <drivers/cache.h>
#include <regs/regs.h>

namespace Ion {
namespace Device {
namespace Reset {

using namespace Regs;

volatile uint32_t STBootloaderRequest;

void core() {
  // Perform a full core reset
  Ion::Device::Cache::dsb();
  CORTEX.AIRCR()->requestReset();
  Ion::Device::Cache::dsb();
  while (true) {
    asm volatile("nop");
  }
}

void coreWhilePlugged() {
  core();
}

void jump(uint32_t jumpIsrVectorAddress) {
  /* Under LibreCalc, always perform a clean system reset rather than jumping
   * blindly to an arbitrary DFU address (e.g. after installing external apps). */
  (void)jumpIsrVectorAddress;
  core();
}

void jumpToSTBootloader() {
  STBootloaderRequest = STBootloaderMagic;
  Cache::cleanDCache();
  Cache::dsb();
  core();
  __builtin_unreachable();
}

}
}
}
