#include "inequation_input_controller.h"
#include <apps/i18n.h>
#include <escher/app.h>
#include <escher/container.h>
#include <escher/palette.h>
#include <kandinsky/font.h>
#include <string.h>

namespace Inequations {

namespace {

struct ExampleSpec {
  const char * lhs;
  Operator op;
  const char * rhs;
  const char * label;
  const char * desc;
};

static constexpr ExampleSpec k_examples[] = {
  { "x^2-5x+6",     Operator::LessEqual,    "0",   "x^2 - 5x + 6 ≤ 0",     "Second degré (Δ > 0)" },
  { "2x-4",         Operator::Greater,      "0",   "2x - 4 > 0",           "1er degré (affine)" },
  { "-x^2+4",       Operator::GreaterEqual, "0",   "-x^2 + 4 ≥ 0",         "Second degré (a < 0)" },
  { "(x-1)/(x+2)",  Operator::Greater,      "0",   "(x-1)/(x+2) > 0",      "Quotient & valeur interdite" },
  { "x^3-4x",       Operator::LessEqual,    "0",   "x^3 - 4x ≤ 0",         "Degré 3 (3 racines)" },
  { "ln(x)",        Operator::GreaterEqual, "1",   "ln(x) ≥ 1",            "Logarithme & domaine" },
};

static void drawNfc(KDContext * ctx, const char * text, KDPoint p,
                    const KDFont * font, KDColor fg, KDColor bg) {
  char nfd[160];
  InequationSolver::nfcToNfd(text, static_cast<int>(strlen(text)), nfd, sizeof(nfd));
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

} // namespace

// ======================= InequationState =======================

InequationState::InequationState() {
  reset();
}

void InequationState::reset() {
  strlcpy(lhs, "x^2-5x+6", k_exprBufferSize);
  strlcpy(rhs, "0", k_exprBufferSize);
  op = Operator::LessEqual;
}

// ======================= ExampleCell & ExamplesController =======================

void ExampleCell::setContent(const char * expr, const char * desc) {
  m_expr = expr ? expr : "";
  m_desc = desc ? desc : "";
  markRectAsDirty(bounds());
}

void ExampleCell::setHighlighted(bool highlight) {
  HighlightCell::setHighlighted(highlight);
  markRectAsDirty(bounds());
}

void ExampleCell::drawRect(KDContext * ctx, KDRect rect) const {
  (void)rect;
  KDColor bg = isHighlighted() ? Palette::Select : Palette::BackgroundHard;
  ctx->fillRect(bounds(), bg);
  ctx->fillRect(KDRect(0, m_frame.height() - 1, m_frame.width(), 1), Palette::GrayMiddle);
  if (isHighlighted()) {
    ctx->fillRect(KDRect(0, 3, 3, m_frame.height() - 7), Palette::AccentText);
  }
  drawNfc(ctx, m_expr, KDPoint(10, 3), KDFont::SmallFont, Palette::PrimaryText, bg);
  drawNfc(ctx, m_desc, KDPoint(10, 19), KDFont::SmallFont, Palette::SecondaryText, bg);
}

ExamplesController::ExamplesController(InequationInputController * owner) :
  ViewController(owner),
  SimpleListViewDataSource(),
  SelectableTableViewDataSource(),
  m_owner(owner),
  m_selectableTableView(this, this, this)
{
  m_selectableTableView.setMargins(0);
  m_selectableTableView.setDecoratorType(ScrollView::Decorator::Type::None);
}

const char * ExamplesController::title() {
  return I18n::translate(I18n::Message::InequationsExamplesTitle);
}

void ExamplesController::didBecomeFirstResponder() {
  selectCellAtLocation(0, 0);
  m_selectableTableView.reloadData();
  Container::activeApp()->setFirstResponder(&m_selectableTableView);
}

void ExamplesController::willDisplayCellForIndex(HighlightCell * cell, int index) {
  if (index < 0 || index >= k_numExamples) return;
  static_cast<ExampleCell *>(cell)->setContent(k_examples[index].label, k_examples[index].desc);
}

bool ExamplesController::handleEvent(Ion::Events::Event event) {
  if (event == Ion::Events::OK || event == Ion::Events::EXE) {
    int idx = selectedRow();
    Container::activeApp()->dismissModalViewController();
    if (idx >= 0 && idx < k_numExamples) {
      m_owner->applyExample(k_examples[idx].lhs, k_examples[idx].op, k_examples[idx].rhs);
    }
    return true;
  }
  if (event == Ion::Events::Back || event == Ion::Events::Toolbox) {
    Container::activeApp()->dismissModalViewController();
    m_owner->focusRow(InequationInputView::k_rowLhs);
    return true;
  }
  return false;
}

// ======================= InequationInputView =======================

InequationInputView::InequationInputView(Responder * parentResponder, InequationState * state,
                                         InputEventHandlerDelegate * inputDelegate, TextFieldDelegate * textDelegate) :
  View(),
  m_state(state),
  m_lhsField(parentResponder, state->lhs, InequationState::k_exprBufferSize, InequationState::k_exprBufferSize,
             inputDelegate, textDelegate, KDFont::LargeFont, 0.0f, 0.5f,
             Palette::PrimaryText, Palette::BackgroundHard),
  m_rhsField(parentResponder, state->rhs, InequationState::k_exprBufferSize, InequationState::k_exprBufferSize,
             inputDelegate, textDelegate, KDFont::LargeFont, 0.0f, 0.5f,
             Palette::PrimaryText, Palette::BackgroundHard),
  m_focusedRow(k_rowLhs)
{
}

void InequationInputView::layoutSubviews(bool force) {
  KDCoordinate w = m_frame.width();
  if (w <= 30) return;
  m_lhsField.setFrame(KDRect(18, 26, w - 36, 22), force);
  m_rhsField.setFrame(KDRect(18, 114, w - 36, 22), force);
}

void InequationInputView::setFocusedRow(int row) {
  if (row < k_rowLhs) row = k_rowLhs;
  if (row > k_rowSolve) row = k_rowSolve;
  if (m_focusedRow != row) {
    m_focusedRow = row;
    markRectAsDirty(bounds());
  }
}

void InequationInputView::setOperator(Operator op) {
  if (m_state->op != op) {
    m_state->op = op;
    markRectAsDirty(KDRect(0, 56, m_frame.width(), 40));
  }
}

void InequationInputView::syncFromState() {
  m_lhsField.setText(m_state->lhs);
  m_rhsField.setText(m_state->rhs);
  markRectAsDirty(bounds());
}

void InequationInputView::drawRect(KDContext * ctx, KDRect rect) const {
  (void)rect;
  KDCoordinate w = m_frame.width();
  KDCoordinate h = m_frame.height();
  KDColor wall = Palette::BackgroundAppsSecondary;
  ctx->fillRect(bounds(), wall);

  // Row 0: Membre de gauche f(x)
  drawNfc(ctx, "Membre de gauche f(x)", KDPoint(12, 6), KDFont::SmallFont,
          m_focusedRow == k_rowLhs ? Palette::AccentText : Palette::SecondaryText, wall);
  KDRect lhsBox(10, 22, w - 20, 30);
  fillRoundedRect(ctx, lhsBox, Palette::BackgroundHard);
  drawRoundedBorder(ctx, lhsBox, m_focusedRow == k_rowLhs ? Palette::AccentText : Palette::GrayMiddle);
  if (m_focusedRow == k_rowLhs) {
    ctx->fillRect(KDRect(lhsBox.x() + 1, lhsBox.y() + 3, 3, lhsBox.height() - 6), Palette::AccentText);
  }

  // Row 1: Operator selector pills:  <   ≤   >   ≥
  static constexpr Operator k_ops[4] = {
    Operator::Less, Operator::LessEqual, Operator::Greater, Operator::GreaterEqual
  };
  KDCoordinate pillGap = 8;
  KDCoordinate totalPillW = w - 20;
  KDCoordinate pillW = (totalPillW - pillGap * 3) / 4;
  KDCoordinate pillY = 60;
  KDCoordinate pillH = 28;
  for (int i = 0; i < 4; i++) {
    KDRect pr(10 + i * (pillW + pillGap), pillY, pillW, pillH);
    bool isSelected = (m_state->op == k_ops[i]);
    bool rowFocus = (m_focusedRow == k_rowOp);
    KDColor pBg = isSelected ? (rowFocus ? Palette::AccentText : Palette::Select) : Palette::BackgroundHard;
    KDColor pFg = (isSelected && rowFocus) ? Palette::BackgroundHard : Palette::PrimaryText;
    KDColor pBrd = isSelected ? Palette::AccentText : Palette::GrayMiddle;
    fillRoundedRect(ctx, pr, pBg);
    drawRoundedBorder(ctx, pr, pBrd);
    const char * sym = InequationSolver::operatorSymbol(k_ops[i]);
    // Center single glyph (LargeFont is 10x18)
    ctx->drawString(sym, KDPoint(pr.x() + (pr.width() - 10) / 2, pr.y() + 5), KDFont::LargeFont, pFg, pBg);
  }

  // Row 2: Membre de droite g(x)
  drawNfc(ctx, "Membre de droite g(x)", KDPoint(12, 94), KDFont::SmallFont,
          m_focusedRow == k_rowRhs ? Palette::AccentText : Palette::SecondaryText, wall);
  KDRect rhsBox(10, 110, w - 20, 30);
  fillRoundedRect(ctx, rhsBox, Palette::BackgroundHard);
  drawRoundedBorder(ctx, rhsBox, m_focusedRow == k_rowRhs ? Palette::AccentText : Palette::GrayMiddle);
  if (m_focusedRow == k_rowRhs) {
    ctx->fillRect(KDRect(rhsBox.x() + 1, rhsBox.y() + 3, 3, rhsBox.height() - 6), Palette::AccentText);
  }

  // Row 3: Solve button
  KDRect btn(10, 149, w - 20, 30);
  bool btnFocus = (m_focusedRow == k_rowSolve);
  KDColor bBg = btnFocus ? Palette::AccentText : Palette::BackgroundHard;
  KDColor bFg = btnFocus ? Palette::BackgroundHard : Palette::AccentText;
  fillRoundedRect(ctx, btn, bBg);
  drawRoundedBorder(ctx, btn, Palette::AccentText);
  const char * btnLabel = I18n::translate(I18n::Message::InequationsSolveButton);
  int labelChars = 0;
  for (const char * p = btnLabel; *p; p++) {
    unsigned char b = static_cast<unsigned char>(*p);
    if (b == 0xCC && p[1]) { p++; continue; }
    if ((b & 0xC0) != 0x80) labelChars++;
  }
  KDCoordinate bx = btn.x() + (btn.width() - labelChars * 7) / 2;
  if (bx < btn.x() + 8) bx = btn.x() + 8;
  ctx->drawString(btnLabel, KDPoint(bx, btn.y() + 8), KDFont::SmallFont, bFg, bBg);

  // Subtle bottom hint bar
  if (h >= 195) {
    drawNfc(ctx, "Toolbox : exemples · EXE : résoudre", KDPoint(38, h - 18),
            KDFont::SmallFont, Palette::SecondaryText, wall);
  }
}

// ======================= InequationInputController =======================

InequationInputController::InequationInputController(StackViewController * stack, InequationState * state,
                                                     InputEventHandlerDelegate * inputDelegate) :
  ViewController(stack),
  m_stack(stack),
  m_state(state),
  m_view(this, state, inputDelegate, this),
  m_resultController(stack),
  m_examplesController(this),
  m_examplesStack(this, &m_examplesController)
{
}

const char * InequationInputController::title() {
  return I18n::translate(I18n::Message::InequationsInputTitle);
}

void InequationInputController::commitEditingFields() {
  TextField * lhs = m_view.lhsField();
  if (lhs->isEditing()) {
    strlcpy(m_state->lhs, lhs->draftTextBuffer(), InequationState::k_exprBufferSize);
    lhs->setEditing(false);
    lhs->setText(m_state->lhs);
  }
  TextField * rhs = m_view.rhsField();
  if (rhs->isEditing()) {
    strlcpy(m_state->rhs, rhs->draftTextBuffer(), InequationState::k_exprBufferSize);
    rhs->setEditing(false);
    rhs->setText(m_state->rhs);
  }
}

void InequationInputController::focusRow(int row) {
  commitEditingFields();
  m_view.setFocusedRow(row);
  if (row == InequationInputView::k_rowLhs) {
    TextField * tf = m_view.lhsField();
    Container::activeApp()->setFirstResponder(tf);
    tf->setEditing(true);
    tf->setText(m_state->lhs);
    tf->setCursorLocation(tf->draftTextBuffer() + strlen(tf->draftTextBuffer()));
  } else if (row == InequationInputView::k_rowRhs) {
    TextField * tf = m_view.rhsField();
    Container::activeApp()->setFirstResponder(tf);
    tf->setEditing(true);
    tf->setText(m_state->rhs);
    tf->setCursorLocation(tf->draftTextBuffer() + strlen(tf->draftTextBuffer()));
  } else {
    Container::activeApp()->setFirstResponder(this);
  }
}

void InequationInputController::didBecomeFirstResponder() {
  m_view.syncFromState();
  focusRow(m_view.focusedRow());
}

void InequationInputController::openExamples() {
  commitEditingFields();
  Container::activeApp()->displayModalViewController(&m_examplesStack, 0.5f, 0.5f, 16, 18, 16, 18);
}

void InequationInputController::applyExample(const char * lhs, Operator op, const char * rhs) {
  strlcpy(m_state->lhs, lhs, InequationState::k_exprBufferSize);
  strlcpy(m_state->rhs, rhs, InequationState::k_exprBufferSize);
  m_state->op = op;
  m_view.syncFromState();
  solveAndDisplay();
}

void InequationInputController::solveAndDisplay() {
  commitEditingFields();
  SolveResult res;
  InequationSolver::solve(m_state->lhs, m_state->rhs, m_state->op,
                          Container::activeApp()->localContext(), &res);
  m_resultController.setResult(res);
  m_stack->push(&m_resultController);
}

bool InequationInputController::handleEvent(Ion::Events::Event event) {
  int row = m_view.focusedRow();
  if (event == Ion::Events::Toolbox) {
    openExamples();
    return true;
  }
  if (event == Ion::Events::EXE) {
    solveAndDisplay();
    return true;
  }
  if (event == Ion::Events::Up) {
    if (row > InequationInputView::k_rowLhs) {
      focusRow(row - 1);
      return true;
    }
    return false;
  }
  if (event == Ion::Events::Down) {
    if (row < InequationInputView::k_rowSolve) {
      focusRow(row + 1);
      return true;
    }
    return false;
  }
  if (row == InequationInputView::k_rowOp) {
    int opIdx = static_cast<int>(m_view.selectedOperator());
    if (event == Ion::Events::Left) {
      opIdx = (opIdx + 3) % 4;
      m_view.setOperator(static_cast<Operator>(opIdx));
      return true;
    }
    if (event == Ion::Events::Right) {
      opIdx = (opIdx + 1) % 4;
      m_view.setOperator(static_cast<Operator>(opIdx));
      return true;
    }
    if (event == Ion::Events::OK) {
      focusRow(InequationInputView::k_rowRhs);
      return true;
    }
  }
  if (row == InequationInputView::k_rowSolve && event == Ion::Events::OK) {
    solveAndDisplay();
    return true;
  }
  return false;
}

bool InequationInputController::textFieldShouldFinishEditing(TextField * textField, Ion::Events::Event event) {
  (void)textField;
  return event == Ion::Events::OK || event == Ion::Events::EXE;
}

bool InequationInputController::textFieldDidReceiveEvent(TextField * textField, Ion::Events::Event event) {
  if (event == Ion::Events::Toolbox) {
    openExamples();
    return true;
  }
  if (event == Ion::Events::Up) {
    if (textField == m_view.rhsField()) {
      focusRow(InequationInputView::k_rowOp);
      return true;
    }
    return true;
  }
  if (event == Ion::Events::Down) {
    if (textField == m_view.lhsField()) {
      focusRow(InequationInputView::k_rowOp);
      return true;
    }
    if (textField == m_view.rhsField()) {
      focusRow(InequationInputView::k_rowSolve);
      return true;
    }
  }
  return false;
}

bool InequationInputController::textFieldDidFinishEditing(TextField * textField, const char * text, Ion::Events::Event event) {
  if (textField == m_view.lhsField()) {
    strlcpy(m_state->lhs, text ? text : "", InequationState::k_exprBufferSize);
    if (event == Ion::Events::EXE) {
      solveAndDisplay();
    } else {
      focusRow(InequationInputView::k_rowOp);
    }
    return true;
  }
  if (textField == m_view.rhsField()) {
    strlcpy(m_state->rhs, text ? text : "", InequationState::k_exprBufferSize);
    solveAndDisplay();
    return true;
  }
  return false;
}

bool InequationInputController::textFieldDidAbortEditing(TextField * textField) {
  if (textField == m_view.lhsField()) {
    textField->setText(m_state->lhs);
    focusRow(InequationInputView::k_rowLhs);
  } else if (textField == m_view.rhsField()) {
    textField->setText(m_state->rhs);
    focusRow(InequationInputView::k_rowRhs);
  }
  return true;
}

} // namespace Inequations
