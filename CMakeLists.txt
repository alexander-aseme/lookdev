cmake_minimum_required(VERSION 3.20)
project(lookdev LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

if(NOT CMAKE_BUILD_TYPE AND NOT CMAKE_CONFIGURATION_TYPES)
  set(CMAKE_BUILD_TYPE Release CACHE STRING "" FORCE)
endif()

# Windows: static C/C++ runtime so the exe runs on a PC without the VC++ redistributable.
if(MSVC)
  set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")
  set(USE_MSVC_RUNTIME_LIBRARY_DLL OFF CACHE BOOL "" FORCE)  # GLFW's own switch
elseif(MINGW)
  add_link_options(-static)
endif()

include(FetchContent)

# ---------------------------------------------------------------------------
# Header-only / source-only dependencies. SOURCE_SUBDIR points at a folder
# that doesn't exist, so only the sources are downloaded and none of their own
# CMake targets are built.
# ---------------------------------------------------------------------------
FetchContent_Declare(glm
  GIT_REPOSITORY https://github.com/g-truc/glm.git
  GIT_TAG        1.0.1
  GIT_SHALLOW    TRUE
  SOURCE_SUBDIR  none)
FetchContent_Declare(cgltf
  GIT_REPOSITORY https://github.com/jkuhlmann/cgltf.git
  GIT_TAG        v1.14
  GIT_SHALLOW    TRUE
  SOURCE_SUBDIR  none)
FetchContent_Declare(stb
  GIT_REPOSITORY https://github.com/nothings/stb.git
  GIT_TAG        master
  GIT_SHALLOW    TRUE
  SOURCE_SUBDIR  none)
FetchContent_Declare(imgui
  GIT_REPOSITORY https://github.com/ocornut/imgui.git
  GIT_TAG        v1.91.9b
  GIT_SHALLOW    TRUE
  SOURCE_SUBDIR  none)
FetchContent_Declare(imguizmo
  GIT_REPOSITORY https://github.com/CedricGuillemet/ImGuizmo.git
  GIT_TAG        master
  GIT_SHALLOW    TRUE
  SOURCE_SUBDIR  none)
FetchContent_Declare(json
  URL https://github.com/nlohmann/json/releases/download/v3.11.3/json.tar.xz
  DOWNLOAD_EXTRACT_TIMESTAMP TRUE
  SOURCE_SUBDIR  none)
FetchContent_MakeAvailable(glm cgltf stb imgui imguizmo json)

# Dear ImGui with the GLFW + OpenGL 3 backends.
add_library(imgui STATIC
  ${imgui_SOURCE_DIR}/imgui.cpp
  ${imgui_SOURCE_DIR}/imgui_draw.cpp
  ${imgui_SOURCE_DIR}/imgui_tables.cpp
  ${imgui_SOURCE_DIR}/imgui_widgets.cpp
  ${imgui_SOURCE_DIR}/imgui_demo.cpp
  ${imgui_SOURCE_DIR}/backends/imgui_impl_glfw.cpp
  ${imgui_SOURCE_DIR}/backends/imgui_impl_opengl3.cpp
  ${imguizmo_SOURCE_DIR}/src/ImGuizmo.cpp)
target_include_directories(imgui PUBLIC ${imgui_SOURCE_DIR} ${imgui_SOURCE_DIR}/backends ${imguizmo_SOURCE_DIR}/src)

# Warnings for our own code only.
function(lookdev_warnings target)
  if(MSVC)
    target_compile_options(${target} PRIVATE /W4 /utf-8)
    target_compile_definitions(${target} PRIVATE _CRT_SECURE_NO_WARNINGS)
  else()
    target_compile_options(${target} PRIVATE -Wall -Wextra)
  endif()
endfunction()

# ---------------------------------------------------------------------------
# Style data: presets, JSON files, undo. No OpenGL, so it is unit tested.
# ---------------------------------------------------------------------------
add_library(style STATIC
  src/style/presets.cpp
  src/style/style_io.cpp)
target_include_directories(style PUBLIC src ${glm_SOURCE_DIR} PRIVATE ${json_SOURCE_DIR}/include)
lookdev_warnings(style)

# ---------------------------------------------------------------------------
# The viewer.
# ---------------------------------------------------------------------------
add_executable(lookdev
  src/main.cpp
  src/render/shader.cpp
  src/render/framebuffer.cpp
  src/render/renderer.cpp
  src/ui/panel.cpp
  src/scene/mesh.cpp
  src/scene/gltf_loader.cpp
  src/scene/third_party_impl.cpp
)
target_include_directories(lookdev PRIVATE
  src ${glm_SOURCE_DIR} ${cgltf_SOURCE_DIR} ${stb_SOURCE_DIR})
target_link_libraries(lookdev PRIVATE imgui style)
target_compile_definitions(lookdev PRIVATE GLM_ENABLE_EXPERIMENTAL)
lookdev_warnings(lookdev)

if(EMSCRIPTEN)
  # Emscripten ships its own GLFW on top of the browser canvas.
  set_target_properties(lookdev PROPERTIES SUFFIX ".html")
  target_compile_options(imgui PRIVATE -sUSE_GLFW=3)
  target_compile_options(lookdev PRIVATE -sUSE_GLFW=3)
  target_link_options(lookdev PRIVATE
    -sUSE_GLFW=3
    -sMIN_WEBGL_VERSION=2
    -sMAX_WEBGL_VERSION=2
    -sALLOW_MEMORY_GROWTH=1
    "SHELL:--shell-file ${CMAKE_SOURCE_DIR}/web/shell.html"
    "SHELL:--preload-file ${CMAKE_SOURCE_DIR}/assets@/assets"
    "SHELL:--preload-file ${CMAKE_SOURCE_DIR}/presets@/presets")
  set_property(TARGET lookdev APPEND PROPERTY LINK_DEPENDS ${CMAKE_SOURCE_DIR}/web/shell.html)
else()
  set(GLFW_BUILD_DOCS     OFF CACHE BOOL "" FORCE)
  set(GLFW_BUILD_TESTS    OFF CACHE BOOL "" FORCE)
  set(GLFW_BUILD_EXAMPLES OFF CACHE BOOL "" FORCE)
  set(GLFW_INSTALL        OFF CACHE BOOL "" FORCE)
  FetchContent_Declare(glfw
    GIT_REPOSITORY https://github.com/glfw/glfw.git
    GIT_TAG        3.4
    GIT_SHALLOW    TRUE)
  FetchContent_MakeAvailable(glfw)
  target_link_libraries(imgui PUBLIC glfw)
  target_link_libraries(lookdev PRIVATE glfw)

  # glad: generated GL 3.3 core loader, committed in external/ (copied from the chess project).
  add_library(glad STATIC external/glad/src/gl.c)
  target_include_directories(glad PUBLIC external/glad/include)
  target_link_libraries(lookdev PRIVATE glad)

  # Copy assets next to the executable so it runs from the build folder.
  add_custom_command(TARGET lookdev POST_BUILD
    COMMAND ${CMAKE_COMMAND} -E copy_directory
            ${CMAKE_SOURCE_DIR}/assets $<TARGET_FILE_DIR:lookdev>/assets)
endif()

# ---------------------------------------------------------------------------
# Tests (native only).
# ---------------------------------------------------------------------------
if(NOT EMSCRIPTEN)
  enable_testing()
  add_executable(style_tests tests/style_tests.cpp)
  target_link_libraries(style_tests PRIVATE style)
  lookdev_warnings(style_tests)
  add_test(NAME style_tests COMMAND style_tests)
endif()
