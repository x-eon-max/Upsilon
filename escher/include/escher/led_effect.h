#ifndef ESCHER_LED_EFFECT_H
#define ESCHER_LED_EFFECT_H

#include <kandinsky/color.h>
#include <stdint.h>

class LedEffect {
public:
  enum class Mode : uint8_t {
    Auto = 0,
    Solid = 1,
    Breathing = 2,
    Rainbow = 3,
    Off = 4,
    Count = 5
  };

  constexpr static int MinSpeed = 1;
  constexpr static int MaxSpeed = 5;
  constexpr static int MinBrightness = 1;
  constexpr static int MaxBrightness = 10;

  static Mode mode();
  static void setMode(Mode mode);
  static void cycleMode(int delta);

  static KDColor color();
  static void setColor(KDColor color);

  static int speed();
  static void setSpeed(int speed);

  static int brightness();
  static void setBrightness(int brightness);

  static bool isAnimated();
  static void setSuspended(bool suspended);
  static void setPreviewActive(bool active);
  static void previewColor(KDColor color);
  static void applyNow();
  static void tick();
};

#endif
