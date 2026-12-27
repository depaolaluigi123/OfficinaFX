ofx_add_plugin(
  NAME RigChain
  PRODUCT_NAME "Officina Rig Chain"
  PLUGIN_CODE Orig
  DESCRIPTION "Pedals, amp and cabinet chain"
  VST3_CATEGORIES Fx
  LINK ofx_rig)

# These tests measure the CPU load: with others running at the same time the figure means nothing.
foreach(_test RigChain_44100 RigChain_96000)
  if(TEST ${_test})
    set_tests_properties(${_test} PROPERTIES RUN_SERIAL ON)
  endif()
endforeach()
