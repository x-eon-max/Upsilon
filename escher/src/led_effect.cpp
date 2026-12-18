#include <escher/led_effect.h>
#include <ion/led.h>
#include <ion/timing.h>
#include <cmath>

namespace {

LedEffect::Mode s_mode = LedEffect::Mode::Auto;
KDColor s_color = KDColor::RGB24(0x00A8FF);
int s_speed = 3;       // 1..5
int s_brightness = 10; // 1..10 (10%..100%)
bool s_suspended = false;
bool s_previewActive = false;
uint64_t s_lastUpdateMs = 0;

static KDColor scaleBrightness(KDColor c, float factor) {
  if (factor <= 0.0f) {
    return KDColorBlack;
  }
  if (factor > 1.0f) {
    factor = 1.0f;
  }
  uint8_t r = static_cast<uint8_t>(c.red() * factor + 0.5f);
  uint8_t g = static_cast<uint8_t>(c.green() * factor + 0.5f);
  uint8_t b = static_cast<uint8_t>(c.blue() * factor + 0.5f);
  return KDColor::RGB888(r, g, b);
}

static KDColor hsvColor(float hueDeg, float brightnessFactor) {
  float h = hueDeg;
  while (h >= 360.0f) {
    h -= 360.0f;
  }
  while (h < 0.0f) {
    h += 360.0f;
  }
  int sector = static_cast<int>(h / 60.0f) % 6;
  float f = (h / 60.0f) - static_cast<float>(sector);
  float v = brightnessFactor;
  if (v < 0.0f) v = 0.0f;
  if (v > 1.0f) v = 1.0f;
  float q = v * (1.0f - f);
  float t = v * f;

  float r = 0.0f, g = 0.0f, b = 0.0f;
  switch (sector) {
    case 0: r = v; g = t; b = 0.0f; break;
    case 1: r = q; g = v; b = 0.0f; break;
    case 2: r = 0.0f; g = v; b = t; break;
    case 3: r = 0.0f; g = q; b = v; break;
    case 4: r = t; g = 0.0f; b = v; break;
    default: r = v; g = 0.0f; b = q; break;
  }
  return KDColor::RGB888(
    static_cast<uint8_t>(r * 255.0f + 0.5f),
    static_cast<uint8_t>(g * 255.0f + 0.5f),
    static_cast<uint8_t>(b * 255.0f + 0.5f));
}

static uint32_t cyclePeriodMs(bool isRainbow) {
  // Speed 1..5: slow -> fast
  static constexpr uint32_t k_breathPeriods[5] = {4200, 3000, 2200, 1500, 950};
  static constexpr uint32_t k_rainbowPeriods[5] = {9000, 6200, 4200, 2600, 1500};
  int idx = s_speed - 1;
  if (idx < 0) idx = 0;
  if (idx > 4) idx = 4;
  return isRainbow ? k_rainbowPeriods[idx] : k_breathPeriods[idx];
}

} // namespace

LedEffect::Mode LedEffect::mode() {
  return s_mode;
}

void LedEffect::setMode(Mode mode) {
  s_mode = mode;
  s_lastUpdateMs = 0;
  applyNow();
}

void LedEffect::cycleMode(int delta) {
  constexpr int count = static_cast<int>(Mode::Count);
  int idx = (static_cast<int>(s_mode) + delta) % count;
  if (idx < 0) {
    idx += count;
  }
  setMode(static_cast<Mode>(idx));
}

KDColor LedEffect::color() {
  return s_color;
}

void LedEffect::setColor(KDColor color) {
  s_color = color;
  s_lastUpdateMs = 0;
  applyNow();
}

int LedEffect::speed() {
  return s_speed;
}

void LedEffect::setSpeed(int speed) {
  if (speed < MinSpeed) speed = MinSpeed;
  if (speed > MaxSpeed) speed = MaxSpeed;
  s_speed = speed;
}

int LedEffect::brightness() {
  return s_brightness;
}

void LedEffect::setBrightness(int brightness) {
  if (brightness < MinBrightness) brightness = MinBrightness;
  if (brightness > MaxBrightness) brightness = MaxBrightness;
  s_brightness = brightness;
  s_lastUpdateMs = 0;
  applyNow();
}

bool LedEffect::isAnimated() {
  return !s_suspended && !s_previewActive &&
    (s_mode == Mode::Breathing || s_mode == Mode::Rainbow);
}

void LedEffect::setSuspended(bool suspended) {
  s_suspended = suspended;
  if (!s_suspended) {
    s_lastUpdateMs = 0;
    applyNow();
  }
}

void LedEffect::setPreviewActive(bool active) {
  s_previewActive = active;
  if (!active) {
    s_lastUpdateMs = 0;
    applyNow();
  }
}

void LedEffect::previewColor(KDColor color) {
  if (s_suspended) {
    return;
  }
  float bright = static_cast<float>(s_brightness) / static_cast<float>(MaxBrightness);
  Ion::LED::setColor(scaleBrightness(color, bright));
}

void LedEffect::applyNow() {
  if (s_suspended || s_previewActive) {
    return;
  }
  float bright = static_cast<float>(s_brightness) / static_cast<float>(MaxBrightness);
  switch (s_mode) {
    case Mode::Auto:
      Ion::LED::updateColorWithPlugAndCharge();
      break;
    case Mode::Solid:
      Ion::LED::setColor(scaleBrightness(s_color, bright));
      break;
    case Mode::Off:
      Ion::LED::setColor(KDColorBlack);
      break;
    case Mode::Breathing:
    case Mode::Rainbow:
      tick();
      break;
    default:
      break;
  }
}

void LedEffect::tick() {
  if (!isAnimated()) {
    return;
  }
  uint64_t now = Ion::Timing::millis();
  if (s_lastUpdateMs != 0 && (now - s_lastUpdateMs) < 20) {
    return;
  }
  s_lastUpdateMs = now;

  float bright = static_cast<float>(s_brightness) / static_cast<float>(MaxBrightness);
  if (s_mode == Mode::Breathing) {
    uint32_t period = cyclePeriodMs(false);
    float phase = static_cast<float>(now % period) / static_cast<float>(period);
    // Smooth cosine breath curve (0.04 .. 1.0 so it pulses gracefully)
    float wave = 0.5f - 0.5f * cosf(phase * 6.2831853f);
    // Slight gamma feel for human eye perception on LEDs
    float level = 0.04f + 0.96f * (wave * wave);
    Ion::LED::setColor(scaleBrightness(s_color, bright * level));
  } else if (s_mode == Mode::Rainbow) {
    uint32_t period = cyclePeriodMs(true);
    float hue = (static_cast<float>(now % period) / static_cast<float>(period)) * 360.0f;
    Ion::LED::setColor(hsvColor(hue, bright));
  }
}
