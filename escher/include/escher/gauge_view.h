#ifndef ESCHER_GAUGE_VIEW_H
#define ESCHER_GAUGE_VIEW_H

#include <escher/transparent_view.h>

class GaugeView : public TransparentView {
public:
  GaugeView();
  float level();
  void setLevel(float level);
  void setBackgroundColor(KDColor color);
  void drawRect(KDContext * ctx, KDRect rect) const override;
  KDSize minimalSizeForOptimalDisplay() const override;
  constexpr static KDCoordinate k_indicatorDiameter = 10;
private:
  constexpr static KDCoordinate k_thickness = 2;
  void drawLevel(KDContext * ctx, float level) const;
  float m_level;
  KDColor m_backgroundColor;
  mutable KDPoint m_drawnOrigin;
  mutable bool m_hasBeenDrawn;
};

#endif
