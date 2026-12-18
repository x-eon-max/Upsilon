#ifndef ION_DEVICE_N0120_DRIVERS_CACHE_H
#define ION_DEVICE_N0120_DRIVERS_CACHE_H

#include <regs/regs.h>

namespace Ion {
namespace Device {
namespace Cache {

void enable();
void disable();
void invalidateDCache();
void cleanDCache();
void enableDCache();
void disableDCache();
void invalidateICache();
void enableICache();
void disableICache();

static inline void dsb() {
  asm volatile("dsb" ::: "memory");
}

static inline void dmb() {
  asm volatile("dmb" ::: "memory");
}

static inline void isb() {
  asm volatile("isb" ::: "memory");
}

}
}
}

#endif
