#ifndef ESCHER_SWITCH_VIEW_H
#define ESCHER_SWITCH_VIEW_H

#include <escher/toggleable_view.h>
#include <escher/palette.h>


class SwitchView final : public ToggleableView {
public:
  SwitchView() : ToggleableView(), m_drawnOrigin(KDPointZero), m_hasBeenDrawn(false) {}
  /* k_switchHeight and k_switchWidth are the dimensions of the switch
   * (including the outline of the switch). */
  constexpr static KDCoordinate k_onOffSize = 12;
  constexpr static KDCoordinate k_switchHeight = 12;
  constexpr static KDCoordinate k_switchWidth = 22;
  KDSize minimalSizeForOptimalDisplay() const override { return KDSize(k_switchWidth, k_switchHeight); }
  void setState(bool state) override;
private:
  void drawRect(KDContext * ctx, KDRect rect) const override;
  void drawAtProgress(KDContext * ctx, float progress) const;
  mutable KDPoint m_drawnOrigin;
  mutable bool m_hasBeenDrawn;
};

#endif
