#include <drivers/flash.h>
#include <drivers/external_flash.h>
#include <drivers/internal_flash.h>
#include <drivers/config/external_flash.h>
#include <assert.h>

extern "C" {
  extern char _exam_mode_buffer_start;
  extern char _exam_mode_buffer_end;
  extern uint32_t _m_externalAppsFlashStart;
  extern uint8_t _m_externalAppsFlashEnd;
}

namespace Ion {
namespace Device {
namespace Flash {

namespace {

bool isAddressWritable(uint32_t address) {
  uint32_t examStart = reinterpret_cast<uint32_t>(&_exam_mode_buffer_start);
  uint32_t examEnd = reinterpret_cast<uint32_t>(&_exam_mode_buffer_end);
  if (address >= examStart && address < examEnd) {
    return true;
  }

  uint32_t extAppsStart = reinterpret_cast<uint32_t>(&_m_externalAppsFlashStart);
  uint32_t extAppsEnd = reinterpret_cast<uint32_t>(&_m_externalAppsFlashEnd);
  if (address >= extAppsStart && address <= extAppsEnd) {
    return true;
  }

  return false;
}

bool isSectorWritable(int sector) {
  if (sector < 0 || sector >= ExternalFlash::Config::NumberOfSectors) {
    return false;
  }
  uint32_t offset = 0;
  if (sector < 8) {
    offset = static_cast<uint32_t>(sector) * 0x1000u;
  } else if (sector == 8) {
    offset = 0x8000u;
  } else {
    offset = static_cast<uint32_t>(sector - 8) * 0x10000u;
  }
  return isAddressWritable(ExternalFlash::Config::StartAddress + offset);
}

} // namespace

int TotalNumberOfSectors() {
  return ExternalFlash::Config::NumberOfSectors;
}

int SectorAtAddress(uint32_t address) {
  if (!isAddressWritable(address)) {
    return -1;
  }
  if (address >= ExternalFlash::Config::StartAddress
      && address < ExternalFlash::Config::EndAddress)
  {
    return ExternalFlash::SectorAtAddress(address - ExternalFlash::Config::StartAddress);
  }
  return -1;
}

void MassErase() {
  ExternalFlash::MassErase();
}

void EraseSector(int i) {
  if (!isSectorWritable(i)) {
    return;
  }
  ExternalFlash::EraseSector(i);
}

void WriteMemory(uint8_t * destination, uint8_t * source, size_t length) {
  if (length == 0) {
    return;
  }
  uint32_t start = reinterpret_cast<uint32_t>(destination);
  uint32_t end = start + static_cast<uint32_t>(length) - 1u;
  if (end < start || !isAddressWritable(start) || !isAddressWritable(end)) {
    return;
  }
  ExternalFlash::WriteMemory(destination, source, length);
}

void DisableInternalProtection() {
  InternalFlash::DisableProtection();
}

void EnableInternalProtection() {
  InternalFlash::EnableProtection();
}

void SetInternalSectorProtection(int i, bool protect) {
  InternalFlash::SetSectorProtection(i, protect);
}

void LockInternalFlashForSession() {
  InternalFlash::EnableSessionLock();
}

void EnableInternalFlashInterrupt() {
  InternalFlash::EnableFlashInterrupt();
}

void ClearInternalFlashErrors() {
  InternalFlash::ClearErrors();
}

void LockSlotA() {
  ExternalFlash::LockSlotA();
}

void LockSlotB() {
  ExternalFlash::LockSlotB();
}

}
}
}
