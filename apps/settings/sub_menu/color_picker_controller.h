#ifndef SETTINGS_COLOR_PICKER_CONTROLLER_H
#define SETTINGS_COLOR_PICKER_CONTROLLER_H

#include <escher.h>
#include <escher/custom_theme.h>

namespace Settings {

class ColorPickerView : public View {
public:
  enum class Target : uint8_t {
    ThemeSlot = 0,
    LedColor = 1
  };

  constexpr static int k_cols = 24;
  constexpr static int k_rows = 13;

  ColorPickerView();
  void setThemeSlot(CustomTheme::Slot slot);
  void setLedTarget();
  void setCursor(int col, int row);
  int col() const { return m_col; }
  int row() const { return m_row; }
  KDColor selectedColor() const { return colorAt(m_col, m_row); }
  void selectNearestColor(KDColor target);
  void drawRect(KDContext * ctx, KDRect rect) const override;

  static KDColor colorAt(int col, int row);
private:
  constexpr static KDCoordinate k_gridX = 10;
  constexpr static KDCoordinate k_gridY = 10;
  constexpr static KDCoordinate k_cellW = 8;
  constexpr static KDCoordinate k_cellH = 11;
  constexpr static KDCoordinate k_gridW = k_cols * k_cellW;
  constexpr static KDCoordinate k_gridH = k_rows * k_cellH;
  constexpr static KDCoordinate k_panelX = k_gridX + k_gridW + 10;
  constexpr static KDCoordinate k_panelW = 98;

  KDRect cellRect(int col, int row) const;
  KDRect panelRect() const;

  Target m_target;
  CustomTheme::Slot m_slot;
  int m_col;
  int m_row;
};

class ColorPickerController : public ViewController {
public:
  ColorPickerController(Responder * parentResponder);
  View * view() override { return &m_view; }
  DisplayParameter displayParameter() override { return DisplayParameter::DoNotShowOwnTitle; }
  void setSlot(CustomTheme::Slot slot);
  void setLedTarget();
  void viewWillAppear() override;
  void viewDidDisappear() override;
  void didBecomeFirstResponder() override;
  bool handleEvent(Ion::Events::Event event) override;
  TELEMETRY_ID("ColorPicker");
private:
  ColorPickerView m_view;
  ColorPickerView::Target m_target;
  CustomTheme::Slot m_slot;
};

}

#endif
