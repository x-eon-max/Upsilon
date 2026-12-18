#ifndef INEQUATIONS_APP_H
#define INEQUATIONS_APP_H

#include "inequation_input_controller.h"
#include "../shared/poincare_local_pool.h"
#include "../shared/shared_app.h"
#include "../shared/text_field_delegate_app.h"
#include <escher/stack_view_controller.h>

namespace Inequations {

class App : public Shared::TextFieldDelegateApp {
public:
  class Descriptor : public ::App::Descriptor {
  public:
    I18n::Message name() override;
    I18n::Message upperName() override;
    App::Descriptor::ExaminationLevel examinationLevel() override;
    const Image * icon() override;
  };

  class Snapshot : public ::SharedApp::Snapshot {
  public:
    Snapshot();
    App * unpack(Container * container) override;
    void reset() override;
    Descriptor * descriptor() override;
    InequationState * state() { return &m_state; }
  private:
    InequationState m_state;
  };

  TELEMETRY_ID("Inequations");

private:
  App(Snapshot * snapshot);

  // PoincareLocalPool MUST be constructed first so TreePool is registered.
  Shared::PoincareLocalPool m_poincarePool;
  InequationInputController m_inputController;
  StackViewController m_stackViewController;
};

} // namespace Inequations

#endif
