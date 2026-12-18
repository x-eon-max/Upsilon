#ifndef SETTINGS_CUSTOM_THEME_CONTROLLER_H
#define SETTINGS_CUSTOM_THEME_CONTROLLER_H

#include "generic_sub_controller.h"
#include "color_picker_controller.h"
#include <escher/custom_theme.h>

namespace Settings {

class ColorSwatchView : public View {
public:
  ColorSwatchView();
  void setColor(KDColor color, bool highlighted);
  void setHighlighted(bool highlighted);
  void drawRect(KDContext * ctx, KDRect rect) const override;
  KDSize minimalSizeForOptimalDisplay() const override;
private:
  constexpr static KDCoordinate k_swatchW = 24;
  constexpr static KDCoordinate k_swatchH = 14;
  KDColor m_color;
  bool m_highlighted;
};

class CustomColorCell : public TableCell {
public:
  CustomColorCell();
  View * labelView() const override { return const_cast<MessageTextView *>(&m_labelView); }
  View * subAccessoryView() const override { return const_cast<ColorSwatchView *>(&m_swatchView); }
  View * accessoryView() const override { return const_cast<ChevronView *>(&m_chevronView); }
  void setHighlighted(bool highlight) override;
  void setMessageAndColor(I18n::Message message, KDColor color);
private:
  MessageTextView m_labelView;
  ColorSwatchView m_swatchView;
  ChevronView m_chevronView;
};

class CustomThemeController : public GenericSubController {
public:
  CustomThemeController(Responder * parentResponder);
  const char * title() override;
  bool handleEvent(Ion::Events::Event event) override;
  int numberOfRows() const override;
  int typeAtLocation(int i, int j) override;
  HighlightCell * reusableCell(int index, int type) override;
  int reusableCellCount(int type) override;
  void willDisplayCellForIndex(HighlightCell * cell, int index) override;
  TELEMETRY_ID("CustomTheme");
private:
  constexpr static int k_numberOfColorSlots = static_cast<int>(CustomTheme::Slot::Count);
  constexpr static int k_iconsRowIndex = k_numberOfColorSlots;
  constexpr static int k_copyCurrentRowIndex = k_numberOfColorSlots + 1;
  CustomColorCell m_colorCells[k_numberOfColorSlots];
  MessageTableCellWithBuffer m_iconsCell;
  MessageTableCell<> m_copyCurrentCell;
  ColorPickerController m_colorPickerController;
};

}

#endif
