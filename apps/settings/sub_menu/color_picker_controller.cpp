#include "color_picker_controller.h"
#include "../main_controller.h"
#include "../../apps_container.h"
#include "../../global_preferences.h"
#include <escher/palette.h>
#include <escher/led_effect.h>
#include <apps/i18n.h>

namespace Settings {

namespace {

static KDColor hsvToRGB(int hueDeg, int sat255, int val255) {
  if (sat255 <= 0) {
    uint8_t v = static_cast<uint8_t>(val255);
    return KDColor::RGB888(v, v, v);
  }
  int h = hueDeg % 360;
  if (h < 0) {
    h += 360;
  }
  int sector = h / 60;
  int rem = h % 60;
  int p = (val255 * (255 - sat255)) / 255;
  int q = (val255 * (255 - (sat255 * rem) / 60)) / 255;
  int t = (val255 * (255 - (sat255 * (60 - rem)) / 60)) / 255;

  int r = 0, g = 0, b = 0;
  switch (sector) {
    case 0: r = val255; g = t; b = p; break;
    case 1: r = q; g = val255; b = p; break;
    case 2: r = p; g = val255; b = t; break;
    case 3: r = p; g = q; b = val255; break;
    case 4: r = t; g = p; b = val255; break;
    default: r = val255; g = p; b = q; break;
  }
  return KDColor::RGB888(static_cast<uint8_t>(r), static_cast<uint8_t>(g), static_cast<uint8_t>(b));
}

static char hexDigit(int v) {
  v &= 0xF;
  return static_cast<char>(v < 10 ? ('0' + v) : ('A' + v - 10));
}

static void formatHex(KDColor c, char * out) {
  uint8_t r = c.red();
  uint8_t g = c.green();
  uint8_t b = c.blue();
  out[0] = '#';
  out[1] = hexDigit(r >> 4);
  out[2] = hexDigit(r);
  out[3] = hexDigit(g >> 4);
  out[4] = hexDigit(g);
  out[5] = hexDigit(b >> 4);
  out[6] = hexDigit(b);
  out[7] = '\0';
}

static void appendUint8(char *& ptr, uint8_t v) {
  if (v >= 100) {
    *ptr++ = static_cast<char>('0' + (v / 100));
    *ptr++ = static_cast<char>('0' + ((v / 10) % 10));
    *ptr++ = static_cast<char>('0' + (v % 10));
  } else if (v >= 10) {
    *ptr++ = static_cast<char>('0' + (v / 10));
    *ptr++ = static_cast<char>('0' + (v % 10));
  } else {
    *ptr++ = static_cast<char>('0' + v);
  }
}

static void formatRGB(KDColor c, char * out) {
  char * p = out;
  *p++ = 'R';
  appendUint8(p, c.red());
  *p++ = ' ';
  *p++ = 'G';
  appendUint8(p, c.green());
  *p++ = ' ';
  *p++ = 'B';
  appendUint8(p, c.blue());
  *p = '\0';
}

static int luminance(KDColor c) {
  return (c.red() * 299 + c.green() * 587 + c.blue() * 114) / 1000;
}

static I18n::Message messageForSlot(CustomTheme::Slot slot) {
  switch (slot) {
    case CustomTheme::Slot::Toolbar:
      return I18n::Message::CustomThemeToolbar;
    case CustomTheme::Slot::Accent:
      return I18n::Message::CustomThemeAccent;
    case CustomTheme::Slot::Background:
      return I18n::Message::CustomThemeBackground;
    case CustomTheme::Slot::Text:
    default:
      return I18n::Message::CustomThemeText;
  }
}

} // namespace

/* ColorPickerView */

ColorPickerView::ColorPickerView() :
  View(),
  m_target(Target::ThemeSlot),
  m_slot(CustomTheme::Slot::Toolbar),
  m_col(0),
  m_row(5)
{
}

KDColor ColorPickerView::colorAt(int col, int row) {
  if (col < 0) col = 0;
  if (col >= k_cols) col = k_cols - 1;
  if (row < 0) row = 0;
  if (row >= k_rows) row = k_rows - 1;

  // Bottom row: pure grayscale ramp from pure white (#FFFFFF) to pure black (#000000)
  if (row == k_rows - 1) {
    uint8_t v = static_cast<uint8_t>(255 - (col * 255) / (k_cols - 1));
    return KDColor::RGB888(v, v, v);
  }

  int hue = (col * 360) / k_cols;
  if (row <= 5) {
    // Top to middle: pastel light -> full vivid saturation
    int sat = 45 + (row * 210) / 5;
    return hsvToRGB(hue, sat, 255);
  }
  // Middle to bottom: vivid -> rich dark shades
  int darkStep = row - 5; // 1..6
  int val = 232 - (darkStep * 195) / 6;
  return hsvToRGB(hue, 255, val);
}

void ColorPickerView::setThemeSlot(CustomTheme::Slot slot) {
  m_target = Target::ThemeSlot;
  m_slot = slot;
  markRectAsDirty(bounds());
}

void ColorPickerView::setLedTarget() {
  m_target = Target::LedColor;
  markRectAsDirty(bounds());
}

KDRect ColorPickerView::cellRect(int col, int row) const {
  return KDRect(k_gridX + col * k_cellW, k_gridY + row * k_cellH, k_cellW, k_cellH);
}

KDRect ColorPickerView::panelRect() const {
  return KDRect(k_panelX, k_gridY, k_panelW, k_gridH);
}

void ColorPickerView::setCursor(int col, int row) {
  if (col < 0) col = k_cols - 1;
  if (col >= k_cols) col = 0;
  if (row < 0) row = 0;
  if (row >= k_rows) row = k_rows - 1;
  if (col == m_col && row == m_row) {
    return;
  }
  KDRect oldR = cellRect(m_col, m_row);
  m_col = col;
  m_row = row;
  KDRect newR = cellRect(m_col, m_row);
  markRectAsDirty(KDRect(oldR.x() - 2, oldR.y() - 2, oldR.width() + 4, oldR.height() + 4));
  markRectAsDirty(KDRect(newR.x() - 2, newR.y() - 2, newR.width() + 4, newR.height() + 4));
  markRectAsDirty(panelRect());
}

void ColorPickerView::selectNearestColor(KDColor target) {
  int bestCol = 0;
  int bestRow = 5;
  int bestDist = 0x7FFFFFFF;
  int tr = target.red();
  int tg = target.green();
  int tb = target.blue();
  for (int r = 0; r < k_rows; r++) {
    for (int c = 0; c < k_cols; c++) {
      KDColor cand = colorAt(c, r);
      int dr = cand.red() - tr;
      int dg = cand.green() - tg;
      int db = cand.blue() - tb;
      int dist = dr * dr + dg * dg + db * db;
      if (dist < bestDist) {
        bestDist = dist;
        bestCol = c;
        bestRow = r;
      }
    }
  }
  m_col = bestCol;
  m_row = bestRow;
  markRectAsDirty(bounds());
}

void ColorPickerView::drawRect(KDContext * ctx, KDRect rect) const {
  KDColor bg = Palette::BackgroundApps;
  ctx->fillRect(rect, bg);

  // Outer border around 2D spectrum grid
  KDRect gridBorder(k_gridX - 1, k_gridY - 1, k_gridW + 2, k_gridH + 2);
  if (rect.intersects(gridBorder)) {
    ctx->strokeRect(gridBorder, Palette::SecondaryText);
    for (int r = 0; r < k_rows; r++) {
      KDCoordinate y = k_gridY + r * k_cellH;
      if (y + k_cellH <= rect.y() || y >= rect.y() + rect.height()) {
        continue;
      }
      for (int c = 0; c < k_cols; c++) {
        KDRect cr(k_gridX + c * k_cellW, y, k_cellW, k_cellH);
        if (cr.intersects(rect)) {
          ctx->fillRect(cr, colorAt(c, r));
        }
      }
    }
    KDRect sel = cellRect(m_col, m_row);
    KDRect outer(sel.x() - 1, sel.y() - 1, sel.width() + 2, sel.height() + 2);
    ctx->strokeRect(outer, KDColorBlack);
    ctx->strokeRect(sel, KDColorWhite);
  }

  // Right preview panel
  if (rect.intersects(panelRect())) {
    KDColor chosen = selectedColor();
    KDCoordinate px = k_panelX;
    KDCoordinate py = k_gridY;

    const char * slotLabel = I18n::translate(
      m_target == Target::LedColor ? I18n::Message::LedColor : messageForSlot(m_slot));
    ctx->drawString(slotLabel, KDPoint(px, py), KDFont::SmallFont, Palette::PrimaryText, bg);

    // Big selected color swatch
    KDCoordinate swatchY = py + 16;
    KDCoordinate swatchW = 94;
    KDCoordinate swatchH = 34;
    ctx->strokeRect(KDRect(px, swatchY, swatchW, swatchH), Palette::SecondaryText);
    ctx->fillRect(KDRect(px + 1, swatchY + 1, swatchW - 2, swatchH - 2), chosen);

    // Hex code
    char hexBuf[8];
    formatHex(chosen, hexBuf);
    ctx->drawString(hexBuf, KDPoint(px, swatchY + swatchH + 5), KDFont::LargeFont, Palette::PrimaryText, bg);

    // RGB breakdown
    char rgbBuf[20];
    formatRGB(chosen, rgbBuf);
    ctx->drawString(rgbBuf, KDPoint(px, swatchY + swatchH + 25), KDFont::SmallFont, Palette::SecondaryText, bg);

    KDCoordinate mockY = py + k_gridH - 44;
    KDCoordinate mockW = 94;
    KDCoordinate mockH = 44;
    ctx->strokeRect(KDRect(px, mockY, mockW, mockH), Palette::SecondaryText);

    if (m_target == Target::LedColor) {
      // Glowing LED preview inside dark bezel
      KDColor bezel = KDColor::RGB24(0x16181E);
      ctx->fillRect(KDRect(px + 1, mockY + 1, mockW - 2, mockH - 2), bezel);
      KDCoordinate cx = px + mockW / 2;
      KDCoordinate cy = mockY + mockH / 2;
      // Outer soft glow rings
      ctx->fillRect(KDRect(cx - 18, cy - 12, 36, 24), KDColor::blend(chosen, bezel, 55));
      ctx->fillRect(KDRect(cx - 13, cy - 9, 26, 18), KDColor::blend(chosen, bezel, 120));
      ctx->fillRect(KDRect(cx - 8, cy - 6, 16, 12), chosen);
      // Bright core specular highlight
      ctx->fillRect(KDRect(cx - 4, cy - 3, 8, 6), KDColor::blend(KDColorWhite, chosen, 130));
    } else {
      // Live mini UI mockup showing how the custom theme will look
      KDColor pvToolbar = (m_slot == CustomTheme::Slot::Toolbar) ? chosen : CustomTheme::colorForSlot(CustomTheme::Slot::Toolbar);
      KDColor pvAccent = (m_slot == CustomTheme::Slot::Accent) ? chosen : CustomTheme::colorForSlot(CustomTheme::Slot::Accent);
      KDColor pvBg = (m_slot == CustomTheme::Slot::Background) ? chosen : CustomTheme::colorForSlot(CustomTheme::Slot::Background);
      KDColor pvText = (m_slot == CustomTheme::Slot::Text) ? chosen : CustomTheme::colorForSlot(CustomTheme::Slot::Text);
      KDColor pvToolbarText = (luminance(pvToolbar) < 145) ? KDColorWhite : KDColorBlack;
      KDColor pvSelBg = KDColor::blend(pvAccent, pvBg, 55);

      ctx->fillRect(KDRect(px + 1, mockY + 1, mockW - 2, 10), pvToolbar);
      ctx->fillRect(KDRect(px + 28, mockY + 5, 38, 2), pvToolbarText);
      ctx->fillRect(KDRect(px + 1, mockY + 11, mockW - 2, mockH - 12), pvBg);
      ctx->fillRect(KDRect(px + 3, mockY + 14, mockW - 6, 12), pvSelBg);
      ctx->fillRect(KDRect(px + 4, mockY + 16, 2, 8), pvAccent);
      ctx->fillRect(KDRect(px + 9, mockY + 19, 44, 2), pvText);
      ctx->fillRect(KDRect(px + mockW - 18, mockY + 17, 11, 6), pvAccent);
      ctx->fillRect(KDRect(px + mockW - 11, mockY + 18, 3, 4), pvBg);
      ctx->fillRect(KDRect(px + 9, mockY + 32, 36, 2), pvText);
      ctx->fillRect(KDRect(px + 9, mockY + 37, 24, 2), KDColor::blend(pvText, pvBg, 140));
    }
  }

  // Bottom hint bar
  KDCoordinate hintY = k_gridY + k_gridH + 8;
  if (hintY + 14 <= bounds().height()) {
    ctx->drawString(I18n::translate(I18n::Message::ColorPickerHint),
                    KDPoint(k_gridX, hintY), KDFont::SmallFont, Palette::SecondaryText, bg);
  }
}

/* ColorPickerController */

ColorPickerController::ColorPickerController(Responder * parentResponder) :
  ViewController(parentResponder),
  m_view(),
  m_target(ColorPickerView::Target::ThemeSlot),
  m_slot(CustomTheme::Slot::Toolbar)
{
}

void ColorPickerController::setSlot(CustomTheme::Slot slot) {
  m_target = ColorPickerView::Target::ThemeSlot;
  m_slot = slot;
  m_view.setThemeSlot(slot);
}

void ColorPickerController::setLedTarget() {
  m_target = ColorPickerView::Target::LedColor;
  m_view.setLedTarget();
}

void ColorPickerController::viewWillAppear() {
  ViewController::viewWillAppear();
  if (m_target == ColorPickerView::Target::LedColor) {
    m_view.selectNearestColor(LedEffect::color());
    LedEffect::setPreviewActive(true);
    LedEffect::previewColor(m_view.selectedColor());
  } else {
    m_view.selectNearestColor(CustomTheme::colorForSlot(m_slot));
  }
}

void ColorPickerController::viewDidDisappear() {
  if (m_target == ColorPickerView::Target::LedColor) {
    LedEffect::setPreviewActive(false);
  }
  ViewController::viewDidDisappear();
}

void ColorPickerController::didBecomeFirstResponder() {
  // Handled directly by ColorPickerController::handleEvent
}

bool ColorPickerController::handleEvent(Ion::Events::Event event) {
  int step = Ion::Events::repetitionFactor();
  bool moved = false;
  if (event == Ion::Events::Left) {
    m_view.setCursor(m_view.col() - step, m_view.row());
    moved = true;
  } else if (event == Ion::Events::Right) {
    m_view.setCursor(m_view.col() + step, m_view.row());
    moved = true;
  } else if (event == Ion::Events::Up) {
    m_view.setCursor(m_view.col(), m_view.row() - step);
    moved = true;
  } else if (event == Ion::Events::Down) {
    m_view.setCursor(m_view.col(), m_view.row() + step);
    moved = true;
  }
  if (moved) {
    if (m_target == ColorPickerView::Target::LedColor) {
      LedEffect::previewColor(m_view.selectedColor());
    }
    return true;
  }
  if (event == Ion::Events::OK || event == Ion::Events::EXE) {
    if (m_target == ColorPickerView::Target::LedColor) {
      LedEffect::setPreviewActive(false);
      LedEffect::setColor(m_view.selectedColor());
      if (LedEffect::mode() == LedEffect::Mode::Auto ||
          LedEffect::mode() == LedEffect::Mode::Off ||
          LedEffect::mode() == LedEffect::Mode::Rainbow) {
        LedEffect::setMode(LedEffect::Mode::Solid);
      }
      static_cast<StackViewController *>(parentResponder())->pop();
      return true;
    }
    CustomTheme::setColorForSlot(m_slot, m_view.selectedColor());
    GlobalPreferences::sharedGlobalPreferences()->setCustomTheme();
    MainController::setReopenCustomThemeMenu(true);
    AppsContainer::sharedAppsContainer()->requestThemeReload();
    return true;
  }
  return false;
}

}
