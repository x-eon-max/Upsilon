#include "inequation_result_controller.h"
#include <apps/i18n.h>
#include <escher/palette.h>
#include <escher/window.h>
#include <kandinsky/font.h>
#include <string.h>

namespace Inequations {

namespace {

static void drawNfc(KDContext * ctx, const char * text, int byteLen, KDPoint p,
                    const KDFont * font, KDColor fg, KDColor bg) {
  char nfd[220];
  InequationSolver::nfcToNfd(text, byteLen, nfd, sizeof(nfd));
  ctx->drawString(nfd, p, font, fg, bg);
}

static void fillRoundedRect(KDContext * ctx, KDRect r, KDColor fill) {
  if (r.width() < 4 || r.height() < 4) {
    ctx->fillRect(r, fill);
    return;
  }
  ctx->fillRect(KDRect(r.x() + 2, r.y(), r.width() - 4, r.height()), fill);
  ctx->fillRect(KDRect(r.x(), r.y() + 2, r.width(), r.height() - 4), fill);
  ctx->fillRect(KDRect(r.x() + 1, r.y() + 1, r.width() - 2, r.height() - 2), fill);
}

static void drawRoundedBorder(KDContext * ctx, KDRect r, KDColor border) {
  if (r.width() < 4 || r.height() < 4) return;
  ctx->fillRect(KDRect(r.x() + 2, r.y(), r.width() - 4, 1), border);
  ctx->fillRect(KDRect(r.x() + 2, r.bottom(), r.width() - 4, 1), border);
  ctx->fillRect(KDRect(r.x(), r.y() + 2, 1, r.height() - 4), border);
  ctx->fillRect(KDRect(r.right(), r.y() + 2, 1, r.height() - 4), border);
  ctx->setPixel(KDPoint(r.x() + 1, r.y() + 1), border);
  ctx->setPixel(KDPoint(r.right() - 1, r.y() + 1), border);
  ctx->setPixel(KDPoint(r.x() + 1, r.bottom() - 1), border);
  ctx->setPixel(KDPoint(r.right() - 1, r.bottom() - 1), border);
}

static int countLines(const char * s) {
  if (!s || !*s) return 0;
  int n = 1;
  for (const char * p = s; *p; p++) {
    if (*p == '\n') n++;
  }
  return n;
}

static constexpr KDCoordinate k_marginX = 8;
static constexpr KDCoordinate k_gap = 7;
static constexpr KDCoordinate k_solCardH = 56;
static constexpr KDCoordinate k_numLineH = 52;
static constexpr KDCoordinate k_signTableH = 44;
static constexpr KDCoordinate k_detLineH = 15;

} // namespace

InequationResultView::InequationResultView() :
  View(),
  m_result{},
  m_scrollY(0)
{
}

void InequationResultView::setResult(const SolveResult & result) {
  m_result = result;
  m_scrollY = 0;
  markRectAsDirty(bounds());
}

KDCoordinate InequationResultView::totalContentHeight() const {
  KDCoordinate h = k_gap + k_solCardH + k_gap;
  if (m_result.valid) {
    h += k_numLineH + k_gap;
    if (m_result.numCritical >= 1 && m_result.numCritical <= 4) {
      h += k_signTableH + k_gap;
    }
  }
  int detLines = countLines(m_result.detailsText);
  if (detLines > 0) {
    h += 16 + detLines * k_detLineH + 10 + k_gap;
  }
  return h;
}

bool InequationResultView::scrollBy(KDCoordinate deltaY) {
  KDCoordinate maxS = totalContentHeight() - m_frame.height();
  if (maxS < 0) maxS = 0;
  KDCoordinate next = m_scrollY + deltaY;
  if (next < 0) next = 0;
  if (next > maxS) next = maxS;
  if (next == m_scrollY) {
    return false;
  }
  KDCoordinate applied = next - m_scrollY;
  m_scrollY = next;
  if (const Window * w = window()) {
    const_cast<Window *>(w)->scheduleScrollAnimation(this, 0, applied);
  }
  markRectAsDirty(bounds());
  return true;
}

void InequationResultView::drawNumberLine(KDContext * ctx, KDRect box) const {
  KDColor bg = Palette::BackgroundHard;
  fillRoundedRect(ctx, box, bg);
  drawRoundedBorder(ctx, box, Palette::GrayMiddle);

  // Axis coordinates inside box
  KDCoordinate axLeft = box.x() + 18;
  KDCoordinate axRight = box.right() - 18;
  KDCoordinate axY = box.y() + 21;
  KDCoordinate axW = axRight - axLeft;

  // Base neutral axis line
  ctx->fillRect(KDRect(axLeft, axY, axW, 2), Palette::GrayDark);
  // Right arrowhead
  ctx->drawLine(KDPoint(axRight - 5, axY - 4), KDPoint(axRight, axY), Palette::GrayDark);
  ctx->drawLine(KDPoint(axRight - 5, axY + 5), KDPoint(axRight, axY + 1), Palette::GrayDark);

  // -∞ and +∞ edge labels
  drawNfc(ctx, "-∞", 4, KDPoint(box.x() + 4, axY - 16), KDFont::SmallFont, Palette::SecondaryText, bg);
  drawNfc(ctx, "+∞", 4, KDPoint(box.right() - 20, axY - 16), KDFont::SmallFont, Palette::SecondaryText, bg);

  // Evenly place critical points along axis so labels never collide
  int nC = m_result.numCritical;
  if (nC > 5) nC = 5; // Show up to 5 neatly spaced points on the diagram
  KDCoordinate critX[SolveResult::k_maxCrit];
  for (int i = 0; i < nC; i++) {
    critX[i] = static_cast<KDCoordinate>(axLeft + ((i + 1) * axW) / (nC + 1));
  }

  auto mapX = [&](double val, bool isStartInf, bool isEndInf) -> KDCoordinate {
    if (isStartInf) return axLeft;
    if (isEndInf) return axRight - 2;
    for (int i = 0; i < nC; i++) {
      double d = m_result.critical[i].x - val;
      if (d < 0) d = -d;
      if (d < 1e-3) return critX[i];
    }
    return axLeft + axW / 2;
  };

  // Highlight solution intervals in bold green bar
  KDColor solColor = Palette::Green;
  for (int i = 0; i < m_result.numIntervals; i++) {
    const SolutionInterval & iv = m_result.intervals[i];
    if (iv.isSingleton) {
      KDCoordinate px = mapX(iv.start, false, false);
      ctx->fillCircle(KDPoint(px, axY + 1), 5, solColor);
      continue;
    }
    KDCoordinate x0 = mapX(iv.start, iv.startInf, false);
    KDCoordinate x1 = mapX(iv.end, false, iv.endInf);
    if (x1 > x0) {
      ctx->fillRect(KDRect(x0, axY - 2, x1 - x0, 6), solColor);
    }
  }

  // Draw critical markers and labels
  for (int i = 0; i < nC; i++) {
    KDCoordinate px = critX[i];
    const CriticalPoint & cp = m_result.critical[i];
    if (cp.kind == CriticalKind::Pole) {
      // Red forbidden value double vertical bar
      ctx->fillRect(KDRect(px - 2, axY - 6, 2, 14), Palette::Red);
      ctx->fillRect(KDRect(px + 2, axY - 6, 2, 14), Palette::Red);
    } else if (cp.included) {
      ctx->fillCircle(KDPoint(px, axY + 1), 4, solColor);
    } else {
      ctx->fillCircle(KDPoint(px, axY + 1), 4, Palette::AccentText);
      ctx->fillCircle(KDPoint(px, axY + 1), 2, bg);
    }

    char lbl[20];
    InequationSolver::formatNumber(cp.x, lbl, sizeof(lbl));
    int len = static_cast<int>(strlen(lbl));
    KDCoordinate lx = px - (len * 7) / 2;
    if (lx < box.x() + 4) lx = box.x() + 4;
    if (lx + len * 7 > box.right() - 4) lx = box.right() - 4 - len * 7;
    KDColor lblCol = (cp.kind == CriticalKind::Pole) ? Palette::Red : Palette::PrimaryText;
    ctx->drawString(lbl, KDPoint(lx, axY + 11), KDFont::SmallFont, lblCol, bg);
  }
}

void InequationResultView::drawSignTable(KDContext * ctx, KDRect box) const {
  KDColor bg = Palette::BackgroundHard;
  fillRoundedRect(ctx, box, bg);
  drawRoundedBorder(ctx, box, Palette::GrayMiddle);

  KDCoordinate midY = box.y() + box.height() / 2;
  KDCoordinate col0W = 40;
  ctx->fillRect(KDRect(box.x() + 1, midY, box.width() - 2, 1), Palette::GrayMiddle);
  ctx->fillRect(KDRect(box.x() + col0W, box.y() + 1, 1, box.height() - 2), Palette::GrayMiddle);

  ctx->drawString("x", KDPoint(box.x() + 16, box.y() + 4), KDFont::SmallFont, Palette::SecondaryText, bg);
  ctx->drawString("f(x)", KDPoint(box.x() + 6, midY + 4), KDFont::SmallFont, Palette::SecondaryText, bg);

  int nC = m_result.numCritical;
  KDCoordinate areaX = box.x() + col0W + 4;
  KDCoordinate areaW = box.width() - col0W - 8;

  // Draw -∞ and +∞
  drawNfc(ctx, "-∞", 4, KDPoint(areaX, box.y() + 4), KDFont::SmallFont, Palette::SecondaryText, bg);
  drawNfc(ctx, "+∞", 4, KDPoint(box.right() - 18, box.y() + 4), KDFont::SmallFont, Palette::SecondaryText, bg);

  // Critical x positions inside table
  KDCoordinate cx[4];
  for (int i = 0; i < nC; i++) {
    cx[i] = static_cast<KDCoordinate>(areaX + ((i + 1) * areaW) / (nC + 1));
    char lbl[16];
    InequationSolver::formatNumber(m_result.critical[i].x, lbl, sizeof(lbl));
    int len = static_cast<int>(strlen(lbl));
    ctx->drawString(lbl, KDPoint(cx[i] - (len * 7) / 2, box.y() + 4), KDFont::SmallFont, Palette::PrimaryText, bg);

    if (m_result.critical[i].kind == CriticalKind::Pole) {
      ctx->fillRect(KDRect(cx[i] - 2, midY + 2, 1, box.bottom() - midY - 3), Palette::Red);
      ctx->fillRect(KDRect(cx[i] + 1, midY + 2, 1, box.bottom() - midY - 3), Palette::Red);
    } else if (m_result.critical[i].kind == CriticalKind::Root) {
      ctx->fillRect(KDRect(cx[i], midY + 1, 1, box.bottom() - midY - 2), Palette::GrayMiddle);
      ctx->drawString("0", KDPoint(cx[i] - 3, midY + 4), KDFont::SmallFont, Palette::AccentText, bg);
    } else {
      ctx->fillRect(KDRect(cx[i], midY + 1, 1, box.bottom() - midY - 2), Palette::GrayDark);
    }
  }

  // Signs in each open interval
  for (int s = 0; s <= nC; s++) {
    KDCoordinate xL = (s == 0) ? (areaX + 12) : cx[s - 1];
    KDCoordinate xR = (s == nC) ? (box.right() - 16) : cx[s];
    KDCoordinate xm = (xL + xR) / 2 - 3;
    if (!m_result.segmentInDomain[s]) {
      ctx->drawString("/", KDPoint(xm, midY + 4), KDFont::SmallFont, Palette::GrayDark, bg);
    } else if (m_result.segmentSign[s] > 0) {
      ctx->drawString("+", KDPoint(xm, midY + 4), KDFont::SmallFont, Palette::Green, bg);
    } else if (m_result.segmentSign[s] < 0) {
      ctx->drawString("-", KDPoint(xm, midY + 4), KDFont::SmallFont, Palette::Red, bg);
    } else {
      ctx->drawString("0", KDPoint(xm, midY + 4), KDFont::SmallFont, Palette::SecondaryText, bg);
    }
  }
}

void InequationResultView::drawRect(KDContext * ctx, KDRect rect) const {
  (void)rect;
  KDCoordinate w = m_frame.width();
  KDCoordinate h = m_frame.height();
  KDCoordinate cardW = w - k_marginX * 2 - 4;

  ctx->fillRect(bounds(), Palette::BackgroundAppsSecondary);

  KDCoordinate y = k_gap - m_scrollY;

  // 1. Solution summary card
  KDRect solCard(k_marginX, y, cardW, k_solCardH);
  if (solCard.bottom() >= 0 && solCard.y() < h) {
    KDColor bg = Palette::BackgroundHard;
    KDColor stripe = m_result.valid ? (m_result.numIntervals > 0 ? Palette::Green : Palette::Orange) : Palette::Red;
    fillRoundedRect(ctx, solCard, bg);
    drawRoundedBorder(ctx, solCard, Palette::GrayMiddle);
    ctx->fillRect(KDRect(solCard.x() + 1, solCard.y() + 3, 3, solCard.height() - 6), stripe);

    // Header: inequality + method
    drawNfc(ctx, m_result.headerText, static_cast<int>(strlen(m_result.headerText)),
            KDPoint(solCard.x() + 10, solCard.y() + 5), KDFont::SmallFont, Palette::PrimaryText, bg);
    drawNfc(ctx, m_result.methodText, static_cast<int>(strlen(m_result.methodText)),
            KDPoint(solCard.x() + 10, solCard.y() + 20), KDFont::SmallFont, Palette::SecondaryText, bg);

    // Highlighted solution set S = ...
    int sLen = static_cast<int>(strlen(m_result.solutionText));
    const KDFont * sFont = (sLen <= 27) ? KDFont::LargeFont : KDFont::SmallFont;
    KDCoordinate sy = (sFont == KDFont::LargeFont) ? (solCard.y() + 34) : (solCard.y() + 37);
    drawNfc(ctx, m_result.solutionText, sLen, KDPoint(solCard.x() + 10, sy), sFont, Palette::AccentText, bg);
  }
  y += k_solCardH + k_gap;

  // 2. Number line visualization
  if (m_result.valid) {
    KDRect nlBox(k_marginX, y, cardW, k_numLineH);
    if (nlBox.bottom() >= 0 && nlBox.y() < h) {
      drawNumberLine(ctx, nlBox);
    }
    y += k_numLineH + k_gap;

    // 3. Sign table (for 1..4 critical points)
    if (m_result.numCritical >= 1 && m_result.numCritical <= 4) {
      KDRect stBox(k_marginX, y, cardW, k_signTableH);
      if (stBox.bottom() >= 0 && stBox.y() < h) {
        drawSignTable(ctx, stBox);
      }
      y += k_signTableH + k_gap;
    }
  }

  // 4. Step-by-step details card
  int detLines = countLines(m_result.detailsText);
  if (detLines > 0) {
    KDCoordinate detH = static_cast<KDCoordinate>(12 + detLines * k_detLineH + 6);
    KDRect detBox(k_marginX, y, cardW, detH);
    if (detBox.bottom() >= 0 && detBox.y() < h) {
      KDColor bg = Palette::BackgroundHard;
      fillRoundedRect(ctx, detBox, bg);
      drawRoundedBorder(ctx, detBox, Palette::GrayMiddle);
      ctx->fillRect(KDRect(detBox.x() + 1, detBox.y() + 3, 3, detBox.height() - 6), Palette::Blue);

      const char * p = m_result.detailsText;
      KDCoordinate ty = detBox.y() + 8;
      while (*p) {
        const char * nl = strchr(p, '\n');
        int len = nl ? static_cast<int>(nl - p) : static_cast<int>(strlen(p));
        if (len > 0 && ty + k_detLineH >= 0 && ty < h) {
          drawNfc(ctx, p, len, KDPoint(detBox.x() + 10, ty), KDFont::SmallFont, Palette::PrimaryText, bg);
        }
        ty += k_detLineH;
        if (!nl) break;
        p = nl + 1;
      }
    }
  }

  // Scrollbar
  KDCoordinate totH = totalContentHeight();
  if (totH > h && h > 16) {
    KDCoordinate trackH = h - 8;
    KDCoordinate thumbH = (h * trackH) / totH;
    if (thumbH < 14) thumbH = 14;
    KDCoordinate maxS = totH - h;
    KDCoordinate thumbY = 4 + (maxS > 0 ? ((m_scrollY * (trackH - thumbH)) / maxS) : 0);
    ctx->fillRect(KDRect(w - 4, thumbY, 2, thumbH), Palette::AccentText);
  }
}

InequationResultController::InequationResultController(Responder * parentResponder) :
  ViewController(parentResponder),
  m_view()
{
}

void InequationResultController::setResult(const SolveResult & result) {
  m_view.setResult(result);
}

const char * InequationResultController::title() {
  return I18n::translate(I18n::Message::InequationsResultTitle);
}

void InequationResultController::didBecomeFirstResponder() {
}

bool InequationResultController::handleEvent(Ion::Events::Event event) {
  if (event == Ion::Events::Up) {
    m_view.scrollBy(-36);
    return true;
  }
  if (event == Ion::Events::Down) {
    m_view.scrollBy(36);
    return true;
  }
  return false;
}

} // namespace Inequations
