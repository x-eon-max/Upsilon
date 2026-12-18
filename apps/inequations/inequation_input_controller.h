#ifndef INEQUATIONS_INPUT_CONTROLLER_H
#define INEQUATIONS_INPUT_CONTROLLER_H

#include "inequation_result_controller.h"
#include "inequation_solver.h"
#include <escher/highlight_cell.h>
#include <escher/selectable_table_view.h>
#include <escher/selectable_table_view_data_source.h>
#include <escher/simple_list_view_data_source.h>
#include <escher/stack_view_controller.h>
#include <escher/text_field.h>
#include <escher/text_field_delegate.h>
#include <escher/view.h>
#include <escher/view_controller.h>

namespace Inequations {

struct InequationState {
  static constexpr int k_exprBufferSize = 100;
  char lhs[k_exprBufferSize];
  char rhs[k_exprBufferSize];
  Operator op;

  InequationState();
  void reset();
};

class InequationInputController;

class ExampleCell : public HighlightCell {
public:
  ExampleCell() : HighlightCell(), m_expr(""), m_desc("") {}
  void setContent(const char * expr, const char * desc);
  void drawRect(KDContext * ctx, KDRect rect) const override;
  void setHighlighted(bool highlight) override;
private:
  const char * m_expr;
  const char * m_desc;
};

class ExamplesController : public ViewController, public SimpleListViewDataSource, public SelectableTableViewDataSource {
public:
  ExamplesController(InequationInputController * owner);
  View * view() override { return &m_selectableTableView; }
  const char * title() override;
  bool handleEvent(Ion::Events::Event event) override;
  int numberOfRows() const override { return k_numExamples; }
  KDCoordinate cellHeight() override { return 38; }
  HighlightCell * reusableCell(int index) override { return &m_cells[index]; }
  int reusableCellCount() const override { return k_numExamples; }
  void willDisplayCellForIndex(HighlightCell * cell, int index) override;
  void didBecomeFirstResponder() override;

private:
  static constexpr int k_numExamples = 6;
  InequationInputController * m_owner;
  SelectableTableView m_selectableTableView;
  ExampleCell m_cells[k_numExamples];
};

class InequationInputView : public View {
public:
  InequationInputView(Responder * parentResponder, InequationState * state,
                      InputEventHandlerDelegate * inputDelegate, TextFieldDelegate * textDelegate);

  TextField * lhsField() { return &m_lhsField; }
  TextField * rhsField() { return &m_rhsField; }

  int focusedRow() const { return m_focusedRow; }
  void setFocusedRow(int row);
  Operator selectedOperator() const { return m_state->op; }
  void setOperator(Operator op);

  void syncFromState();
  void drawRect(KDContext * ctx, KDRect rect) const override;

  static constexpr int k_rowLhs = 0;
  static constexpr int k_rowOp = 1;
  static constexpr int k_rowRhs = 2;
  static constexpr int k_rowSolve = 3;

private:
  int numberOfSubviews() const override { return 2; }
  View * subviewAtIndex(int index) override { return index == 0 ? &m_lhsField : &m_rhsField; }
  void layoutSubviews(bool force = false) override;

  InequationState * m_state;
  TextField m_lhsField;
  TextField m_rhsField;
  int m_focusedRow;
};

class InequationInputController : public ViewController, public TextFieldDelegate {
public:
  InequationInputController(StackViewController * stack, InequationState * state,
                            InputEventHandlerDelegate * inputDelegate);

  View * view() override { return &m_view; }
  const char * title() override;
  void didBecomeFirstResponder() override;
  bool handleEvent(Ion::Events::Event event) override;

  /* TextFieldDelegate */
  bool textFieldShouldFinishEditing(TextField * textField, Ion::Events::Event event) override;
  bool textFieldDidReceiveEvent(TextField * textField, Ion::Events::Event event) override;
  bool textFieldDidFinishEditing(TextField * textField, const char * text, Ion::Events::Event event) override;
  bool textFieldDidAbortEditing(TextField * textField) override;

  void applyExample(const char * lhs, Operator op, const char * rhs);
  void focusRow(int row);
  void solveAndDisplay();

private:
  void commitEditingFields();
  void openExamples();

  StackViewController * m_stack;
  InequationState * m_state;
  InequationInputView m_view;
  InequationResultController m_resultController;
  ExamplesController m_examplesController;
  StackViewController m_examplesStack;
};

} // namespace Inequations

#endif
