#ifndef ESCHER_WINDOW_H
#define ESCHER_WINDOW_H

#include <escher/view.h>

class Window : public View {
public:
  enum class Transition : uint8_t {
    None = 0,
    SlideLeft,
    SlideRight,
    SlideUp,
    SlideDown,
    ModalSlideUp
  };

  Window() :
    m_contentView(nullptr),
    m_transitionView(nullptr),
    m_pendingTransition(Transition::None),
    m_transitionOnContentView(false),
    m_animView(nullptr),
    m_animMode(AnimMode::None),
    m_animFromRect(KDRectZero),
    m_animToRect(KDRectZero),
    m_scrollDeltaX(0),
    m_scrollDeltaY(0) {}

  virtual void redraw(bool force = false);
  void setContentView(View * contentView);
  void scheduleTransition(View * targetView, Transition transition);
  void scheduleContentTransition(Transition transition);
  void scheduleFocusAnimation(View * containerView, KDRect fromRect, KDRect toRect);
  void scheduleScrollAnimation(View * scrollView, KDCoordinate deltaX, KDCoordinate deltaY);
  void scheduleTabIndicatorAnimation(View * tabView, KDRect fromRect, KDRect toRect);
  void cancelTransition();

  static bool animationsEnabled() { return s_animationsEnabled; }
  static void setAnimationsEnabled(bool enabled) { s_animationsEnabled = enabled; }
protected:
#if ESCHER_VIEW_LOGGING
  const char * className() const override;
#endif
  int numberOfSubviews() const override;
  void layoutSubviews(bool force = false) override;
  View * subviewAtIndex(int index) override;
  View * m_contentView;
private:
  enum class AnimMode : uint8_t {
    None = 0,
    Focus,
    Scroll,
    TabIndicator
  };
  const Window * window() const override;
  void performTransition(bool force);
  void performFocusAnimation(bool force);
  void performScrollAnimation(bool force);
  void performTabIndicatorAnimation(bool force);
  View * m_transitionView;
  Transition m_pendingTransition;
  bool m_transitionOnContentView;
  View * m_animView;
  AnimMode m_animMode;
  KDRect m_animFromRect;
  KDRect m_animToRect;
  KDCoordinate m_scrollDeltaX;
  KDCoordinate m_scrollDeltaY;
  static bool s_animationsEnabled;
};

#endif
