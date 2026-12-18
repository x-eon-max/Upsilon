#include "custom_theme_controller.h"
#include "../main_controller.h"
#include "../../apps_container.h"
#include "../../global_preferences.h"
#include <escher/palette.h>
#include <apps/i18n.h>
#include <assert.h>

namespace Settings {

/* ColorSwatchView */

ColorSwatchView::ColorSwatchView() :
  View(),
  m_color(KDColorBlack),
  m_highlighted(false)
{
}

void ColorSwatchView::setColor(KDColor color, bool highlighted) {
  m_color = color;
  m_highlighted = highlighted;
  markRectAsDirty(bounds());
}

void ColorSwatchView::setHighlighted(bool highlighted) {
  if (m_highlighted != highlighted) {
    m_highlighted = highlighted;
    markRectAsDirty(bounds());
  }
}

void ColorSwatchView::drawRect(KDContext * ctx, KDRect rect) const {
  KDColor bg = m_highlighted ? Palette::ListCellBackgroundSelected : Palette::ListCellBackground;
  ctx->fillRect(bounds(), bg);
  KDCoordinate y = (bounds().height() - k_swatchH) / 2;
  if (y < 0) y = 0;
  ctx->strokeRect(KDRect(0, y, k_swatchW, k_swatchH), Palette::SecondaryText);
  ctx->fillRect(KDRect(1, y + 1, k_swatchW - 2, k_swatchH - 2), m_color);
}

KDSize ColorSwatchView::minimalSizeForOptimalDisplay() const {
  return KDSize(k_swatchW, k_swatchH);
}

/* CustomColorCell */

CustomColorCell::CustomColorCell() :
  TableCell(),
  m_labelView(KDFont::LargeFont, (I18n::Message)0, 0.0f, 0.5f, Palette::PrimaryText, Palette::ListCellBackground),
  m_swatchView(),
  m_chevronView()
{
}

void CustomColorCell::setHighlighted(bool highlight) {
  HighlightCell::setHighlighted(highlight);
  KDColor bg = highlight ? Palette::ListCellBackgroundSelected : Palette::ListCellBackground;
  m_labelView.setBackgroundColor(bg);
  m_swatchView.setHighlighted(highlight);
}

void CustomColorCell::setMessageAndColor(I18n::Message message, KDColor color) {
  m_labelView.setMessage(message);
  m_swatchView.setColor(color, isHighlighted());
  layoutSubviews();
}

/* CustomThemeController */

CustomThemeController::CustomThemeController(Responder * parentResponder) :
  GenericSubController(parentResponder),
  m_iconsCell(I18n::Message::CustomThemeIcons, KDFont::LargeFont, KDFont::SmallFont, Palette::SecondaryText),
  m_copyCurrentCell(I18n::Message::CustomThemeCopyCurrent, KDFont::LargeFont),
  m_colorPickerController(parentResponder)
{
}

const char * CustomThemeController::title() {
  return I18n::translate(I18n::Message::CustomTheme);
}

int CustomThemeController::numberOfRows() const {
  return k_numberOfColorSlots + 2;
}

int CustomThemeController::typeAtLocation(int i, int j) {
  if (j < k_numberOfColorSlots) {
    return 0;
  }
  return (j == k_iconsRowIndex) ? 1 : 2;
}

HighlightCell * CustomThemeController::reusableCell(int index, int type) {
  if (type == 0) {
    assert(index >= 0 && index < k_numberOfColorSlots);
    return &m_colorCells[index];
  }
  assert(index == 0);
  if (type == 1) {
    return &m_iconsCell;
  }
  return &m_copyCurrentCell;
}

int CustomThemeController::reusableCellCount(int type) {
  return (type == 0) ? k_numberOfColorSlots : 1;
}

void CustomThemeController::willDisplayCellForIndex(HighlightCell * cell, int index) {
  if (index < k_numberOfColorSlots) {
    static constexpr I18n::Message k_labels[k_numberOfColorSlots] = {
      I18n::Message::CustomThemeToolbar,
      I18n::Message::CustomThemeAccent,
      I18n::Message::CustomThemeBackground,
      I18n::Message::CustomThemeText,
    };
    CustomColorCell * colorCell = static_cast<CustomColorCell *>(cell);
    colorCell->setMessageAndColor(k_labels[index], CustomTheme::colorForSlot(static_cast<CustomTheme::Slot>(index)));
    return;
  }
  if (index == k_iconsRowIndex) {
    MessageTableCellWithBuffer * iconsCell = static_cast<MessageTableCellWithBuffer *>(cell);
    iconsCell->setMessage(I18n::Message::CustomThemeIcons);
    iconsCell->setAccessoryText(CustomTheme::iconPackName());
    return;
  }
  MessageTableCell<> * copyCell = static_cast<MessageTableCell<> *>(cell);
  copyCell->setMessage(I18n::Message::CustomThemeCopyCurrent);
}

bool CustomThemeController::handleEvent(Ion::Events::Event event) {
  int row = selectedRow();
  if (row == k_iconsRowIndex && (event == Ion::Events::OK || event == Ion::Events::EXE || event == Ion::Events::Right || event == Ion::Events::Left)) {
    CustomTheme::cycleIconPack(event == Ion::Events::Left ? -1 : 1);
    GlobalPreferences::sharedGlobalPreferences()->setCustomTheme();
    m_selectableTableView.reloadCellAtLocation(0, k_iconsRowIndex);
    return true;
  }
  if (event == Ion::Events::OK || event == Ion::Events::EXE || event == Ion::Events::Right) {
    if (row >= 0 && row < k_numberOfColorSlots) {
      m_colorPickerController.setSlot(static_cast<CustomTheme::Slot>(row));
      stackController()->push(&m_colorPickerController);
      return true;
    }
    if (row == k_copyCurrentRowIndex && event != Ion::Events::Right) {
      CustomTheme::copyFromCurrentPalette();
      GlobalPreferences::sharedGlobalPreferences()->setCustomTheme();
      MainController::setReopenCustomThemeMenu(true);
      AppsContainer::sharedAppsContainer()->requestThemeReload();
      return true;
    }
  }
  return GenericSubController::handleEvent(event);
}

}
