# STM32CubeIDE bundles the compiler, programmer and GDB server as Eclipse plugins:
#   C:/ST/STM32CubeIDE_<ver>/STM32CubeIDE/plugins/<plugin>_<version>/tools/bin
# The version numbers change with every IDE update, so search instead of hard-coding them.
# These are only fallbacks: a tool on PATH (or an explicit *_DIR variable) wins.

include_guard(GLOBAL)

set(STM32CUBEIDE_ROOT_GLOB "C:/ST/STM32CubeIDE_*/STM32CubeIDE" CACHE STRING
    "Glob matching STM32CubeIDE install folders, searched for bundled tools")

# cubeide_tool_dir(<out_var> <plugin name glob>)
# Sets <out_var> to the newest matching plugin's tools/bin folder, or leaves it unchanged.
function(cubeide_tool_dir out_var plugin_glob)
  file(GLOB _dirs LIST_DIRECTORIES true "${STM32CUBEIDE_ROOT_GLOB}/plugins/${plugin_glob}/tools/bin")
  if(_dirs)
    list(SORT _dirs COMPARE NATURAL ORDER DESCENDING)
    list(GET _dirs 0 _newest)
    set(${out_var} "${_newest}" PARENT_SCOPE)
  endif()
endfunction()
