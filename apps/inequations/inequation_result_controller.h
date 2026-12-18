#ifndef INEQUATIONS_RESULT_CONTROLLER_H
#define INEQUATIONS_RESULT_CONTROLLER_H

#include "inequation_solver.h"
#include <escher/view.h>
#include <escher/view_controller.h>

namespace Inequations {

class InequationResultView : public View {
public:
  InequationResultView();
  void setResult(const SolveResult & result);
  bool scrollBy(KDCoordinate deltaY);
  void drawRect(KDContext * ctx, KDRect rect) const override;

private:
  KDCoordinate totalContentHeight() const;
  void drawNumberLine(KDContext * ctx, KDRect box) const;
  void drawSignTable(KDContext * ctx, KDRect box) const;

  SolveResult m_result;
  KDCoordinate m_scrollY;
};

class InequationResultController : public ViewController {
public:
  InequationResultController(Responder * parentResponder);
  void setResult(const SolveResult & result);
  View * view() override { return &m_view; }
  const char * title() override;
  bool handleEvent(Ion::Events::Event event) override;
  void didBecomeFirstResponder() override;

private:
  InequationResultView m_view;
};

} // namespace Inequations

#endif
