#ifndef SETTINGS_THEME_CONTROLLER_H
#define SETTINGS_THEME_CONTROLLER_H

#include "generic_sub_controller.h"
#include "custom_theme_controller.h"

namespace Settings {

class ThemeSwatchView : public View {
public:
  ThemeSwatchView();
  void setColors(KDColor toolbar, KDColor background, KDColor accent, bool active, bool highlighted);
  void setHighlighted(bool highlighted);
  void drawRect(KDContext * ctx, KDRect rect) const override;
  KDSize minimalSizeForOptimalDisplay() const override;
private:
  constexpr static KDCoordinate k_dotSize = 6;
  constexpr static KDCoordinate k_dotMargin = 8;
  constexpr static KDCoordinate k_swatchSize = 12;
  constexpr static KDCoordinate k_border = 1;
  constexpr static KDCoordinate k_pillWidth = 3 * k_swatchSize + 2 * k_border;
  constexpr static KDCoordinate k_pillHeight = k_swatchSize + 2 * k_border;
  constexpr static KDCoordinate k_width = k_dotSize + k_dotMargin + k_pillWidth;
  constexpr static KDCoordinate k_height = k_pillHeight;
  KDColor m_toolbarColor;
  KDColor m_backgroundColor;
  KDColor m_accentColor;
  bool m_active;
  bool m_highlighted;
};

class ThemeCell : public TableCell {
public:
  ThemeCell();
  View * labelView() const override { return const_cast<PointerTextView *>(&m_labelView); }
  View * subAccessoryView() const override { return m_showChevron ? const_cast<ThemeSwatchView *>(&m_swatchView) : nullptr; }
  View * accessoryView() const override { return m_showChevron ? static_cast<View *>(const_cast<ChevronView *>(&m_chevronView)) : static_cast<View *>(const_cast<ThemeSwatchView *>(&m_swatchView)); }
  void setHighlighted(bool highlight) override;
  void setTheme(const char * name, KDColor toolbar, KDColor background, KDColor accent, bool active, bool showChevron);
private:
  PointerTextView m_labelView;
  ThemeSwatchView m_swatchView;
  ChevronView m_chevronView;
  bool m_showChevron;
};

class ThemeController : public GenericSubController {
public:
  ThemeController(Responder * parentResponder);
  bool handleEvent(Ion::Events::Event event) override;
  int numberOfRows() const override;
  HighlightCell * reusableCell(int index, int type) override;
  int reusableCellCount(int type) override;
  void willDisplayCellForIndex(HighlightCell * cell, int index) override;
  CustomThemeController * customThemeController() { return &m_customThemeController; }
  TELEMETRY_ID("Theme");
private:
  int initialSelectedRow() const override;
  constexpr static int k_numberOfReusableCells = 7;
  ThemeCell m_cells[k_numberOfReusableCells];
  CustomThemeController m_customThemeController;
};

}

#endif
