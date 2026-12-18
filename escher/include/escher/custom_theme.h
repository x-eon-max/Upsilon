#ifndef ESCHER_CUSTOM_THEME_H
#define ESCHER_CUSTOM_THEME_H

#include <kandinsky/color.h>
#include <stdint.h>

class CustomTheme {
public:
  enum class Slot : uint8_t {
    Toolbar = 0,
    Accent = 1,
    Background = 2,
    Text = 3,
    Count = 4
  };

  static bool isActive();
  static void deactivate();
  static KDColor colorForSlot(Slot slot);
  static void setColorForSlot(Slot slot, KDColor color);
  static int iconPack();
  static void setIconPack(int pack);
  static void cycleIconPack(int delta);
  static const char * iconPackName();
  static void copyFromCurrentPalette();
  static void apply();
};

#endif
