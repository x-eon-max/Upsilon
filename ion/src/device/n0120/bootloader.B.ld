/* Linker script for NumWorks N0120 Slot B (LibreCalc bootloader) */

MEMORY {
  /* AXI SRAM (320 KiB), keeping DTCM (0x20000000..0x20020000) untouched for the bootloader */
  SRAM (rw)  : ORIGIN = 0x24000000, LENGTH = 320K
  /* Slot B external flash (0x90400000..0x907F0000; 0x907F0000..0x90800000 reserved for persisting bytes) */
  FLASH (rx) : ORIGIN = 0x90400000, LENGTH = 0x3F0000
}

STACK_SIZE = 32K;
/* In Slot B all sectors are 64 KiB; isolate exam mode in its own 64 KiB sector after the header sector. */
EXAM_MODE_SECTOR_OFFSET = 64K;
EXAM_MODE_SECTOR_SIZE = 64K;
USERLAND_OFFSET = 128K;
EXTERNAL_APPS_FLASH_END = 0x907EFFFF;

INCLUDE ion/src/device/n0120/bootloader_common.ld;
