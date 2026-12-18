#include "theme_controller.h"
#include "../main_controller.h"
#include "../../apps_container.h"
#include "../../global_preferences.h"
#include <escher/palette.h>
#include <escher/custom_theme.h>
#include <apps/i18n.h>
#include <assert.h>

namespace Settings {

/* ThemeSwatchView */

ThemeSwatchView::ThemeSwatchView() :
  View(),
  m_toolbarColor(KDColorBlack),
  m_backgroundColor(KDColorWhite),
  m_accentColor(KDColorBlack),
  m_active(false),
  m_highlighted(false)
{
}

void ThemeSwatchView::setColors(KDColor toolbar, KDColor background, KDColor accent, bool active, bool highlighted) {
  m_toolbarColor = toolbar;
  m_backgroundColor = background;
  m_accentColor = accent;
  m_active = active;
  m_highlighted = highlighted;
  markRectAsDirty(bounds());
}

void ThemeSwatchView::setHighlighted(bool highlighted) {
  if (m_highlighted != highlighted) {
    m_highlighted = highlighted;
    markRectAsDirty(bounds());
  }
}

void ThemeSwatchView::drawRect(KDContext * ctx, KDRect rect) const {
  KDColor bg = m_highlighted ? Palette::ListCellBackgroundSelected : Palette::ListCellBackground;
  ctx->fillRect(bounds(), bg);

  KDCoordinate yOffset = (bounds().height() - k_pillHeight) / 2;
  if (yOffset < 0) {
    yOffset = 0;
  }

  // Active indicator dot on the left
  if (m_active) {
    KDCoordinate dotY = (bounds().height() - k_dotSize) / 2;
    ctx->fillRect(KDRect(0, dotY + 1, k_dotSize, k_dotSize - 2), Palette::AccentText);
    ctx->fillRect(KDRect(1, dotY, k_dotSize - 2, k_dotSize), Palette::AccentText);
  }

  // 3-color swatch preview pill: [Toolbar | Background | Accent]
  KDCoordinate pillX = k_dotSize + k_dotMargin;
  ctx->fillRect(KDRect(pillX, yOffset, k_pillWidth, k_pillHeight), Palette::SecondaryText);
  ctx->fillRect(KDRect(pillX + k_border, yOffset + k_border, k_swatchSize, k_swatchSize), m_toolbarColor);
  ctx->fillRect(KDRect(pillX + k_border + k_swatchSize, yOffset + k_border, k_swatchSize, k_swatchSize), m_backgroundColor);
  ctx->fillRect(KDRect(pillX + k_border + 2 * k_swatchSize, yOffset + k_border, k_swatchSize, k_swatchSize), m_accentColor);
}

KDSize ThemeSwatchView::minimalSizeForOptimalDisplay() const {
  return KDSize(k_width, k_height);
}

/* ThemeCell */

ThemeCell::ThemeCell() :
  TableCell(),
  m_labelView(KDFont::LargeFont, nullptr, 0.0f, 0.5f, Palette::PrimaryText, Palette::ListCellBackground),
  m_swatchView(),
  m_chevronView(),
  m_showChevron(false)
{
}

void ThemeCell::setHighlighted(bool highlight) {
  HighlightCell::setHighlighted(highlight);
  KDColor bg = highlight ? Palette::ListCellBackgroundSelected : Palette::ListCellBackground;
  m_labelView.setBackgroundColor(bg);
  m_swatchView.setHighlighted(highlight);
}

void ThemeCell::setTheme(const char * name, KDColor toolbar, KDColor background, KDColor accent, bool active, bool showChevron) {
  m_showChevron = showChevron;
  m_labelView.setText(name);
  m_swatchView.setColors(toolbar, background, accent, active, isHighlighted());
  layoutSubviews();
}

/* ThemeController */

ThemeController::ThemeController(Responder * parentResponder) :
  GenericSubController(parentResponder),
  m_customThemeController(parentResponder)
{
}

int ThemeController::numberOfRows() const {
  return Palette::NumberOfThemes + 1;
}

int ThemeController::initialSelectedRow() const {
  return CustomTheme::isActive() ? 0 : (Palette::currentThemeIndex() + 1);
}

HighlightCell * ThemeController::reusableCell(int index, int type) {
  assert(type == 0);
  assert(index >= 0 && index < k_numberOfReusableCells);
  return &m_cells[index];
}

int ThemeController::reusableCellCount(int type) {
  assert(type == 0);
  return k_numberOfReusableCells;
}

void ThemeController::willDisplayCellForIndex(HighlightCell * cell, int index) {
  ThemeCell * themeCell = static_cast<ThemeCell *>(cell);
  if (index == 0) {
    themeCell->setTheme(
      I18n::translate(I18n::Message::CustomTheme),
      CustomTheme::colorForSlot(CustomTheme::Slot::Toolbar),
      CustomTheme::colorForSlot(CustomTheme::Slot::Background),
      CustomTheme::colorForSlot(CustomTheme::Slot::Accent),
      CustomTheme::isActive(),
      true
    );
    return;
  }
  int themeIdx = index - 1;
  themeCell->setTheme(
    Palette::themeNameAtIndex(themeIdx),
    Palette::themeToolbarColor(themeIdx),
    Palette::themeBackgroundColor(themeIdx),
    Palette::themeAccentColor(themeIdx),
    !CustomTheme::isActive() && themeIdx == Palette::currentThemeIndex(),
    false
  );
}

bool ThemeController::handleEvent(Ion::Events::Event event) {
  if (selectedRow() == 0 && (event == Ion::Events::OK || event == Ion::Events::EXE || event == Ion::Events::Right)) {
    stackController()->push(&m_customThemeController);
    return true;
  }
  if (event == Ion::Events::OK || event == Ion::Events::EXE) {
    int themeIdx = selectedRow() - 1;
    if (themeIdx >= 0 && themeIdx < Palette::NumberOfThemes &&
        (CustomTheme::isActive() || themeIdx != Palette::currentThemeIndex())) {
      GlobalPreferences::sharedGlobalPreferences()->setThemeIndex(themeIdx);
      MainController::setReopenThemeMenu(true);
      AppsContainer::sharedAppsContainer()->requestThemeReload();
    }
    return true;
  }
  return GenericSubController::handleEvent(event);
}

}
