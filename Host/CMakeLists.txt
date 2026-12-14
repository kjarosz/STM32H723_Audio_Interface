# PC-only helpers shared by the tests and the render tool: WAV files, test signals, and
# running audio through AudioEngine the way the firmware does.
add_library(host_support STATIC
  render.cpp
  signals.cpp
  wav.cpp
)
target_include_directories(host_support PUBLIC .)
target_link_libraries(host_support PUBLIC dsp)
target_compile_options(host_support PRIVATE ${PROJECT_WARNINGS})
