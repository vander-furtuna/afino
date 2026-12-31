include(FetchContent)
FetchContent_Declare(Catch2
  URL https://github.com/catchorg/Catch2/archive/refs/tags/v3.16.1.tar.gz
  URL_HASH SHA256=d16bd1b8b2364918bd472cb216394acb93bde6784890df0d91bccfb3f28d777d
  SYSTEM)
FetchContent_MakeAvailable(Catch2)
include(${catch2_SOURCE_DIR}/extras/Catch.cmake)

# pure c++: links no adapter, so a windows header in the core or in the use cases breaks the build
add_executable(unit_tests
  unit/audio_protection_test.cpp
  unit/band_editor_test.cpp
  unit/boundaries_test.cpp
  unit/devices_test.cpp
  unit/engine_outputs_test.cpp
  unit/engine_test.cpp
  unit/install_result_test.cpp
  unit/library_test.cpp
  unit/meters_test.cpp
  unit/other_equalizer_test.cpp
  unit/preferences_test.cpp
  unit/preset_details_test.cpp
  unit/preset_file_test.cpp
  unit/preset_groups_test.cpp
  unit/preset_tiles_test.cpp
  unit/presets_test.cpp
  unit/settings_test.cpp
  unit/simple_mode_test.cpp
  unit/ten_bands_test.cpp
  unit/window_messages_test.cpp)
target_link_libraries(unit_tests PRIVATE afino_application Catch2::Catch2WithMain)
catch_discover_tests(unit_tests TEST_PREFIX "unit: " DISCOVERY_MODE PRE_TEST PROPERTIES LABELS unit)

# touches windows, but only a corner of the person's own registry that it makes and removes
add_executable(integration_tests integration/fonts_test.cpp integration/preset_file_test.cpp integration/tray_icon_test.cpp integration/window_link_test.cpp integration/windows_registry_test.cpp)
target_link_libraries(integration_tests PRIVATE afino_windows Catch2::Catch2WithMain gdi32 gdiplus user32)
catch_discover_tests(integration_tests TEST_PREFIX "integration: " DISCOVERY_MODE PRE_TEST PROPERTIES LABELS integration)

# loads the real engine file inside a test program, without installing anything
add_test(NAME "integration: motor.dll plays every preset" COMMAND cli testar)
set_tests_properties("integration: motor.dll plays every preset" PROPERTIES LABELS integration)

# opens the real window without showing it, against a pretend tray, so the sound of the computer never changes
if(AFINO_BUILD_WINDOW)
  add_executable(window_tests integration/window_files_test.cpp integration/window_test.cpp)
  target_link_libraries(window_tests PRIVATE afino_windows setupapi Catch2::Catch2WithMain)
  target_compile_definitions(window_tests PRIVATE AFINO_WINDOW="$<TARGET_FILE:window>"
    AFINO_WINDOW_PARTS="${AFINO_WINDOW_PARTS}" AFINO_WINDOW_CABINET="${AFINO_WINDOW_CABINET}")
  add_dependencies(window_tests window window_parts)
  catch_discover_tests(window_tests TEST_PREFIX "integration: " DISCOVERY_MODE PRE_TEST PROPERTIES LABELS integration TIMEOUT 60)
endif()

# compares the sound with an independent calculation in scipy
if(NOT AFINO_ASAN)
  add_library(bridge SHARED conformance/bridge.cpp conformance/bridge.def)
  target_link_libraries(bridge PRIVATE afino_core)
  find_package(Python3 COMPONENTS Interpreter)
  if(Python3_FOUND)
    execute_process(COMMAND ${Python3_EXECUTABLE} -c "import numpy, scipy" RESULT_VARIABLE scipy_missing OUTPUT_QUIET ERROR_QUIET)
  endif()
  if(Python3_FOUND AND scipy_missing EQUAL 0)
    add_test(NAME "conformance: sound against scipy" COMMAND ${Python3_EXECUTABLE} ${CMAKE_CURRENT_SOURCE_DIR}/conformance/sound.py $<TARGET_FILE:bridge>)
    set_tests_properties("conformance: sound against scipy" PROPERTIES LABELS conformance ENVIRONMENT "PYTHONIOENCODING=utf-8")
  elseif(DEFINED ENV{CI})
    message(FATAL_ERROR "The sound conformance test needs Python with numpy and scipy.")
  else()
    message(WARNING "No Python with numpy and scipy: the sound conformance test will not run.")
  endif()
endif()
