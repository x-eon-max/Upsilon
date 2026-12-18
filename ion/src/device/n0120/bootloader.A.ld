/* Linker script for NumWorks N0120 Slot A (LibreCalc bootloader) */

MEMORY {
  /* AXI SRAM (320 KiB), keeping DTCM (0x20000000..0x20020000) untouched for the bootloader */
  SRAM (rw)  : ORIGIN = 0x24000000, LENGTH = 320K
  /* Slot A external flash (0x90000000..0x903F0000; 0x903F0000..0x90400000 reserved for persisting bytes) */
  FLASH (rx) : ORIGIN = 0x90000000, LENGTH = 0x3F0000
}

STACK_SIZE = 32K;
EXAM_MODE_SECTOR_OFFSET = 4K;
EXAM_MODE_SECTOR_SIZE = 4K;
USERLAND_OFFSET = 64K;
/* Allow full external flash (up to ~5.9 MiB from 0x90200000) for large Upsilon-External archives
 * while still protecting the running Slot A firmware (0x90000000.._m_externalAppsFlashStart)
 * and the final 64 KiB sector (0x907F0000..0x907FFFFF). */
EXTERNAL_APPS_FLASH_END = 0x907EFFFF;

INCLUDE ion/src/device/n0120/bootloader_common.ld;
