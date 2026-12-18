#include <drivers/timing.h>
#include <ion/timing.h>
#include <regs/regs.h>

namespace {

constexpr uint32_t k_cpuFrequencyMHz = 540u;

static inline void ensureDWTEnabled() {
  using namespace Ion::Device::H725;
  if ((read32(DEMCR_ADDR) & (1u << 24)) == 0u || (read32(DWT_CTRL_ADDR) & 1u) == 0u) {
    modify32(DEMCR_ADDR, 0u, 1u << 24); // TRCENA
    write32(DWT_LAR_ADDR, 0xC5ACCE55u); // Unlock DWT on Cortex-M7
    modify32(DWT_CTRL_ADDR, 0u, 1u);    // CYCCNTENA
  }
}

} // namespace

namespace Ion {
namespace Timing {

using namespace Device::Timing;

void usleep(uint32_t us) {
  ensureDWTEnabled();
  // Loop in <=1s chunks (540M cycles < 2^31) to prevent 32-bit overflow.
  constexpr uint32_t k_maxChunkUs = 1000000u;
  while (us > 0u) {
    uint32_t chunk = (us > k_maxChunkUs) ? k_maxChunkUs : us;
    uint32_t cycles = chunk * k_cpuFrequencyMHz;
    uint32_t start = Device::H725::read32(Device::H725::DWT_CYCCNT_ADDR);
    while (static_cast<uint32_t>(Device::H725::read32(Device::H725::DWT_CYCCNT_ADDR) - start) < cycles) {
    }
    us -= chunk;
  }
}

void msleep(uint32_t ms) {
  constexpr uint32_t k_maxChunkMs = 1000u;
  while (ms > 0u) {
    uint32_t chunk = (ms > k_maxChunkMs) ? k_maxChunkMs : ms;
    usleep(chunk * 1000u);
    ms -= chunk;
  }
}

uint64_t millis() {
  return MillisElapsed;
}

}
}

namespace Ion {
namespace Device {
namespace Timing {

using namespace Regs;

volatile uint64_t MillisElapsed = 0;

void init() {
  ensureDWTEnabled();

  setSysTickFrequency(static_cast<int>(k_cpuFrequencyMHz));

  // Reduce SVCall handler priority to prevent blocking SysTicks (visible when running NWA apps)
  SCB.SHPR2()->setPRI11(0x80);

  // CLKSOURCE = AHB (processor clock = 540 MHz)
  CORTEX.SYST_CSR()->setCLKSOURCE(CORTEX::SYST_CSR::CLKSOURCE::AHB);
  CORTEX.SYST_CSR()->setTICKINT(true);
  CORTEX.SYST_CSR()->setENABLE(true);
}

void shutdown() {
  CORTEX.SYST_CSR()->setENABLE(false);
  CORTEX.SYST_CSR()->setTICKINT(false);
}

void setSysTickFrequency(int frequencyInMHz) {
  /* SysTick clock source is the processor clock (540 MHz).
   * For a 1 ms tick: RELOAD = frequencyInMHz * 1000 - 1 (539999 at 540 MHz). */
  uint32_t sysTicksPerMillisecond = static_cast<uint32_t>(frequencyInMHz) * 1000u;
  CORTEX.SYST_RVR()->setRELOAD(sysTicksPerMillisecond - 1u);
  CORTEX.SYST_CVR()->setCURRENT(0);
}

}
}
}
