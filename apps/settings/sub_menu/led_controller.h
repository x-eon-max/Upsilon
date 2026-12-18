#ifndef SETTINGS_LED_CONTROLLER_H
#define SETTINGS_LED_CONTROLLER_H

#include "generic_sub_controller.h"
#include "custom_theme_controller.h"
#include "color_picker_controller.h"
#include <escher/led_effect.h>

namespace Settings {

class LedController : public GenericSubController {
public:
  LedController(Responder * parentResponder);
  const char * title() override;
  bool handleEvent(Ion::Events::Event event) override;
  int numberOfRows() const override;
  int typeAtLocation(int i, int j) override;
  HighlightCell * reusableCell(int index, int type) override;
  int reusableCellCount(int type) override;
  void willDisplayCellForIndex(HighlightCell * cell, int index) override;
  static I18n::Message messageForMode(LedEffect::Mode mode);
  TELEMETRY_ID("LED");
private:
  constexpr static int k_modeRow = 0;
  constexpr static int k_colorRow = 1;
  constexpr static int k_speedRow = 2;
  constexpr static int k_brightnessRow = 3;
  constexpr static int k_numberOfRows = 4;

  MessageTableCellWithBuffer m_modeCell;
  CustomColorCell m_colorCell;
  MessageTableCellWithGauge m_speedCell;
  MessageTableCellWithGauge m_brightnessCell;
  ColorPickerController m_colorPickerController;
};

}

#endif
