find_package(OpenGL REQUIRED)
set(GLFW_BUILD_EXAMPLES OFF CACHE BOOL "" FORCE)
set(GLFW_BUILD_TESTS OFF CACHE BOOL "" FORCE)
set(GLFW_BUILD_DOCS OFF CACHE BOOL "" FORCE)
set(GLFW_INSTALL OFF CACHE BOOL "" FORCE)
set(GLFW_BUILD_WAYLAND OFF CACHE BOOL "" FORCE)
add_subdirectory(glfw)
add_library(fw_dependencies STATIC
    glad/src/gl.c audio.c
    imgui/imgui.cpp imgui/imgui_draw.cpp imgui/imgui_tables.cpp imgui/imgui_widgets.cpp
    imgui/backends/imgui_impl_glfw.cpp imgui/backends/imgui_impl_opengl3.cpp)
target_compile_definitions(fw_dependencies PUBLIC GLFW_INCLUDE_NONE)
target_include_directories(fw_dependencies PUBLIC glad/include imgui imgui/backends miniaudio)
target_link_libraries(fw_dependencies PUBLIC glfw OpenGL::GL ${CMAKE_DL_LIBS})
if(UNIX)
    find_package(Threads REQUIRED)
    target_link_libraries(fw_dependencies PUBLIC Threads::Threads m)
endif()
