/* Common linker script for NumWorks N0120 under the LibreCalc bootloader.
 *
 * LibreCalc slot header (32 bytes at ORIGIN(FLASH)):
 *   0x00..0x04 : schema = 2 (Epsilon-compatible)
 *   0x04..0x08 : image_length = _image_end - ORIGIN(FLASH)
 *   0x08..0x20 : KernelHeader (Magic 0xDEC00DF0, version[8], patchLevel[8], Magic 0xDEC00DF0)
 *   0x20..0x24 : Initial SP (_stack_start, 8-byte aligned in AXI_SRAM)
 *   0x24..0x28 : Reset handler (start | 1, in ORIGIN(FLASH)+0x400..ORIGIN(FLASH)+0x3F0000)
 */

BOOTLOADER_SHARED_OFFSET = 0x3D0;
ISR_VECTOR_TABLE_RAM_OFFSET = 0x400;

SECTIONS {
  .librecalc_header ORIGIN(FLASH) : {
    LONG(2);
    LONG(_image_end - ORIGIN(FLASH));
  } >FLASH

  .kernel_header ORIGIN(FLASH) + 8 : {
    KEEP(*(.kernel_header))
  } >FLASH

  /* SlotInfo MUST live at ORIGIN(SRAM) (0x24000000 on N0120) so WebDFU / upsilon.js /
   * nwlink can discover KernelHeader, UserlandHeader, storage, and externalAppsFlashStart. */
  .slot_info ORIGIN(SRAM) (NOLOAD) : {
    KEEP(*(.slot_info*))
  } >SRAM

  .bootloader_shared ORIGIN(SRAM) + BOOTLOADER_SHARED_OFFSET : AT(ORIGIN(FLASH) + 0x20 + SIZEOF(.isr_vector_table)) {
    . = ALIGN(4);
    _bootloader_shared_start = .;
    KEEP(*(.bootloader_shared))
    KEEP(*(.bootloader_shared.*))
    _bootloader_shared_end = .;
  } >SRAM

  /* STM32H725 vector table requires 1024-byte alignment in VTOR.
   * Placed at ORIGIN(SRAM) + 0x400 (0x24000400) in RAM, and at ORIGIN(FLASH) + 0x20 in Flash
   * so LibreCalc reads initial SP at +0x20 and Reset handler at +0x24. */
  .isr_vector_table ORIGIN(SRAM) + ISR_VECTOR_TABLE_RAM_OFFSET : AT(ORIGIN(FLASH) + 0x20) {
    _isr_vector_table_start_flash = LOADADDR(.isr_vector_table);
    _isr_vector_table_start_ram = .;
    KEEP(*(.isr_vector_table))
    _isr_vector_table_end_ram = .;
  } >SRAM

  .exam_mode_buffer ORIGIN(FLASH) + EXAM_MODE_SECTOR_OFFSET : {
    FILL(0xFF);
    _exam_mode_buffer_start = .;
    KEEP(*(.exam_mode_buffer))
    . = ORIGIN(FLASH) + EXAM_MODE_SECTOR_OFFSET + EXAM_MODE_SECTOR_SIZE;
    _exam_mode_buffer_end = .;
  } >FLASH

  .userland_header ORIGIN(FLASH) + USERLAND_OFFSET : {
    KEEP(*(.userland_header));
  } >FLASH

  .recovery_boot : {
    . = ALIGN(4);
    _recovery_boot_start = .;
    KEEP(*(.recovery_boot));
    _recovery_boot_end = .;
  } >FLASH

  .text : {
    . = ALIGN(4);
    *(.text)
    *(.text.*)
  } >FLASH

  .rodata : {
    *(.rodata)
    *(.rodata.*)
  } >FLASH

  .init_array : {
    . = ALIGN(4);
    _init_array_start = .;
    KEEP(*(.init_array*))
    _init_array_end = .;
  } >FLASH

  .data : {
    . = ALIGN(4);
    _data_section_start_flash = LOADADDR(.data);
    _data_section_start_ram = .;
    *(.data)
    *(.data.*)
    . = ALIGN(4);
    _data_section_end_ram = .;
  } >SRAM AT> FLASH

  _image_end = LOADADDR(.data) + SIZEOF(.data);

  .bss (NOLOAD) : {
    . = ALIGN(4);
    _bss_section_start_ram = .;
    _static_storage_start = .;
    KEEP(*(.static_storage))
    _static_storage_end = .;
    *(.bss)
    *(.bss.*)
    *(COMMON)
    . = ALIGN(4);
    _bss_section_end_ram = .;
  } >SRAM

  .heap (NOLOAD) : {
    _heap_start = .;
    . = (ORIGIN(SRAM) + LENGTH(SRAM) - STACK_SIZE);
    _heap_end = .;
  } >SRAM

  .stack (NOLOAD) : {
    . = ALIGN(8);
    _stack_end = .;
    . += STACK_SIZE;
    . = ALIGN(8);
    _stack_start = .;
  } >SRAM

  .externalApps (NOLOAD) : {
    . = ALIGN(64K);
    _m_externalAppsFlashStart = .;
  } >FLASH

  _m_externalAppsFlashEnd = EXTERNAL_APPS_FLASH_END;

  /DISCARD/ : {
    *(.ARM.exidx*)
    *(.ARM.extab*)
  }
}

ASSERT(ADDR(.slot_info) == ORIGIN(SRAM), "SlotInfo must be at 0x24000000 for N0120 WebDFU/nwlink");
ASSERT(SIZEOF(.kernel_header) == 24, "KernelHeader must be 24 bytes for LibreCalc");
ASSERT(LOADADDR(.isr_vector_table) == ORIGIN(FLASH) + 0x20, "Vector table LMA must be at +0x20");
ASSERT(ADDR(.isr_vector_table) % 0x400 == 0, "RAM vector table must be 1024-byte aligned");
ASSERT(_image_end - ORIGIN(FLASH) <= LENGTH(FLASH), "Firmware exceeds LibreCalc slot limit (0x3F0000)");
ASSERT(_stack_start % 8 == 0, "Initial stack pointer must be 8-byte aligned");
ASSERT(_stack_start <= ORIGIN(SRAM) + LENGTH(SRAM), "Stack overflows AXI SRAM");
