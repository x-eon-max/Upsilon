#include <boot/isr.h>

extern const void * _stack_start;

typedef void (*ISR)(void);

/* STM32H725 vector table: 16 Cortex-M7 system exceptions + 164 external IRQs = 180 entries (720 bytes).
 * Placed at ORIGIN(FLASH) + 0x20 in Flash (where LibreCalc reads initial SP at +0x20 and Reset at +0x24)
 * and copied to 1024-byte-aligned AXI SRAM (0x24000000) for SCB->VTOR at startup. */
#define INITIALISATION_VECTOR_SIZE 180

ISR InitialisationVector[INITIALISATION_VECTOR_SIZE]
  __attribute__((section(".isr_vector_table")))
  __attribute__((used))
  = {
  (ISR)&_stack_start, // 0: Initial Stack Pointer
  start,              // 1: Reset
  0,                  // 2: NMI
  abort,              // 3: HardFault
  abort,              // 4: MemManage
  abort,              // 5: BusFault
  abort,              // 6: UsageFault
  0, 0, 0, 0,         // 7..10: Reserved
  svcall_handler,     // 11: SVCall
  0,                  // 12: DebugMonitor
  0,                  // 13: Reserved
  0,                  // 14: PendSV
  isr_systick,        // 15: SysTick
  // 16..179: External interrupts (zero-initialized; Upsilon does not enable external NVIC IRQs)
};
