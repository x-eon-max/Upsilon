apps += Inequations::App
app_headers += apps/inequations/app.h

apps_src += $(addprefix apps/inequations/,\
  app.cpp \
  inequation_input_controller.cpp \
  inequation_result_controller.cpp \
  inequation_solver.cpp \
)

i18n_files += $(call i18n_without_universal_for,inequations/base)

$(eval $(call depends_on_image,apps/inequations/app.cpp,apps/inequations/inequations_icon.png))
