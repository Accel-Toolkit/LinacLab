cmake_minimum_required(VERSION 3.21)
project(LinacLab VERSION 0.8.0 LANGUAGES CXX)
set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_AUTOMOC ON)
find_package(Qt6 6.5 REQUIRED COMPONENTS Widgets Core Svg Concurrent PrintSupport)
if(MSVC)
  add_compile_options(/utf-8 /permissive-)
endif()
file(GLOB sources CONFIGURE_DEPENDS engine/*.cpp)
add_library(linacengine STATIC ${sources} engine/engine.h)
target_include_directories(linacengine PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/engine)
target_link_libraries(linacengine PUBLIC Qt6::Core)
if(NOT MSVC)
  target_compile_options(linacengine PRIVATE -ffp-contract=off)
endif()
file(GLOB views CONFIGURE_DEPENDS ui/*.cpp ui/*.h)
qt_add_executable(LinacLab MACOSX_BUNDLE WIN32 main.cpp ${views})
target_compile_definitions(LinacLab PRIVATE LINACLAB_VERSION="${PROJECT_VERSION}")
target_include_directories(LinacLab PRIVATE ui)
target_link_libraries(LinacLab PRIVATE linacengine Qt6::Widgets Qt6::Svg Qt6::Concurrent Qt6::PrintSupport)
# Only explicitly reviewed models are embedded. Local imports stay in user projects.
qt_add_resources(LinacLab templates PREFIX "/" BASE resources FILES
  resources/examples/balance.json resources/examples/balanced-power.json
  resources/examples/bucket.json resources/examples/compare.json
  resources/examples/counts-beta-grid.json resources/examples/eight-axes.json
  resources/examples/families.json resources/examples/hminus.json
  resources/examples/ion.json resources/examples/loaded-q-grid.json
  resources/examples/mixed.json resources/examples/native-changes.json
  resources/examples/programmed.json resources/examples/proton.json
  resources/examples/scan-spec.json resources/examples/strict-grid.json
  resources/examples/transitions.json resources/examples/trim-design.json
  resources/examples/tubes.json)
qt_add_resources(LinacLab license PREFIX "/" FILES LICENSE)
if(APPLE)
  set_source_files_properties(LICENSE PROPERTIES MACOSX_PACKAGE_LOCATION Resources)
  target_sources(LinacLab PRIVATE LICENSE)
endif()
qt_add_resources(LinacLab orion PREFIX "/examples" BASE "examples/Orion" FILES
  "examples/Orion/Orion.json" "examples/Orion/Orion optimized.json" "examples/Orion/Orion alternate.json"
  "examples/Orion/Orion patterns.json" "examples/Orion/Orion counts.json")
set_target_properties(LinacLab PROPERTIES MACOSX_BUNDLE_GUI_IDENTIFIER org.linaclab.workbench
  MACOSX_BUNDLE_BUNDLE_VERSION ${PROJECT_VERSION} MACOSX_BUNDLE_SHORT_VERSION_STRING ${PROJECT_VERSION})
if(APPLE AND EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/resources/LinacLab.icns")
  set_source_files_properties(resources/LinacLab.icns PROPERTIES MACOSX_PACKAGE_LOCATION Resources)
  target_sources(LinacLab PRIVATE resources/LinacLab.icns)
  set_target_properties(LinacLab PROPERTIES MACOSX_BUNDLE_ICON_FILE LinacLab.icns)
endif()
enable_testing()
add_test(NAME desktop_smoke COMMAND LinacLab --smoke)
set_tests_properties(desktop_smoke PROPERTIES ENVIRONMENT "QT_QPA_PLATFORM=offscreen")
add_executable(optics_test tests/optics.cpp)
target_link_libraries(optics_test PRIVATE linacengine)
add_test(NAME optics_and_optimization COMMAND optics_test "${CMAKE_CURRENT_SOURCE_DIR}/resources/examples")
add_executable(io_test tests/io.cpp)
target_link_libraries(io_test PRIVATE linacengine)
add_test(NAME import_export COMMAND io_test "${CMAKE_CURRENT_SOURCE_DIR}/resources/examples")
if(WIN32)
  target_sources(LinacLab PRIVATE resources/linaclab.rc)
  target_include_directories(LinacLab PRIVATE resources)
endif()
add_executable(synthesis_test tests/synthesis.cpp)
target_link_libraries(synthesis_test PRIVATE linacengine)
add_test(NAME rf_and_synthesis COMMAND synthesis_test "${CMAKE_CURRENT_SOURCE_DIR}/resources/examples")
qt_add_resources(LinacLab controls PREFIX "/" BASE resources FILES resources/arrow.png resources/check.png)

# Rebuild the original example and verify the bundled projects against the solver.
add_executable(orion_example EXCLUDE_FROM_ALL examples/Orion/generate.cpp)
target_link_libraries(orion_example PRIVATE linacengine)
