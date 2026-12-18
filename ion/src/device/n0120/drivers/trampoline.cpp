#include <drivers/trampoline.h>
#include <regs/stm32h725.h>

namespace Ion {
namespace Device {
namespace Trampoline {

uint32_t address(int index) {
  return H725::TrampolineStart + sizeof(void *) * index;
}

}
}
}
