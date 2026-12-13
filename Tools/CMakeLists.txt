# PC-only: render, the listening-test tool. See Docs/Testing.md.
add_executable(render render_main.cpp)
target_link_libraries(render PRIVATE host_support)
target_compile_options(render PRIVATE ${PROJECT_WARNINGS})
