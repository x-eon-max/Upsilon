#include <escher/window.h>
#include <escher/palette.h>
#include <ion.h>
extern "C" {
#include <assert.h>
}

bool Window::s_animationsEnabled = true;

namespace {

// Ease-out cubic: starts fast and lands smoothly (Android Material Decelerate feel)
static inline float easeOutCubicRemaining(uint64_t elapsedMs, uint32_t durationMs) {
  if (elapsedMs >= durationMs) {
    return 0.0f;
  }
  float u = 1.0f - static_cast<float>(elapsedMs) / static_cast<float>(durationMs);
  return u * u * u;
}

// Returns true if the user pressed a NEW key during the animation (keeps UI snappy!)
static inline bool checkKeyboardInterrupt(uint64_t & initialKeys) {
  uint64_t nowKeys = static_cast<uint64_t>(Ion::Keyboard::scan());
  if (nowKeys == 0) {
    initialKeys = 0;
    return false;
  }
  if ((nowKeys & ~initialKeys) != 0) {
    return true;
  }
  return false;
}

static inline void drawRoundedFocusBorder(KDContext * ctx, KDRect r, KDColor color, KDColor glow) {
  if (r.width() < 6 || r.height() < 6) {
    return;
  }
  KDCoordinate x = r.x();
  KDCoordinate y = r.y();
  KDCoordinate w = r.width();
  KDCoordinate h = r.height();

  // Outer 1px soft halo (rounded corners)
  ctx->fillRect(KDRect(x + 2, y, w - 4, 1), glow);
  ctx->fillRect(KDRect(x + 2, y + h - 1, w - 4, 1), glow);
  ctx->fillRect(KDRect(x, y + 2, 1, h - 4), glow);
  ctx->fillRect(KDRect(x + w - 1, y + 2, 1, h - 4), glow);

  // Crisp 2px rounded accent border
  ctx->fillRect(KDRect(x + 2, y + 1, w - 4, 2), color);
  ctx->fillRect(KDRect(x + 2, y + h - 3, w - 4, 2), color);
  ctx->fillRect(KDRect(x + 1, y + 2, 2, h - 4), color);
  ctx->fillRect(KDRect(x + w - 3, y + 2, 2, h - 4), color);
}

} // namespace

void Window::scheduleTransition(View * targetView, Transition transition) {
  if (!s_animationsEnabled || targetView == nullptr || transition == Transition::None) {
    return;
  }
  m_transitionView = targetView;
  m_pendingTransition = transition;
  m_transitionOnContentView = false;
  // Page transitions supersede micro-animations
  m_animMode = AnimMode::None;
  m_animView = nullptr;
}

void Window::scheduleContentTransition(Transition transition) {
  if (!s_animationsEnabled || transition == Transition::None) {
    return;
  }
  m_transitionView = nullptr;
  m_pendingTransition = transition;
  m_transitionOnContentView = true;
  m_animMode = AnimMode::None;
  m_animView = nullptr;
}

void Window::scheduleFocusAnimation(View * containerView, KDRect fromRect, KDRect toRect) {
  if (!s_animationsEnabled || m_pendingTransition != Transition::None ||
      containerView == nullptr || fromRect.isEmpty() || toRect.isEmpty() || fromRect == toRect) {
    return;
  }
  // Tab indicator & scroll animations take priority over focus
  if (m_animMode == AnimMode::Scroll || m_animMode == AnimMode::TabIndicator) {
    return;
  }
  m_animView = containerView;
  m_animMode = AnimMode::Focus;
  m_animFromRect = fromRect;
  m_animToRect = toRect;
}

void Window::scheduleScrollAnimation(View * scrollView, KDCoordinate deltaX, KDCoordinate deltaY) {
  if (!s_animationsEnabled || m_pendingTransition != Transition::None ||
      scrollView == nullptr || (deltaX == 0 && deltaY == 0)) {
    return;
  }
  if (m_animMode == AnimMode::TabIndicator) {
    return;
  }
  m_animView = scrollView;
  m_animMode = AnimMode::Scroll;
  m_scrollDeltaX = deltaX;
  m_scrollDeltaY = deltaY;
}

