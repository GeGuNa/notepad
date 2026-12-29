cmake_minimum_required(VERSION 3.16)
project(notepadd LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

if(NOT CMAKE_BUILD_TYPE)
  set(CMAKE_BUILD_TYPE Release)
endif()

find_library(RAYLIB_LIBRARY NAMES raylib PATHS /usr/local/lib /usr/lib /usr/lib/x86_64-linux-gnu)
find_path(RAYLIB_INCLUDE_DIR NAMES raylib.h PATHS /usr/local/include /usr/include)

if(NOT RAYLIB_LIBRARY OR NOT RAYLIB_INCLUDE_DIR)
  include(FetchContent)
  set(BUILD_EXAMPLES OFF CACHE BOOL "" FORCE)
  set(BUILD_GAMES OFF CACHE BOOL "" FORCE)
  FetchContent_Declare(
    raylib
    GIT_REPOSITORY https://github.com/raysan5/raylib.git
    GIT_TAG 5.5
    GIT_SHALLOW TRUE
  )
  FetchContent_MakeAvailable(raylib)
  set(RAYLIB_LIBRARY raylib)
  set(RAYLIB_INCLUDE_DIR ${raylib_SOURCE_DIR}/src)
endif()

set(IMGUI_DIR ${CMAKE_CURRENT_SOURCE_DIR}/third_party/imgui)
set(RLIMGUI_DIR ${CMAKE_CURRENT_SOURCE_DIR}/third_party/rlImGui)
set(TEXT_EDITOR_DIR ${CMAKE_CURRENT_SOURCE_DIR}/third_party/text_editor)

add_library(imgui_backend STATIC
  ${IMGUI_DIR}/imgui.cpp
  ${IMGUI_DIR}/imgui_draw.cpp
  ${IMGUI_DIR}/imgui_tables.cpp
  ${IMGUI_DIR}/imgui_widgets.cpp
)
target_include_directories(imgui_backend PUBLIC ${IMGUI_DIR})
target_compile_options(imgui_backend PRIVATE -w)

add_library(rlimgui_backend STATIC
  ${RLIMGUI_DIR}/rlImGui.cpp
)
target_include_directories(rlimgui_backend PUBLIC ${RLIMGUI_DIR} ${IMGUI_DIR} ${RAYLIB_INCLUDE_DIR})
target_compile_definitions(rlimgui_backend PRIVATE FONT_AWESOME_ICON_SIZE=15)
target_compile_options(rlimgui_backend PRIVATE -w)
target_link_libraries(rlimgui_backend PUBLIC imgui_backend)

add_library(text_editor STATIC
  ${TEXT_EDITOR_DIR}/TextEditor.cpp
)
target_include_directories(text_editor PUBLIC ${TEXT_EDITOR_DIR} ${IMGUI_DIR})
target_compile_options(text_editor PRIVATE -w)
target_link_libraries(text_editor PUBLIC imgui_backend)

add_executable(notepadd
  src/main.cpp
  src/app.cpp
  src/document.cpp
  src/languages.cpp
  src/theme.cpp
  src/paths.cpp
  src/file_dialog.cpp
)
target_include_directories(notepadd PRIVATE
  ${CMAKE_CURRENT_SOURCE_DIR}/src
  ${IMGUI_DIR}
  ${RLIMGUI_DIR}
  ${TEXT_EDITOR_DIR}
  ${RAYLIB_INCLUDE_DIR}
)
target_compile_options(notepadd PRIVATE -Wall -Wextra -Wno-unused-parameter)
target_link_libraries(notepadd PRIVATE
  rlimgui_backend
  text_editor
  imgui_backend
  ${RAYLIB_LIBRARY}
)

if(UNIX AND NOT APPLE)
  find_package(PkgConfig REQUIRED)
  pkg_check_modules(GLFW REQUIRED IMPORTED_TARGET glfw3)
  pkg_check_modules(X11 REQUIRED IMPORTED_TARGET x11)
  target_link_libraries(notepadd PRIVATE
    PkgConfig::GLFW
    PkgConfig::X11
    GL
    m
    pthread
    dl
    rt
  )
endif()
