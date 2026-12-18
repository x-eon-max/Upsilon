#include "app.h"
#include "inequations_icon.h"
#include "../apps_container.h"
#include <apps/i18n.h>
#include <new>

namespace Inequations {

I18n::Message App::Descriptor::name() {
  return I18n::Message::InequationsApp;
}

I18n::Message App::Descriptor::upperName() {
  return I18n::Message::InequationsAppCapital;
}

App::Descriptor::ExaminationLevel App::Descriptor::examinationLevel() {
  return App::Descriptor::ExaminationLevel::Strict;
}

const Image * App::Descriptor::icon() {
  return ImageStore::InequationsIcon;
}

App::Snapshot::Snapshot() :
  ::SharedApp::Snapshot(),
  m_state()
{
}

App * App::Snapshot::unpack(Container * container) {
  return new (container->currentAppBuffer()) App(this);
}

void App::Snapshot::reset() {
  m_state.reset();
}

App::Descriptor * App::Snapshot::descriptor() {
  static Descriptor descriptor;
  return &descriptor;
}

App::App(Snapshot * snapshot) :
  Shared::TextFieldDelegateApp(snapshot, &m_stackViewController),
  m_poincarePool(),
  m_inputController(&m_stackViewController, snapshot->state(), this),
  m_stackViewController(&m_modalViewController, &m_inputController)
{
}

} // namespace Inequations
