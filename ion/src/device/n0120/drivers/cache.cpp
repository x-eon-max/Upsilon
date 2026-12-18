#include "cache.h"
#include <assert.h>

namespace Ion {
namespace Device {
namespace Cache {

using namespace Regs;

static void privateCleanInvalidateDisableDCache(bool clean, bool invalidate, bool disable) {
  // Select Level 1 data cache
  CORTEX.CSSELR()->set(0);
  dsb();

  if (disable) {
    CORTEX.CCR()->setDC(false);
    dsb();
  }

  volatile CORTEX::DCSW * target = nullptr;
  if (clean && invalidate) {
    target = CORTEX.DCCISW();
  } else if (clean) {
    target = CORTEX.DCCSW();
  } else {
    assert(invalidate);
    target = CORTEX.DCISW();
  }

  class CORTEX::CCSIDR ccsidr = CORTEX.CCSIDR()->get();
  uint32_t sets = ccsidr.getNUMSETS();
  uint32_t ways = ccsidr.getASSOCIATIVITY();

  for (int set = sets; set >= 0; set--) {
    for (int way = ways; way >= 0; way--) {
      class CORTEX::DCSW dcsw;
      dcsw.setSET(set);
      dcsw.setWAY(way);
      target->set(dcsw);
    }
  }

  dsb();
  isb();
}

void enable() {
  enableICache();
  enableDCache();
}

void disable() {
  disableICache();
  disableDCache();
}

void invalidateDCache() {
  privateCleanInvalidateDisableDCache(false, true, false);
}

void cleanDCache() {
  privateCleanInvalidateDisableDCache(true, false, false);
}

void enableDCache() {
  if (CORTEX.CCR()->getDC()) {
    return;
  }
  invalidateDCache();
  CORTEX.CCR()->setDC(true);
  dsb();
  isb();
}

void disableDCache() {
  if (!CORTEX.CCR()->getDC()) {
    return;
  }
  privateCleanInvalidateDisableDCache(true, true, true);
}

void invalidateICache() {
  dsb();
  isb();
  CORTEX.ICIALLU()->set(0);
  dsb();
  isb();
}

void enableICache() {
  if (CORTEX.CCR()->getIC()) {
    return;
  }
  invalidateICache();
  CORTEX.CCR()->setIC(true);
  dsb();
  isb();
}

void disableICache() {
  if (!CORTEX.CCR()->getIC()) {
    return;
  }
  dsb();
  isb();
  CORTEX.CCR()->setIC(false);
  CORTEX.ICIALLU()->set(0);
  dsb();
  isb();
}

}
}
}
