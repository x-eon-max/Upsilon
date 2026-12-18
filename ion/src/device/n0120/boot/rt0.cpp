#include <stdint.h>
#include <string.h>
#include <ion.h>
#include <ion/led.h>
#include <ion/storage.h>
#include <ion/internal_storage.h>
#include <boot/isr.h>
#include <drivers/board.h>
#include <drivers/rtc.h>
#include <drivers/reset.h>
#include <drivers/timing.h>
#include <drivers/bldata.h>

typedef void (*cxx_constructor)();

extern "C" {
  extern char _data_section_start_flash;
  extern char _data_section_start_ram;
  extern char _data_section_end_ram;
  extern char _bss_section_start_ram;
  extern char _static_storage_start;
  extern char _static_storage_end;
  extern char _bss_section_end_ram;
  extern cxx_constructor _init_array_start;
  extern cxx_constructor _init_array_end;

  extern char _isr_vector_table_start_flash;
  extern char _isr_vector_table_start_ram;
  extern char _isr_vector_table_end_ram;
}

void __attribute__((noinline)) abort() {
#ifdef NDEBUG
  Ion::Device::Reset::core();
#else
  while (1) {
  }
#endif
}

static void __attribute__((noinline)) external_flash_start() {
  /* Init peripherals. Backlight is initialized after POST/onboarding or
   * before switching to the home app. */
  Ion::Device::Board::initPeripherals(false);
  return ion_main(0, nullptr);
}

static void __attribute__((noinline)) jump_to_external_flash() {
  external_flash_start();
}

void __attribute__((noinline)) start() {
  /* Enable FPU before any floating-point instructions can execute. */
  Ion::Device::Board::initFPU();

  /* Copy .data from external flash to AXI SRAM. */
  size_t dataSectionLength = (&_data_section_end_ram - &_data_section_start_ram);
  memcpy(&_data_section_start_ram, &_data_section_start_flash, dataSectionLength);

  /* Zero-initialize .bss in AXI SRAM. */
  size_t bssSectionLength = (&_bss_section_end_ram - &_bss_section_start_ram);
  memset(&_bss_section_start_ram, 0, bssSectionLength);

  if (&_init_array_start != &_init_array_end) {
    abort();
  }

  /* Copy ISR vector table to 1024-byte-aligned AXI SRAM. */
  size_t isrSectionLength = (&_isr_vector_table_end_ram - &_isr_vector_table_start_ram);
  memcpy(&_isr_vector_table_start_ram, &_isr_vector_table_start_flash, isrSectionLength);

  Ion::Device::Board::init();

  jump_to_external_flash();

  abort();
}

void __attribute__((noinline)) __attribute__((section(".recovery_boot"))) __attribute__((used)) recovery_start() {
  Ion::Device::Board::initFPU();

  bool isRecovering = Ion::Device::BootloaderSharedData::sharedBootloaderData()->storageAddress() != 0;

  if (isRecovering) {
    uint32_t address = Ion::Device::BootloaderSharedData::sharedBootloaderData()->storageAddress();
    uint32_t size = Ion::Device::BootloaderSharedData::sharedBootloaderData()->storageSize();

    memcpy(&_static_storage_start, reinterpret_cast<void *>(address), size);

    size_t dataSectionLength = (&_data_section_end_ram - &_data_section_start_ram);
    memcpy(&_data_section_start_ram, &_data_section_start_flash, dataSectionLength);

    size_t bssSectionLength = (&_bss_section_end_ram - &_static_storage_end);
    memset(&_static_storage_end, 0, bssSectionLength);
  } else {
    size_t dataSectionLength = (&_data_section_end_ram - &_data_section_start_ram);
    memcpy(&_data_section_start_ram, &_data_section_start_flash, dataSectionLength);
    size_t bssSectionLength = (&_bss_section_end_ram - &_bss_section_start_ram);
    memset(&_bss_section_start_ram, 0, bssSectionLength);
  }

  if (&_init_array_start != &_init_array_end) {
    abort();
  }

  size_t isrSectionLength = (&_isr_vector_table_end_ram - &_isr_vector_table_start_ram);
  memcpy(&_isr_vector_table_start_ram, &_isr_vector_table_start_flash, isrSectionLength);

  Ion::Device::Board::init();

  jump_to_external_flash();

  abort();
}

void __attribute__((interrupt, noinline)) isr_systick() {
  auto t = Ion::Device::Timing::MillisElapsed;
  t++;
  Ion::Device::Timing::MillisElapsed = t;
}

extern "C" void __attribute__((noinline, naked)) svcall_handler(void) {
  __asm volatile(
    "tst lr, #4         \n"
    "ite eq             \n"
    "mrseq r0, msp      \n"
    "mrsne r0, psp      \n"
    "b svcall_handler_c \n"
  );
}