void Window::scheduleTabIndicatorAnimation(View * tabView, KDRect fromRect, KDRect toRect) {
  if (!s_animationsEnabled || m_pendingTransition != Transition::None ||
      tabView == nullptr || fromRect.isEmpty() || toRect.isEmpty() || fromRect == toRect) {
    return;
  }
  m_animView = tabView;
  m_animMode = AnimMode::TabIndicator;
  m_animFromRect = fromRect;
  m_animToRect = toRect;
}

void Window::cancelTransition() {
  m_transitionView = nullptr;
  m_pendingTransition = Transition::None;
  m_transitionOnContentView = false;
  m_animView = nullptr;
  m_animMode = AnimMode::None;
}

void Window::performTransition(bool force) {
  Transition transition = m_pendingTransition;
  View * targetView = m_transitionOnContentView ? m_contentView : m_transitionView;
  cancelTransition();

  if (!s_animationsEnabled || transition == Transition::None ||
      targetView == nullptr || targetView->window() != this) {
    if (force) {
      markRectAsDirty(bounds());
    }
    Ion::Display::waitForVBlank();
    View::redraw(bounds());
    return;
  }

  KDRect targetClip = targetView->absoluteVisibleFrame().intersectedWith(bounds());
  if (targetClip.isEmpty()) {
    if (force) {
      markRectAsDirty(bounds());
    }
    Ion::Display::waitForVBlank();
    View::redraw(bounds());
    return;
  }

  // First update any chrome above the animated region (TitleBar, StackHeader, TabBar)
  if (targetClip.y() > 0) {
    Ion::Display::waitForVBlank();
    View::redraw(KDRect(0, 0, bounds().width(), targetClip.y()));
  }

  KDCoordinate startOffsetX = 0;
  KDCoordinate startOffsetY = 0;
  uint32_t durationMs = 200;

  switch (transition) {
    case Transition::SlideLeft:
      startOffsetX = (targetClip.width() * 4) / 5;
      durationMs = 200;
      break;
    case Transition::SlideRight:
      startOffsetX = -((targetClip.width() * 4) / 5);
      durationMs = 200;
      break;
    case Transition::SlideUp:
      startOffsetY = (targetClip.height() * 3) / 4;
      durationMs = 220;
      break;
    case Transition::SlideDown:
      startOffsetY = -((targetClip.height() * 3) / 4);
      durationMs = 220;
      break;
    case Transition::ModalSlideUp:
      startOffsetY = targetClip.height() / 2;
      if (startOffsetY > 96) {
        startOffsetY = 96;
      }
      durationMs = 175;
      break;
    default:
      break;
  }

  // Soft 4px Material elevation shadow on the leading edge
  KDColor shadows[4] = {
    KDColor::blend(Palette::PrimaryText, Palette::BackgroundApps, 115),
    KDColor::blend(Palette::PrimaryText, Palette::BackgroundApps, 72),
    KDColor::blend(Palette::PrimaryText, Palette::BackgroundApps, 36),
    KDColor::blend(Palette::PrimaryText, Palette::BackgroundApps, 14),
  };
  KDContext * ctx = KDIonContext::sharedContext();
  uint64_t initialKeys = static_cast<uint64_t>(Ion::Keyboard::scan());
  uint64_t startTime = Ion::Timing::millis();
  constexpr uint32_t k_initialLeadMs = 16;

  while (true) {
    if (checkKeyboardInterrupt(initialKeys)) {
      break;
    }
    uint64_t elapsed = (Ion::Timing::millis() - startTime) + k_initialLeadMs;
    if (elapsed >= durationMs) {
      break;
    }
    float remaining = easeOutCubicRemaining(elapsed, durationMs);
    KDCoordinate dx = static_cast<KDCoordinate>(startOffsetX * remaining);
    KDCoordinate dy = static_cast<KDCoordinate>(startOffsetY * remaining);
    if (dx == 0 && dy == 0) {
      break;
    }

    Ion::Display::waitForVBlank();

    ctx->setOrigin(KDPointZero);
    ctx->setClippingRect(targetClip);
    if (dx > 0) {
      KDCoordinate edgeX = targetClip.x() + dx;
      for (int s = 0; s < 4; s++) {
        ctx->fillRect(KDRect(edgeX - 1 - s, targetClip.y(), 1, targetClip.height()), shadows[s]);
      }
    } else if (dx < 0) {
      KDCoordinate edgeX = targetClip.x() + targetClip.width() + dx;
      for (int s = 0; s < 4; s++) {
        ctx->fillRect(KDRect(edgeX + s, targetClip.y(), 1, targetClip.height()), shadows[s]);
      }
    } else if (dy > 0) {
      KDCoordinate edgeY = targetClip.y() + dy;
      for (int s = 0; s < 4; s++) {
        ctx->fillRect(KDRect(targetClip.x(), edgeY - 1 - s, targetClip.width(), 1), shadows[s]);
      }
    } else if (dy < 0) {
      KDCoordinate edgeY = targetClip.y() + targetClip.height() + dy;
      for (int s = 0; s < 4; s++) {
        ctx->fillRect(KDRect(targetClip.x(), edgeY + s, targetClip.width(), 1), shadows[s]);
      }
    }

    View::setRenderTransform(dx, dy, targetClip);
    targetView->redraw(targetView->bounds(), targetView->bounds());
    View::clearRenderTransform();
  }

  View::clearRenderTransform();
  if (force) {
    markRectAsDirty(bounds());
  } else {
    targetView->markRectAsDirty(targetView->bounds());
  }
  Ion::Display::waitForVBlank();
  View::redraw(bounds());
}

