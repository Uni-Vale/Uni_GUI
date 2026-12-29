cmake_minimum_required(VERSION 3.21)
project(uniwindow VERSION 0.5.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
set(CMAKE_AUTOMOC ON)
set(CMAKE_AUTORCC ON)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

option(UNI_BUILD_WINDOW "Build the window and widgets library (needs Qt Quick)" ON)
option(UNI_BUILD_EXAMPLES "Build the examples" ${PROJECT_IS_TOP_LEVEL})
option(UNI_BUILD_TESTS "Build the tests" OFF)
# QML общий с Python-версией обёртки.
set(UNIWINDOW_QML_DIR "${CMAKE_CURRENT_SOURCE_DIR}/../uniwindow/qml" CACHE PATH "Directory with UniKit/")

if(MSVC)
  add_compile_options(/utf-8 /permissive- /EHsc /W3 /Zc:__cplusplus /MP)
  add_compile_definitions(NOMINMAX WIN32_LEAN_AND_MEAN UNICODE _UNICODE)
else()
  add_compile_options(-Wall -Wextra -Wno-unused-parameter -Wno-missing-field-initializers)
endif()

find_package(Qt6 6.5 REQUIRED COMPONENTS Core Gui Widgets Network)

# ---- трей: без QML и Qt Quick ----------------------------------------------
add_library(uniwindow_tray STATIC
  include/uniwindow/common.h include/uniwindow/glyphs.h include/uniwindow/instance.h
  include/uniwindow/settings.h include/uniwindow/tray.h
  src/tray/common.cpp src/tray/glyphs.cpp src/tray/instance.cpp src/tray/menu.cpp
  src/tray/settings.cpp src/tray/tray.cpp)
add_library(uniwindow::tray ALIAS uniwindow_tray)
target_include_directories(uniwindow_tray PUBLIC include)
target_link_libraries(uniwindow_tray PUBLIC Qt6::Core Qt6::Gui Qt6::Widgets Qt6::Network)
if(WIN32)
  target_link_libraries(uniwindow_tray PRIVATE shell32 user32)
endif()

# ---- окно и виджеты ----------------------------------------------------------
if(UNI_BUILD_WINDOW)
  find_package(Qt6 REQUIRED COMPONENTS Qml Quick QuickControls2)
  set(QT_NO_PRIVATE_MODULE_WARNING ON)
  find_package(Qt6 QUIET OPTIONAL_COMPONENTS GuiPrivate)     # только для имени GPU в diagnostics()

  if(NOT EXISTS "${UNIWINDOW_QML_DIR}/UniKit/UniShell.qml")
    message(FATAL_ERROR "UniKit QML not found in UNIWINDOW_QML_DIR=${UNIWINDOW_QML_DIR}")
  endif()
  set(_platform_src src/window/effects_linux.cpp)
  if(WIN32)
    set(_platform_src src/window/effects_win.cpp)
  endif()
  add_library(uniwindow STATIC
    include/uniwindow/app.h include/uniwindow/features.h include/uniwindow/files.h include/uniwindow/ui.h
    src/window/app.cpp src/window/bridge.cpp src/window/bridge.h src/window/effects.cpp
    src/window/features.cpp src/window/files.cpp src/window/graphics.cpp src/window/ui.cpp ${_platform_src})
  add_library(uniwindow::window ALIAS uniwindow)

  file(GLOB_RECURSE _qml CONFIGURE_DEPENDS "${UNIWINDOW_QML_DIR}/UniKit/*")
  qt_add_resources(uniwindow "uniwindow_qml" PREFIX "/uniwindow" BASE "${UNIWINDOW_QML_DIR}" FILES ${_qml})

  target_link_libraries(uniwindow PUBLIC uniwindow_tray Qt6::Qml Qt6::Quick Qt6::QuickControls2)
  if(TARGET Qt6::GuiPrivate AND Qt6_VERSION VERSION_GREATER_EQUAL 6.6)
    target_link_libraries(uniwindow PRIVATE Qt6::GuiPrivate)
    target_compile_definitions(uniwindow PRIVATE UNIWINDOW_HAS_RHI)
  endif()
  if(WIN32)
    target_link_libraries(uniwindow PRIVATE user32 shell32 gdi32)
  else()
    target_link_libraries(uniwindow PRIVATE ${CMAKE_DL_LIBS})
  endif()
endif()

if(UNI_BUILD_EXAMPLES)
  add_subdirectory(examples)
endif()
if(UNI_BUILD_TESTS)
  enable_testing()
  add_subdirectory(tests)
endif()
