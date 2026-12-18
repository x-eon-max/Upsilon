#include <escher/palette.h>
#include <escher/custom_theme.h>
#include <escher/theme_icons.h>
#include <assert.h>

KDColor Palette::nextDataColor(int * colorIndex) {
  size_t nbOfColors = numberOfDataColors();
  assert(*colorIndex < nbOfColors);
  KDColor c = DataColor[*colorIndex];
  *colorIndex = (*colorIndex + 1) % nbOfColors;
  return c;
}

namespace {

bool s_customActive = false;
int s_customIconPack = -1; // -1 = Auto (Omega Dark on dark bg, Upsilon Light on light bg)
KDColor s_customToolbar = KDColor::RGB24(0x6C5CE7);
KDColor s_customAccent = KDColor::RGB24(0x00CEC9);
KDColor s_customBackground = KDColor::RGB24(0x12141C);
KDColor s_customText = KDColor::RGB24(0xF5F6FA);

static inline int colorLuminance(KDColor c) {
  // Perceived luminance 0..255
  return (c.red() * 299 + c.green() * 587 + c.blue() * 114) / 1000;
}

} // namespace

bool CustomTheme::isActive() {
  return s_customActive;
}

void CustomTheme::deactivate() {
  s_customActive = false;
}

KDColor CustomTheme::colorForSlot(Slot slot) {
  switch (slot) {
    case Slot::Toolbar:
      return s_customToolbar;
    case Slot::Accent:
      return s_customAccent;
    case Slot::Background:
      return s_customBackground;
    case Slot::Text:
    default:
      return s_customText;
  }
}

void CustomTheme::setColorForSlot(Slot slot, KDColor color) {
  switch (slot) {
    case Slot::Toolbar:
      s_customToolbar = color;
      break;
    case Slot::Accent:
      s_customAccent = color;
      break;
    case Slot::Background:
      s_customBackground = color;
      // Keep text readable automatically if background luminance flips sharply
      if (colorLuminance(s_customBackground) < 128 && colorLuminance(s_customText) < 128) {
        s_customText = KDColor::RGB24(0xF5F6FA);
      } else if (colorLuminance(s_customBackground) >= 128 && colorLuminance(s_customText) >= 128) {
        s_customText = KDColor::RGB24(0x111111);
      }
      break;
    case Slot::Text:
      s_customText = color;
      break;
    default:
      break;
  }
}

int CustomTheme::iconPack() {
  return s_customIconPack;
}

void CustomTheme::setIconPack(int pack) {
  if (pack < -1 || pack >= ThemeIcons::NumberOfPacks) {
    pack = -1;
  }
  s_customIconPack = pack;
}

void CustomTheme::cycleIconPack(int delta) {
  constexpr int totalOptions = ThemeIcons::NumberOfPacks + 1; // Auto (-1) + 0..4
  int idx = s_customIconPack + 1; // 0..5
  idx = (idx + delta) % totalOptions;
  if (idx < 0) {
    idx += totalOptions;
  }
  s_customIconPack = idx - 1;
}

const char * CustomTheme::iconPackName() {
  if (s_customIconPack < 0) {
    return "Auto";
  }
  return ThemeIcons::packName(s_customIconPack);
}

void CustomTheme::copyFromCurrentPalette() {
  s_customToolbar = Palette::Toolbar;
  s_customAccent = Palette::Control;
  s_customBackground = Palette::BackgroundHard;
  s_customText = Palette::PrimaryText;
  s_customIconPack = ThemeIcons::currentPackIndex();
}

