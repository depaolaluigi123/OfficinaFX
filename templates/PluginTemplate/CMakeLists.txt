# Minimal plugin definition. Everything else (JUCE, ofx libs, test registration at 44.1/96 kHz) is automatic.
# The PLUGIN_CODE must be unique among all plugins (4 characters, first one uppercase, rest not all uppercase).
ofx_add_plugin(
  NAME PluginTemplate
  PRODUCT_NAME "Officina Template"
  PLUGIN_CODE Otpl
  DESCRIPTION "Template effect: gain with optional soft saturation"
  VST3_CATEGORIES Fx)