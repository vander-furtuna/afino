cmake_minimum_required(VERSION 3.25)
project(Afino VERSION 0.5.0 DESCRIPTION "Sound equalizer for Windows" LANGUAGES CXX RC)
set(AFINO_PRERELEASE "beta.1")  # empty in a final version
set(AFINO_FULL_VERSION ${PROJECT_VERSION})
if(AFINO_PRERELEASE)
  string(APPEND AFINO_FULL_VERSION "-${AFINO_PRERELEASE}")
endif()

if(NOT MSVC OR NOT CMAKE_SIZEOF_VOID_P EQUAL 8)
  message(FATAL_ERROR "Afino builds with 64-bit MSVC. See CONTRIBUTING.md.")
endif()

include(CMakeDependentOption)
option(AFINO_BUILD_TESTS "Build the tests" ${PROJECT_IS_TOP_LEVEL})
option(AFINO_ASAN "Turn AddressSanitizer on" OFF)
cmake_dependent_option(AFINO_BUILD_WINDOW "Build the window, which needs the Windows App SDK" ON "NOT AFINO_ASAN" OFF)
option(AFINO_WARNINGS_AS_ERRORS "A compiler warning stops the build" OFF)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
# the engine loads inside the audio service, so nothing can depend on a runtime installed apart
set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")
set(CMAKE_RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/bin)

configure_file(cmake/version.h.in ${CMAKE_BINARY_DIR}/generated/version.h @ONLY)
configure_file(src/tray/tray.manifest.in ${CMAKE_BINARY_DIR}/generated/tray.manifest @ONLY)
configure_file(src/installer/installer.manifest.in ${CMAKE_BINARY_DIR}/generated/installer.manifest @ONLY)

if(AFINO_ASAN)
  add_compile_options($<$<COMPILE_LANGUAGE:CXX>:/fsanitize=address>)
  add_link_options(/INCREMENTAL:NO)
endif()

add_library(afino_options INTERFACE)
target_compile_options(afino_options INTERFACE $<$<COMPILE_LANGUAGE:CXX>:/utf-8 /W4 /permissive- $<$<BOOL:${AFINO_WARNINGS_AS_ERRORS}>:/WX>>)

# ---- layers: each one only knows the ones above it
add_library(afino_core INTERFACE)  # sound, presets and preferences, in pure c++
target_link_libraries(afino_core INTERFACE afino_options)

add_library(afino_application INTERFACE)  # use cases and the ports they need
target_link_libraries(afino_application INTERFACE afino_core)

add_library(afino_windows INTERFACE)  # adapters
target_link_libraries(afino_windows INTERFACE afino_application ole32 advapi32 user32 shell32 uuid)
target_compile_definitions(afino_windows INTERFACE UNICODE _UNICODE _CRT_SECURE_NO_WARNINGS)
target_include_directories(afino_windows INTERFACE ${CMAKE_BINARY_DIR}/generated src/windows)

# ---- programs; the file names on the right are already in use on windows, so they stay
# the build does not see by itself that the version or the icon inside a .rc changed
set(version_file ${CMAKE_BINARY_DIR}/generated/version.h)
set(icon ${CMAKE_CURRENT_SOURCE_DIR}/src/windows/afino.ico)

add_library(engine SHARED src/engine/engine.cpp src/engine/engine.def src/engine/engine.rc)
set_source_files_properties(src/engine/engine.rc PROPERTIES OBJECT_DEPENDS ${version_file})
target_link_libraries(engine PRIVATE afino_windows)
set_target_properties(engine PROPERTIES OUTPUT_NAME motor)

add_executable(cli src/cli/cli.cpp)
target_link_libraries(cli PRIVATE afino_windows psapi)
target_link_options(cli PRIVATE /ENTRY:wmainCRTStartup)
set_target_properties(cli PROPERTIES OUTPUT_NAME afino-teste)

add_executable(tray WIN32 src/tray/tray.cpp src/tray/tray.rc)
set_source_files_properties(src/tray/tray.rc PROPERTIES OBJECT_DEPENDS "${version_file};${icon};${CMAKE_BINARY_DIR}/generated/tray.manifest")
target_link_libraries(tray PRIVATE afino_windows gdi32 gdiplus dwmapi wtsapi32 comctl32 uxtheme)
target_link_options(tray PRIVATE /MANIFEST:NO)
set_target_properties(tray PROPERTIES OUTPUT_NAME afino)

# lives in its own folder, with the files of the windows app sdk beside it
if(AFINO_BUILD_WINDOW)
  include(cmake/WindowsAppSdk.cmake)
  configure_file(src/window/window.manifest.in ${CMAKE_BINARY_DIR}/generated/window.manifest @ONLY)
  add_executable(window WIN32 src/window/window.cpp src/window/window.rc)
  target_link_libraries(window PRIVATE afino_windows windows_app_sdk)
  target_link_options(window PRIVATE /MANIFEST:NO)
  set_target_properties(window PROPERTIES OUTPUT_NAME afino-janela RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/bin/janela)
  set_source_files_properties(src/window/window.rc PROPERTIES OBJECT_DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/src/window/window.xaml;${version_file};${icon};${CMAKE_BINARY_DIR}/generated/window.manifest")
  add_custom_command(TARGET window POST_BUILD COMMAND ${CMAKE_COMMAND} -E copy_directory ${AFINO_WINDOW_PARTS} $<TARGET_FILE_DIR:window>)
endif()

# the installer carries the engine, the tray and the window inside
function(afino_add_installer name file)
  add_executable(${name} WIN32 src/installer/installer.cpp src/installer/installer.rc)
  target_link_libraries(${name} PRIVATE afino_windows comctl32 setupapi)
  target_link_options(${name} PRIVATE /MANIFEST:NO)
  target_include_directories(${name} PRIVATE ${CMAKE_BINARY_DIR}/bin)
  set_target_properties(${name} PROPERTIES OUTPUT_NAME "${file}")
  add_dependencies(${name} engine tray)
  if(AFINO_BUILD_WINDOW)
    target_compile_definitions(${name} PRIVATE AFINO_WITH_WINDOW)
    add_dependencies(${name} window window_parts)
  endif()
endfunction()
set(carried ${CMAKE_BINARY_DIR}/bin/motor.dll ${CMAKE_BINARY_DIR}/bin/afino.exe)
if(AFINO_BUILD_WINDOW)
  list(APPEND carried ${CMAKE_BINARY_DIR}/bin/janela/afino-janela.exe ${AFINO_WINDOW_CABINET})
endif()
set_source_files_properties(src/installer/installer.rc PROPERTIES OBJECT_DEPENDS "${carried};${version_file};${icon};${CMAKE_BINARY_DIR}/generated/installer.manifest")
afino_add_installer(installer "Instalar Afino")
# pretends the audio service but really changes the registry: only for a virtual machine
afino_add_installer(installer_simulated simulado)
target_compile_definitions(installer_simulated PRIVATE AFINO_SIMULATE)
set_target_properties(installer_simulated PROPERTIES EXCLUDE_FROM_ALL ON)

if(AFINO_BUILD_TESTS)
  enable_testing()
  add_subdirectory(tests)
endif()