void Window::performScrollAnimation(bool force) {
  View * scrollView = m_animView;
  KDCoordinate deltaX = m_scrollDeltaX;
  KDCoordinate deltaY = m_scrollDeltaY;
  m_animView = nullptr;
  m_animMode = AnimMode::None;

  if (!s_animationsEnabled || scrollView == nullptr || scrollView->window() != this) {
    if (force) {
      markRectAsDirty(bounds());
    }
    Ion::Display::waitForVBlank();
    View::redraw(bounds());
    return;
  }

  KDRect clip = scrollView->absoluteVisibleFrame().intersectedWith(bounds());
  if (clip.isEmpty()) {
    Ion::Display::waitForVBlank();
    View::redraw(bounds());
    return;
  }

  constexpr uint32_t k_scrollDurationMs = 145;
  constexpr uint32_t k_initialLeadMs = 16;
  uint64_t initialKeys = static_cast<uint64_t>(Ion::Keyboard::scan());
  uint64_t startTime = Ion::Timing::millis();

  while (true) {
    if (checkKeyboardInterrupt(initialKeys)) {
      break;
    }
    uint64_t elapsed = (Ion::Timing::millis() - startTime) + k_initialLeadMs;
    if (elapsed >= k_scrollDurationMs) {
      break;
    }
    float remaining = easeOutCubicRemaining(elapsed, k_scrollDurationMs);
    KDCoordinate dx = static_cast<KDCoordinate>(deltaX * remaining);
    KDCoordinate dy = static_cast<KDCoordinate>(deltaY * remaining);
    if (dx == 0 && dy == 0) {
      break;
    }

    Ion::Display::waitForVBlank();
    View::setRenderTransform(dx, dy, clip);
    scrollView->redraw(scrollView->bounds(), scrollView->bounds());
    View::clearRenderTransform();
  }

  View::clearRenderTransform();
  if (force) {
    markRectAsDirty(bounds());
  } else {
    scrollView->markRectAsDirty(scrollView->bounds());
  }
  Ion::Display::waitForVBlank();
  View::redraw(bounds());
}

