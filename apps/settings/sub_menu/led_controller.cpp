#include "led_controller.h"
#include <escher/palette.h>
#include <apps/i18n.h>
#include <assert.h>

namespace Settings {

I18n::Message LedController::messageForMode(LedEffect::Mode mode) {
  switch (mode) {
    case LedEffect::Mode::Solid:
      return I18n::Message::LedModeSolid;
    case LedEffect::Mode::Breathing:
      return I18n::Message::LedModeBreathing;
    case LedEffect::Mode::Rainbow:
      return I18n::Message::LedModeRainbow;
    case LedEffect::Mode::Off:
      return I18n::Message::LedModeOff;
    case LedEffect::Mode::Auto:
    default:
      return I18n::Message::LedModeAuto;
  }
}

LedController::LedController(Responder * parentResponder) :
  GenericSubController(parentResponder),
  m_modeCell(I18n::Message::LedMode, KDFont::LargeFont, KDFont::SmallFont, Palette::SecondaryText),
  m_colorCell(),
  m_speedCell(I18n::Message::LedSpeed, KDFont::LargeFont),
  m_brightnessCell(I18n::Message::LedBrightness, KDFont::LargeFont),
  m_colorPickerController(parentResponder)
{
}

const char * LedController::title() {
  return I18n::translate(I18n::Message::LedSettings);
}

int LedController::numberOfRows() const {
  return k_numberOfRows;
}

int LedController::typeAtLocation(int i, int j) {
  return j;
}

HighlightCell * LedController::reusableCell(int index, int type) {
  assert(index == 0);
  switch (type) {
    case k_modeRow:
      return &m_modeCell;
    case k_colorRow:
      return &m_colorCell;
    case k_speedRow:
      return &m_speedCell;
    case k_brightnessRow:
    default:
      return &m_brightnessCell;
  }
}

int LedController::reusableCellCount(int type) {
  return 1;
}

void LedController::willDisplayCellForIndex(HighlightCell * cell, int index) {
  if (index == k_modeRow) {
    MessageTableCellWithBuffer * modeCell = static_cast<MessageTableCellWithBuffer *>(cell);
    modeCell->setMessage(I18n::Message::LedMode);
    modeCell->setAccessoryText(I18n::translate(messageForMode(LedEffect::mode())));
    return;
  }
  if (index == k_colorRow) {
    CustomColorCell * colorCell = static_cast<CustomColorCell *>(cell);
    colorCell->setMessageAndColor(I18n::Message::LedColor, LedEffect::color());
    return;
  }
  if (index == k_speedRow) {
    MessageTableCellWithGauge * speedCell = static_cast<MessageTableCellWithGauge *>(cell);
    speedCell->setMessage(I18n::Message::LedSpeed);
    GaugeView * gauge = static_cast<GaugeView *>(speedCell->accessoryView());
    float ratio = static_cast<float>(LedEffect::speed() - LedEffect::MinSpeed) /
                  static_cast<float>(LedEffect::MaxSpeed - LedEffect::MinSpeed);
    gauge->setLevel(ratio);
    return;
  }
  MessageTableCellWithGauge * brightCell = static_cast<MessageTableCellWithGauge *>(cell);
  brightCell->setMessage(I18n::Message::LedBrightness);
  GaugeView * gauge = static_cast<GaugeView *>(brightCell->accessoryView());
  float ratio = static_cast<float>(LedEffect::brightness() - LedEffect::MinBrightness) /
                static_cast<float>(LedEffect::MaxBrightness - LedEffect::MinBrightness);
  gauge->setLevel(ratio);
}

bool LedController::handleEvent(Ion::Events::Event event) {
  int row = selectedRow();
  if (row == k_modeRow) {
    if (event == Ion::Events::OK || event == Ion::Events::EXE || event == Ion::Events::Right || event == Ion::Events::Left) {
      LedEffect::cycleMode(event == Ion::Events::Left ? -1 : 1);
      m_selectableTableView.reloadCellAtLocation(0, k_modeRow);
      return true;
    }
  } else if (row == k_colorRow) {
    if (event == Ion::Events::OK || event == Ion::Events::EXE || event == Ion::Events::Right) {
      m_colorPickerController.setLedTarget();
      stackController()->push(&m_colorPickerController);
      return true;
    }
  } else if (row == k_speedRow) {
    if (event == Ion::Events::Left || event == Ion::Events::Right || event == Ion::Events::OK || event == Ion::Events::EXE) {
      int delta = (event == Ion::Events::Left) ? -1 : 1;
      int next = LedEffect::speed() + delta;
      if ((event == Ion::Events::OK || event == Ion::Events::EXE) && next > LedEffect::MaxSpeed) {
        next = LedEffect::MinSpeed;
      }
      LedEffect::setSpeed(next);
      m_selectableTableView.reloadCellAtLocation(0, k_speedRow);
      return true;
    }
  } else if (row == k_brightnessRow) {
    if (event == Ion::Events::Left || event == Ion::Events::Right || event == Ion::Events::OK || event == Ion::Events::EXE) {
      int delta = (event == Ion::Events::Left) ? -1 : 1;
      int next = LedEffect::brightness() + delta;
      if ((event == Ion::Events::OK || event == Ion::Events::EXE) && next > LedEffect::MaxBrightness) {
        next = LedEffect::MinBrightness;
      }
      LedEffect::setBrightness(next);
      m_selectableTableView.reloadCellAtLocation(0, k_brightnessRow);
      return true;
    }
  }
  return GenericSubController::handleEvent(event);
}

}
