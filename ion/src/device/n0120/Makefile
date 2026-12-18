# Portable shared device sources
ion_device_src += $(addprefix ion/src/device/shared/, \
  events.cpp \
  stack.cpp \
)

ion_device_src += $(addprefix ion/src/device/shared/drivers/, \
  base64.cpp \
  bldata.cpp \
  clipboard.cpp \
  console_display.cpp:+consoledisplay \
  console_dummy.cpp:-consoledisplay \
  events_keyboard_platform.cpp \
  exam_mode.cpp \
  pcb_version.cpp \
  serial_number.cpp \
  svc_handler.cpp \
  usb_desc.cpp \
)

# USB XIP stack (safe to execute in place using LibreCalc's internal-flash trampoline)
ion_device_src += $(addprefix ion/src/device/shared/usb/, \
  dfu_xip.cpp \
  calculator.cpp \
  dfu_interface.cpp \
)

ion_device_src += $(addprefix ion/src/device/shared/usb/stack/, \
  device.cpp \
  endpoint0.cpp \
  interface.cpp \
  request_recipient.cpp \
  setup_packet.cpp \
  streamable.cpp \
)

ion_device_src += $(addprefix ion/src/device/shared/usb/stack/descriptor/, \
  bos_descriptor.cpp \
  configuration_descriptor.cpp \
  descriptor.cpp \
  device_descriptor.cpp \
  device_capability_descriptor.cpp \
  dfu_functional_descriptor.cpp \
  extended_compat_id_descriptor.cpp \
  interface_descriptor.cpp \
  language_id_string_descriptor.cpp \
  microsoft_os_string_descriptor.cpp \
  platform_device_capability_descriptor.cpp \
  string_descriptor.cpp \
  url_descriptor.cpp \
  webusb_platform_descriptor.cpp \
)

# N0120 (STM32H725) boot, platform info, and hardware drivers
ion_device_src += $(addprefix ion/src/device/n0120/boot/, \
  isr.c \
  rt0.cpp \
)

ion_device_src += $(addprefix ion/src/device/n0120/drivers/, \
  backlight.cpp \
  battery.cpp \
  board.cpp \
  cache.cpp \
  crc32.cpp \
  display.cpp \
  external_flash.cpp \
  fccid.cpp \
  flash.cpp \
  internal_flash.cpp \
  keyboard.cpp \
  led.cpp \
  power.cpp \
  random.cpp \
  reset.cpp \
  rtc.cpp \
  swd.cpp \
  timing.cpp \
  trampoline.cpp \
  usb.cpp \
  wakeup.cpp \
)

ion_device_src += ion/src/device/n0120/platform_info.cpp

$(call object_for,ion/src/device/n0120/platform_info.cpp): CXXFLAGS += $(snapshot_includes) -DAPPS_CONTAINER_APPS_DECLARATION="$(apps_declaration)" -DAPPS_CONTAINER_SNAPSHOT_DECLARATIONS="$(snapshots_declaration)" -DAPPS_CONTAINER_SNAPSHOT_CONSTRUCTORS="$(snapshots_construction)" -DAPPS_CONTAINER_SNAPSHOT_LIST="$(snapshots_list)" -DAPPS_CONTAINER_SNAPSHOT_COUNT=$(snapshots_count) -DEPSILON_APPS_NAMES=$(epsilon_app_names)

LDSCRIPT ?= ion/src/device/n0120/bootloader.A.ld