void Window::performFocusAnimation(bool force) {
  View * containerView = m_animView;
  KDRect fromRect = m_animFromRect;
  KDRect toRect = m_animToRect;
  m_animView = nullptr;
  m_animMode = AnimMode::None;

  if (!s_animationsEnabled || containerView == nullptr || containerView->window() != this) {
    if (force) {
      markRectAsDirty(bounds());
    }
    Ion::Display::waitForVBlank();
    View::redraw(bounds());
    return;
  }

  KDRect containerClip = containerView->absoluteVisibleFrame().intersectedWith(bounds());
  KDRect dirtyAbs = fromRect.unionedWith(toRect).intersectedWith(containerClip);
  if (dirtyAbs.isEmpty()) {
    Ion::Display::waitForVBlank();
    View::redraw(bounds());
    return;
  }

  // First let the window commit any pending dirty updates cleanly so old/new cells are up to date
  if (force) {
    markRectAsDirty(bounds());
  }
  Ion::Display::waitForVBlank();
  View::redraw(bounds());

  bool isVerticalList = (fromRect.x() == toRect.x() && fromRect.width() == toRect.width() && toRect.height() >= 20);
  uint32_t durationMs = isVerticalList ? 135 : 150;
  constexpr uint32_t k_initialLeadMs = 16;

  KDColor accent = Palette::Control;
  KDColor accentGlow = KDColor::blend(Palette::Control, Palette::ListCellBackgroundSelected, 120);
  KDContext * ctx = KDIonContext::sharedContext();

  // Compute local dirty rect inside containerView for fast per-frame background restoration
  KDPoint containerOrigin = containerView->absoluteOrigin();
  KDRect localDirty = dirtyAbs.translatedBy(containerOrigin.opposite()).intersectedWith(containerView->bounds());

  uint64_t initialKeys = static_cast<uint64_t>(Ion::Keyboard::scan());
  uint64_t startTime = Ion::Timing::millis();

  while (true) {
    if (checkKeyboardInterrupt(initialKeys)) {
      break;
    }
    uint64_t elapsed = (Ion::Timing::millis() - startTime) + k_initialLeadMs;
    if (elapsed >= durationMs) {
      break;
    }
    float remaining = easeOutCubicRemaining(elapsed, durationMs);
    float progress = 1.0f - remaining;

    KDCoordinate curX = fromRect.x() + static_cast<KDCoordinate>((toRect.x() - fromRect.x()) * progress);
    KDCoordinate curY = fromRect.y() + static_cast<KDCoordinate>((toRect.y() - fromRect.y()) * progress);
    KDCoordinate curW = fromRect.width() + static_cast<KDCoordinate>((toRect.width() - fromRect.width()) * progress);
    KDCoordinate curH = fromRect.height() + static_cast<KDCoordinate>((toRect.height() - fromRect.height()) * progress);
    KDRect curRect(curX, curY, curW, curH);

    Ion::Display::waitForVBlank();

    // Restore just the 2-cell area to erase the previous indicator position cleanly
    if (!localDirty.isEmpty()) {
      containerView->redraw(localDirty, localDirty);
    }

    ctx->setOrigin(KDPointZero);
    ctx->setClippingRect(containerClip);
    if (isVerticalList) {
      // Android Material sliding left accent pill + subtle bottom highlight bar
      KDCoordinate pillMargin = (curH > 12) ? 4 : 2;
      KDCoordinate pillH = curH - 2 * pillMargin;
      ctx->fillRect(KDRect(curX + 1, curY + pillMargin + 1, 3, pillH - 2), accent);
      ctx->fillRect(KDRect(curX + 2, curY + pillMargin, 1, pillH), accent);
      ctx->fillRect(KDRect(curX + 4, curY + pillMargin + 1, 1, pillH - 2), accentGlow);
      // Subtle horizontal glide underline
      ctx->fillRect(KDRect(curX + 4, curY + curH - 2, curW - 8, 1), accentGlow);
    } else {
      // 2D Grid (Home icons, Atomic table) or Horizontal Buttons: sliding rounded focus ring
      drawRoundedFocusBorder(ctx, curRect, accent, accentGlow);
    }
  }

  // Final clean restore at resting state
  if (!localDirty.isEmpty()) {
    Ion::Display::waitForVBlank();
    containerView->redraw(localDirty, localDirty);
  }
}

