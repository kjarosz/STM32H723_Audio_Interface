# PC-only: unit tests and golden-file tests for Dsp/. See Docs/Testing.md.

add_executable(dsp_tests
  test_main.cpp
  audio_engine_test.cpp
  flanger_test.cpp
  golden_test.cpp
)
target_include_directories(dsp_tests PRIVATE . third_party)
target_link_libraries(dsp_tests PRIVATE host_support)
target_compile_options(dsp_tests PRIVATE ${PROJECT_WARNINGS})
target_compile_definitions(dsp_tests PRIVATE
  GOLDEN_DIR="${CMAKE_CURRENT_SOURCE_DIR}/golden"
  # Where a failing golden test writes what it got instead, for listening.
  ACTUAL_DIR="${CMAKE_CURRENT_BINARY_DIR}/golden_actual"
)

# One ctest entry per doctest test case, so ctest shows which ones failed.
include(${CMAKE_CURRENT_SOURCE_DIR}/third_party/doctest.cmake)
doctest_discover_tests(dsp_tests)

# Re-record Tests/golden/*.wav from the current code. Listen before committing them.
add_custom_target(update-golden
  COMMAND ${CMAKE_COMMAND} -E env UPDATE_GOLDEN=1 $<TARGET_FILE:dsp_tests> --test-case=golden*
  DEPENDS dsp_tests
  USES_TERMINAL
)

# Build everything and run every test: cmake --build --preset host --target check
add_custom_target(check
  COMMAND ${CMAKE_CTEST_COMMAND} --test-dir ${CMAKE_BINARY_DIR} --output-on-failure
  DEPENDS dsp_tests render
  USES_TERMINAL
)
