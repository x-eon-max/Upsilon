#ifndef ESCHER_THEME_ICONS_H
#define ESCHER_THEME_ICONS_H

class ThemeIcons {
public:
  constexpr static int NumberOfPacks = 5;
  constexpr static int PackUpsilonLight = 0;
  constexpr static int PackOmegaLight = 1;
  constexpr static int PackOmegaDark = 2;
  constexpr static int PackEpsilonLight = 3;
  constexpr static int PackEpsilonDark = 4;

  static void applyPack(int packIndex);
  static int currentPackIndex();
  static int packForThemeIndex(int themeIndex);
  static const char * packName(int packIndex);
};

#endif