void Window::performTabIndicatorAnimation(bool force) {
  View * tabView = m_animView;
  KDRect fromRect = m_animFromRect;
  KDRect toRect = m_animToRect;
  m_animView = nullptr;
  m_animMode = AnimMode::None;

  if (!s_animationsEnabled || tabView == nullptr || tabView->window() != this) {
    if (force) {
      markRectAsDirty(bounds());
    }
    Ion::Display::waitForVBlank();
    View::redraw(bounds());
    return;
  }

  // First redraw the window cleanly so tab labels/states are updated
  if (force) {
    markRectAsDirty(bounds());
  }
  Ion::Display::waitForVBlank();
  View::redraw(bounds());

  KDRect tabClip = tabView->absoluteVisibleFrame().intersectedWith(bounds());
  if (tabClip.isEmpty()) {
    return;
  }

  constexpr uint32_t k_tabDurationMs = 160;
  constexpr uint32_t k_initialLeadMs = 16;
  constexpr KDCoordinate k_barHeight = 3;
  KDCoordinate barY = tabClip.y() + tabClip.height() - k_barHeight;
  KDColor barColor = Palette::Control;
  KDContext * ctx = KDIonContext::sharedContext();

  KDRect localBarRect(0, tabView->bounds().height() - k_barHeight, tabView->bounds().width(), k_barHeight);
  uint64_t initialKeys = static_cast<uint64_t>(Ion::Keyboard::scan());
  uint64_t startTime = Ion::Timing::millis();

  while (true) {
    if (checkKeyboardInterrupt(initialKeys)) {
      break;
    }
    uint64_t elapsed = (Ion::Timing::millis() - startTime) + k_initialLeadMs;
    if (elapsed >= k_tabDurationMs) {
      break;
    }
    float remaining = easeOutCubicRemaining(elapsed, k_tabDurationMs);
    float progress = 1.0f - remaining;

    KDCoordinate curX = fromRect.x() + static_cast<KDCoordinate>((toRect.x() - fromRect.x()) * progress);
    KDCoordinate curW = fromRect.width() + static_cast<KDCoordinate>((toRect.width() - fromRect.width()) * progress);

    Ion::Display::waitForVBlank();
    tabView->redraw(localBarRect, localBarRect);
    ctx->setOrigin(KDPointZero);
    ctx->setClippingRect(tabClip);
    ctx->fillRect(KDRect(curX + 4, barY, curW - 8, k_barHeight), barColor);
  }

  Ion::Display::waitForVBlank();
  tabView->redraw(localBarRect, localBarRect);
}

void Window::redraw(bool force) {
  if (m_pendingTransition != Transition::None) {
    performTransition(force);
    return;
  }
  if (m_animMode == AnimMode::TabIndicator) {
    performTabIndicatorAnimation(force);
    return;
  }
  if (m_animMode == AnimMode::Scroll) {
    performScrollAnimation(force);
    return;
  }
  if (m_animMode == AnimMode::Focus) {
    performFocusAnimation(force);
    return;
  }
  if (force) {
    markRectAsDirty(bounds());
  }
  Ion::Display::waitForVBlank();
  View::redraw(bounds());
}

void Window::setContentView(View * contentView) {
  if (!m_transitionOnContentView) {
    cancelTransition();
  }
  m_contentView = contentView;
  markRectAsDirty(bounds());
  layoutSubviews();
}

const Window * Window::window() const {
  return this;
}

int Window::numberOfSubviews() const {
  return (m_contentView == nullptr ? 0 : 1);
}

View * Window::subviewAtIndex(int index) {
  assert(m_contentView != nullptr && index == 0);
  return m_contentView;
}

void Window::layoutSubviews(bool force) {
  if (m_contentView != nullptr) {
    m_contentView->setFrame(bounds(), force);
  }
}

#if ESCHER_VIEW_LOGGING
const char * Window::className() const {
  return "Window";
}
#endif