void CustomTheme::apply() {
  s_customActive = true;

  KDColor toolbar = s_customToolbar;
  KDColor accent = s_customAccent;
  KDColor bg = s_customBackground;
  KDColor text = s_customText;

  bool isDark = colorLuminance(bg) < 128;
  ThemeIcons::applyPack(
    s_customIconPack >= 0
      ? s_customIconPack
      : (isDark ? ThemeIcons::PackOmegaDark : ThemeIcons::PackUpsilonLight));
  KDColor toolbarText = (colorLuminance(toolbar) < 145) ? KDColorWhite : KDColorBlack;

  KDColor bgApps = isDark ? KDColor::blend(KDColorWhite, bg, 14) : KDColor::blend(KDColorBlack, bg, 10);
  KDColor bgAppsSec = isDark ? KDColor::blend(KDColorWhite, bg, 26) : KDColor::blend(KDColorBlack, bg, 20);
  KDColor cellSelected = isDark ? KDColor::blend(accent, bg, 56) : KDColor::blend(accent, bg, 42);
  KDColor cellBorder = isDark ? KDColor::blend(KDColorWhite, bg, 30) : KDColor::blend(KDColorBlack, bg, 24);
  KDColor secondaryText = KDColor::blend(text, bg, 150);
  KDColor controlEnabled = isDark ? KDColor::blend(KDColorWhite, accent, 55) : KDColor::blend(KDColorBlack, accent, 30);
  KDColor controlDisabled = KDColor::blend(text, bg, 85);
  KDColor tabBg = isDark ? KDColor::blend(KDColorWhite, bg, 32) : KDColor::blend(KDColorBlack, bg, 170);
  KDColor tabSel = isDark ? KDColor::blend(accent, tabBg, 80) : KDColor::blend(accent, tabBg, 95);
  KDColor tabText = (colorLuminance(tabBg) < 140) ? KDColorWhite : KDColorBlack;
  KDColor headerBg = isDark ? KDColor::blend(KDColorWhite, bg, 40) : KDColor::blend(KDColorBlack, bg, 175);
  KDColor headerText = (colorLuminance(headerBg) < 140) ? KDColorWhite : KDColorBlack;

  Palette::PrimaryText = text;
  Palette::SecondaryText = secondaryText;
  Palette::AccentText = accent;
  Palette::ApproximateSignText = secondaryText;
  Palette::ApproximateExpressionText = secondaryText;

  Palette::BackgroundHard = bg;
  Palette::BackgroundApps = bgApps;
  Palette::BackgroundAppsSecondary = bgAppsSec;

  Palette::Toolbar = toolbar;
  Palette::ToolbarText = toolbarText;

  Palette::ExpressionInputBackground = bgAppsSec;
  Palette::ExpressionInputBorder = cellBorder;

  Palette::GridPrimaryLine = cellBorder;
  Palette::GridSecondaryLine = bgApps;

  Palette::Battery = toolbarText;
  Palette::BatteryInCharge = KDColor::RGB24(0x2ECC71);
  Palette::BatteryLow = KDColor::RGB24(0xE74C3C);

  Palette::ScrollBarForeground = accent;
  Palette::ScrollBarBackground = cellBorder;

  Palette::Control = accent;
  Palette::ControlEnabled = controlEnabled;
  Palette::ControlDisabled = controlDisabled;

  Palette::CalculationBackgroundOdd = bgApps;
  Palette::CalculationBackgroundEven = bg;
  Palette::CalculationEmptyBox = cellBorder;
  Palette::CalculationEmptyBoxNeeded = accent;
  Palette::CalculationTrigoAndComplexForeground = isDark ? KDColor::RGB24(0xFF7675) : KDColor::RGB24(0xD63031);

  Palette::CodeBackground = bg;
  Palette::CodeBackgroundSelected = cellSelected;
  Palette::CodeText = text;
  Palette::CodeComment = secondaryText;
  Palette::CodeNumber = isDark ? KDColor::RGB24(0x74B9FF) : KDColor::RGB24(0x0984E3);
  Palette::CodeKeyword = isDark ? KDColor::RGB24(0xFF7675) : KDColor::RGB24(0xD63031);
  Palette::CodeOperator = accent;
  Palette::CodeString = isDark ? KDColor::RGB24(0x55EFC4) : KDColor::RGB24(0x00897B);
  Palette::CodeGutterViewBackground = bgApps;

  Palette::ProbabilityCurve = accent;
  Palette::ProbabilityCellBorder = cellBorder;
  Palette::ProbabilityHistogramBar = bgAppsSec;

  Palette::StatisticsBox = accent;
  Palette::StatisticsBoxVerticalLine = cellBorder;
  Palette::StatisticsSelected = accent;
  Palette::StatisticsNotSelected = bgAppsSec;

  Palette::GraphTangent = secondaryText;

  Palette::SubMenuBackground = bgAppsSec;
  Palette::SubMenuBorder = bgApps;
  Palette::SubMenuText = text;

  Palette::ToolboxHeaderBackground = headerBg;
  Palette::ToolboxHeaderText = headerText;
  Palette::ToolboxHeaderBorder = headerBg;
  Palette::ToolboxBackground = bg;

  Palette::ListCellBackground = bg;
  Palette::ListCellBackgroundSelected = cellSelected;
  Palette::ListCellBorder = cellBorder;

  Palette::ButtonBackground = bgAppsSec;
  Palette::ButtonBackgroundSelected = cellSelected;
  Palette::ButtonBackgroundSelectedHighContrast = accent;
  Palette::ButtonBorder = controlDisabled;
  Palette::ButtonRowBorder = cellBorder;
  Palette::ButtonBorderOut = bgApps;
  Palette::ButtonShadow = isDark ? KDColorBlack : cellBorder;
  Palette::ButtonText = text;

  Palette::TabBackground = tabBg;
  Palette::TabBackgroundSelected = tabSel;
  Palette::TabBackgroundActive = bgApps;
  Palette::TabBackgroundSelectedAndActive = cellSelected;
  Palette::TabText = tabText;
  Palette::TabTextActive = text;

  Palette::SubTabBackground = bgAppsSec;
  Palette::SubTabBackgroundSelected = cellSelected;
  Palette::SubTabText = text;

  Palette::BannerFirstBackground = headerBg;
  Palette::BannerFirstBorder = headerBg;
  Palette::BannerFirstText = headerText;
  Palette::BannerFirstVariantBackground = headerBg;
  Palette::BannerFirstVariantBorder = bgApps;
  Palette::BannerFirstVariantText = headerText;
  Palette::BannerSecondBackground = bgAppsSec;
  Palette::BannerSecondBorder = bgApps;
  Palette::BannerSecondText = text;

  Palette::HomeBackground = bg;
  Palette::HomeCellBackground = bg;
  Palette::HomeCellBackgroundActive = toolbar;
  Palette::HomeCellText = text;
  Palette::HomeCellTextActive = toolbarText;
  Palette::HomeCellTextExternal = accent;
  Palette::HomeCellTextExternalActive = toolbarText;

  Palette::WallScreen = bgApps;
  Palette::WallScreenDark = bgAppsSec;
  Palette::Select = cellSelected;
  Palette::SelectDark = accent;

  Palette::AtomTableLines = cellBorder;
  Palette::AtomHighlight = text;
  Palette::AtomBackground = bgApps;
  Palette::AtomText = text;
}
