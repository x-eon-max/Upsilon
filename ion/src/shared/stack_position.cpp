#include <ion.h>

namespace Ion {

#if PLATFORM_DEVICE
extern "C" {
  extern const void * _stack_start;
}
static void * s_stackStart = const_cast<void *>(static_cast<const void *>(&_stack_start));
#else
// Stack start will be defined in ion_main.
static void * s_stackStart = nullptr;
#endif

void * stackStart() {
  assert(s_stackStart != nullptr);
  return s_stackStart;
}

void setStackStart(void * pointer) {
  assert(pointer != nullptr);
  s_stackStart = pointer;
}
}