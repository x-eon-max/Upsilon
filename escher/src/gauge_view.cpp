#include <escher/gauge_view.h>
#include <escher/palette.h>
#include <escher/window.h>
#include <ion.h>

const uint8_t gaugeIndicatorMask[GaugeView::k_indicatorDiameter][GaugeView::k_indicatorDiameter] = {
  {0xFF, 0xFF, 0xE1, 0x0C, 0x00, 0x00, 0x0C, 0xE1, 0xFF, 0xFF},
  {0xFF, 0x45, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x45, 0xFF},
  {0xE1, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0xE1},
  {0x0C, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x0C},
  {0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00},
  {0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00},
  {0x0C, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x0C},
  {0xE1, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0xE1},
  {0xFF, 0x45, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x45, 0xFF},
  {0xFF, 0xFF, 0xE1, 0x0C, 0x00, 0x00, 0x0C, 0xE1, 0xFF, 0xFF},
};

GaugeView::GaugeView() :
  m_level(1),
  m_backgroundColor(Palette::ListCellBackground),
  m_drawnOrigin(KDPointZero),
  m_hasBeenDrawn(false)
{
}

float GaugeView::level() {
  return m_level;
}

void GaugeView::setLevel(float level) {
  level = level < 0 ? 0 : level;
  level = level > 1 ? 1 : level;
  if (m_level != level) {
    float oldLevel = m_level;
    if (Window::animationsEnabled() && m_hasBeenDrawn &&
        Ion::Events::repetitionFactor() <= 1 &&
        window() != nullptr && !bounds().isEmpty() && absoluteOrigin() == m_drawnOrigin) {
      KDPoint absOrigin = absoluteOrigin();
      KDRect absClip = absoluteVisibleFrame();
      if (!absClip.isEmpty()) {
        KDContext * ctx = KDIonContext::sharedContext();
        constexpr uint32_t k_gaugeDurationMs = 120;
        uint64_t initialKeys = static_cast<uint64_t>(Ion::Keyboard::scan());
        uint64_t startTime = Ion::Timing::millis();
        while (true) {
          uint64_t nowKeys = static_cast<uint64_t>(Ion::Keyboard::scan());
          if (nowKeys == 0) {
            initialKeys = 0;
          } else if ((nowKeys & ~initialKeys) != 0) {
            break;
          }
          uint64_t elapsed = (Ion::Timing::millis() - startTime) + 16;
          if (elapsed >= k_gaugeDurationMs) {
            break;
          }
          float u = 1.0f - static_cast<float>(elapsed) / static_cast<float>(k_gaugeDurationMs);
          float progress = 1.0f - u * u * u;
          float curLevel = oldLevel + (level - oldLevel) * progress;
          Ion::Display::waitForVBlank();
          ctx->setOrigin(absOrigin);
          ctx->setClippingRect(absClip);
          drawLevel(ctx, curLevel);
        }
      }
    }
    m_level = level;
    markRectAsDirty(bounds());
  }
}

void GaugeView::setBackgroundColor(KDColor color) {
  if (m_backgroundColor != color) {
    m_backgroundColor = color;
    markRectAsDirty(bounds());
  }
}

void GaugeView::drawLevel(KDContext * ctx, float level) const {
  ctx->fillRect(bounds(), m_backgroundColor);
  /* Draw the gauge centered vertically on all the width available */
  KDCoordinate width = bounds().width()-k_indicatorDiameter;
  KDCoordinate height =  bounds().height();
  KDColor gaugeIndicatorWorkingBuffer[GaugeView::k_indicatorDiameter*GaugeView::k_indicatorDiameter];

  ctx->fillRect(KDRect(k_indicatorDiameter/2, (height-k_thickness)/2, width*level, k_thickness), Palette::ControlEnabled);
  ctx->fillRect(KDRect(k_indicatorDiameter/2+width*level, (height-k_thickness)/2, width*(1.0f-level), k_thickness), Palette::ControlDisabled);
  KDRect frame(width*level, (height-k_indicatorDiameter)/2, k_indicatorDiameter, k_indicatorDiameter);
  ctx->blendRectWithMask(frame, Palette::Control, (const uint8_t *)gaugeIndicatorMask, gaugeIndicatorWorkingBuffer);
}

void GaugeView::drawRect(KDContext * ctx, KDRect rect) const {
  m_drawnOrigin = absoluteOrigin();
  m_hasBeenDrawn = true;
  drawLevel(ctx, m_level);
}

KDSize GaugeView::minimalSizeForOptimalDisplay() const {
  return KDSize(12*k_indicatorDiameter, k_indicatorDiameter);
}
