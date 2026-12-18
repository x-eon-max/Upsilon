#include <escher/button.h>
#include <escher/palette.h>
#include <escher/window.h>
#include <ion.h>
#include <assert.h>

Button::Button(Responder * parentResponder, I18n::Message textBody, Invocation invocation, const KDFont * font, KDColor textColor) :
  HighlightCell(),
  Responder(parentResponder),
  m_messageTextView(font, textBody, 0.5f, 0.5f, textColor, Palette::ButtonBackground),
  m_invocation(invocation),
  m_font(font)
{
}

void Button::setMessage(I18n::Message message) {
  m_messageTextView.setMessage(message);
}

int Button::numberOfSubviews() const {
  return 1;
}

View * Button::subviewAtIndex(int index) {
  assert(index == 0);
  return &m_messageTextView;
}

void Button::layoutSubviews(bool force) {
  m_messageTextView.setFrame(bounds(), force);
}

bool Button::handleEvent(Ion::Events::Event event) {
  if (event == Ion::Events::OK || event == Ion::Events::EXE) {
    if (Window::animationsEnabled() && window() != nullptr && !bounds().isEmpty()) {
      KDRect absFrame = absoluteVisibleFrame();
      if (!absFrame.isEmpty()) {
        KDContext * ctx = KDIonContext::sharedContext();
        KDColor baseBg = highlightedBackgroundColor();
        KDColor rippleColor = KDColor::blend(Palette::Control, baseBg, 130);
        constexpr uint32_t k_rippleDurationMs = 95;
        uint64_t startTime = Ion::Timing::millis();
        while (true) {
          uint64_t elapsed = (Ion::Timing::millis() - startTime) + 16;
          if (elapsed >= k_rippleDurationMs) {
            break;
          }
          float u = 1.0f - static_cast<float>(elapsed) / static_cast<float>(k_rippleDurationMs);
          float progress = 1.0f - u * u * u;
          KDCoordinate ripW = static_cast<KDCoordinate>(absFrame.width() * progress);
          KDCoordinate ripX = absFrame.x() + (absFrame.width() - ripW) / 2;
          Ion::Display::waitForVBlank();
          ctx->setOrigin(KDPointZero);
          ctx->setClippingRect(absFrame);
          ctx->fillRect(KDRect(ripX, absFrame.y() + 1, ripW, absFrame.height() - 2), rippleColor);
          // Re-draw text label centered on top of the ripple
          KDPoint labelOrigin = m_messageTextView.absoluteOrigin();
          ctx->setOrigin(labelOrigin);
          ctx->setClippingRect(m_messageTextView.absoluteVisibleFrame());
          m_messageTextView.setBackgroundColor(rippleColor);
          m_messageTextView.drawRect(ctx, m_messageTextView.bounds());
        }
        m_messageTextView.setBackgroundColor(baseBg);
        markRectAsDirty(bounds());
      }
    }
    m_invocation.perform(this);
    return true;
  }
  return false;
}

void Button::setHighlighted(bool highlight) {
  HighlightCell::setHighlighted(highlight);
  KDColor backgroundColor = highlight? highlightedBackgroundColor() : Palette::ButtonBackground;
  m_messageTextView.setBackgroundColor(backgroundColor);
  markRectAsDirty(bounds());
}

KDSize Button::minimalSizeForOptimalDisplay() const {
  KDSize textSize = m_messageTextView.minimalSizeForOptimalDisplay();
  return KDSize(textSize.width() + (m_font == KDFont::SmallFont ? k_horizontalMarginSmall : k_horizontalMarginLarge), textSize.height() + k_verticalMargin);
}
