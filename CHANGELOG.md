# Changelog — Fork Upsilon N0120

Toutes les modifications notables apportées dans ce fork par rapport au dépôt officiel [`UpsilonNumworks/Upsilon`](https://github.com/UpsilonNumworks/Upsilon) (base `upsilon-dev` `b1c596620`).

---

## 1. Portage matériel complet NumWorks N0120 (`MODEL=n0120` — STM32H725)

- **Support complet STM32H725 sous bootloader [LibreCalc](https://github.com/NumCrack/LibreCalc)** (`ion/src/device/n0120/`, `build/platform.device.n0120.mak`, `build/targets.device.n0120.mak`) :
  - Horloge système **540 MHz en VOS0** (AXI 270 MHz, OCTOSPI1 & FMC 135 MHz, caches L1 I/D 32 Kio activés), préservant le PLL configuré par LibreCalc.
  - Scripts de linker dual-slot :
    - **Slot A** (`bootloader.A.ld`, `0x90000000`) avec zone d'applications externes préservée (`0x90200000..0x907EFFFF`).
    - **Slot B** (`bootloader.B.ld`, `0x90400000`) pour dual-boot aux côtés d'un second firmware.
  - En-tête binaire LibreCalc, disposition AXI SRAM (`0x24000000..0x24050000`, `.slot_info` à `0x24000000`, `SP` à `0x24050000`), zéro constructeur C++ global (`.init_array = 0`).
  - Pilotes matériels N0120 : écran FMC, rétroéclairage, clavier révisé, batterie/charge, flash externe OCTOSPI1 (lecture/écriture XIP protégée — la flash interne reste strictement en lecture seule), USB DFU (`0483:a291`), RTC, CRC, RNG, mode veille **Stop** avec réveil propre.
  - Correction du ramasse-miettes (GC) MicroPython et de la détection de pile (`ion/src/shared/stack_position.cpp`).

---

## 2. Thèmes dynamiques à chaud, Packs d'icônes & Color Picker HSV

- **Sélecteur de thème à chaud** (*Paramètres → Thème*, `apps/settings/sub_menu/theme_controller.{h,cpp}`) :
  - **8 thèmes intégrés** commutables instantanément sans recompiler : `Upsilon Light`, `Upsilon Dark`, `Omega Light`, `Omega Dark`, `Epsilon Light`, `Epsilon Dark`, `Nord`, `Dracula`.
  - Palette Escher rendue mutable à l'exécution (`themes/themes_manager.py`, `escher/src/palette.cpp`) sans aucun constructeur statique `.init_array`.
  - Conversion de tous les tableaux de couleurs globaux `constexpr` en lookups runtime (`apps/code/`, `apps/probability/`, `apps/solver/`, `apps/usb/`, `python/port/`, `escher/`).
- **5 packs d'icônes dynamiques** (`themes/generate_icon_packs.py`, `escher/include/escher/theme_icons.h`) :
  - Toutes les icônes d'applications ainsi que `ExamIcon` sont embarquées compressées en LZ4-HC et changent en direct lors d'un changement de thème (`upsilon_light`, `omega_light`, `omega_dark`, `epsilon_light`, `epsilon_dark`).
- **Créateur de thème personnalisé & Color Picker HSV 2D** (*Paramètres → Thème → Personnalisé*, `apps/settings/sub_menu/custom_theme_controller.{h,cpp}`, `color_picker_controller.{h,cpp}`, `escher/include/escher/custom_theme.h`) :
  - Harmonisation automatique des 131 couleurs de la palette à partir des couleurs principales choisies.
  - Sélecteur de couleur 2D HSV (spectre 24×13 + rampe de gris), affichage `#RRGGBB` / RGB, mini-aperçu UI en direct, choix du pack d'icônes et option « Copier le thème actuel ».

---

## 3. Animations UI fluides style Android (60 fps VSync)

- **Moteur d'animations global** (*Paramètres → Animations*, activé par défaut, `escher/include/escher/window.h`, `escher/src/window.cpp`, `escher/src/view.cpp`) :
  - Courbe d'accélération *ease-out cubic* (120–220 ms) synchronisée VSync à 60 fps avec **zéro octet supplémentaire par `View`**.
  - **Interruption clavier instantanée** : toute nouvelle pression de touche interrompt immédiatement l'animation en cours pour conserver une réactivité parfaite.
  - Transitions couvertes :
    - Navigation de sous-menus (`StackViewController`) avec ombre latérale 4 px.
    - Changement d'application (`AppsContainer`), changement d'onglets (`TabViewController` + indicateur Material glissant dans `TabView`).
    - Ouverture/fermeture des fenêtres modales (`ModalViewController`) et menus imbriqués Toolbox/Var (`NestedMenuController`).
    - Défilement fluide (*smooth scroll*), pilule/anneau de focus glissant sur les listes, boutons et l'écran d'accueil (`SelectableTableView`, `ButtonRowController`).
    - Effet *ripple* sur les boutons (`Button`), animations d'interrupteurs (`SwitchView`) et de jauges (`GaugeView`).
  - Correction de découpage dans `kandinsky/src/context_rect.cpp` (`blendRectWithMask` sur rectangle vide).

---

## 4. Outils LED RGB matériels (N0120 TIM3 PWM 256 pas)

- **Menu dédié *Paramètres → LED*** (`apps/settings/sub_menu/led_controller.{h,cpp}`, `escher/include/escher/led_effect.{h,cpp}`) :
  - **5 modes** : `Auto`, `Couleur fixe`, `Respiration` (sinusoïdale 40 fps), `Cycle fluide` (arc-en-ciel HSV 40 fps) et `Éteinte`.
  - Sélecteur de couleur LED avec aperçu matériel en direct + maquette lumineuse à l'écran.
  - Réglages **Vitesse** (`1..5`) et **Intensité LED** (`10%..100%`).
  - PWM matériel **256 niveaux** (~1,14 kHz) sur TIM3 (`ion/src/device/n0120/drivers/led.cpp`).
  - **Respect strict du mode examen & de la veille** : les effets LED sont automatiquement suspendus en mode examen et éteints/repris proprement lors de la mise en veille Stop (`apps/apps_container.cpp`, `escher/src/run_loop.cpp`).

---

## 5. Nouvelle application : Inéquations (`apps/inequations/`)

- **Résolveur mathématique d'inéquations** (compatible Mode Examen `Strict`, icône dédiée dans les 5 packs de thèmes) :
  - Écran de saisie interactif `f(x)` `[ < | ≤ | > | ≥ ]` `g(x)` + exemples rapides via la touche `Toolbox`.
  - **Résolution exacte** pour les expressions constantes, du **1er degré** (avec alerte d'inversion de sens si `a < 0`) et du **2nd degré** (calcul du discriminant `Δ`, racines réelles/double/aucune).
  - **Analyse numérique sur `[-50 ; 50]`** via Poincare pour les quotients (détection automatique des **valeurs interdites**), degré ≥ 3, `ln`, `e^x`, `√`, trigonométrie.
  - **Affichage complet** : ensemble des solutions en notation intervalles française (`S = [2 ; 3]`, `S = ]-∞ ; -2[ U ]1 ; +∞[`, `S = R`, `S = Ø`), **droite graduée visuelle** (`●` inclus, `○` exclu, `||` rouge pour valeurs interdites), **tableau de signes** et détails étape par étape.

---

## 6. Simulateur Linux natif (ARM64 / GCC 15) & Tests automatisés

- Sélection automatique de `collect_registers_arm64.s` sur hôtes `aarch64` (`ion/src/simulator/linux/Makefile`).
- Compatibilité GCC 15 sur SDL2 embarqué (`ion/src/simulator/external/Makefile`) et `apps/apps_container_storage.cpp`.
- Ajout de l'option CLI `--screenshot <chemin.png>` en mode `--headless` (`ion/src/simulator/shared/main.cpp`) pour la validation visuelle automatisée.
