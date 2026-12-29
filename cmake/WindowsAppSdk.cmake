# brings the parts of the windows app sdk that the window needs, without nuget or visual studio projects.
# versions and hashes are fixed; the runtime version is the oldest one the window accepts
set(AFINO_RUNTIME_MAJOR_MINOR 0x00020005)
set(AFINO_RUNTIME_VERSION 0x0002000500010000)

function(afino_package name version hash folder)
  set(dir ${CMAKE_BINARY_DIR}/packages/${name}.${version})
  set(${folder} ${dir} PARENT_SCOPE)
  if(EXISTS ${dir}/ready)
    return()
  endif()
  # a copy that nuget already left on this computer saves the download
  file(TO_CMAKE_PATH "$ENV{USERPROFILE}/.nuget/packages/${name}/${version}/${name}.${version}.nupkg" archive)
  set(found "")
  if(EXISTS ${archive})
    file(SHA256 ${archive} found)
  endif()
  if(NOT found STREQUAL hash)
    set(archive ${CMAKE_BINARY_DIR}/packages/${name}.${version}.nupkg)
    message(STATUS "Downloading ${name} ${version}")
    file(DOWNLOAD https://api.nuget.org/v3-flatcontainer/${name}/${version}/${name}.${version}.nupkg ${archive}
      EXPECTED_HASH SHA256=${hash} TLS_VERIFY ON)
  endif()
  file(ARCHIVE_EXTRACT INPUT ${archive} DESTINATION ${dir} PATTERNS ${ARGN})
  file(TOUCH ${dir}/ready)
endfunction()

afino_package(microsoft.windowsappsdk.foundation 2.3.12 ce04d01d68cb16b5dc85a5c9efb8162dba876bc2e5b766b5968979899d4efa9e
  foundation "metadata/*" "include/*" "lib/native/x64/*" "runtimes/win-x64/*" "license.txt")
afino_package(microsoft.windowsappsdk.interactiveexperiences 2.1.9 f9159d73e3e46717f159606e43b4acf8336aaff5bdd4d395fe3a93fdb41437ac
  experiences "metadata/10.0.18362.0/*")
afino_package(microsoft.windowsappsdk.winui 2.3.9 d36145bd6c0f46fc04e07fb4af365d093fb42c39b625948d0ead07a0b26fce96
  winui "metadata/*" "include/*")
afino_package(microsoft.web.webview2 1.0.3719.77 2f6be3a10a1a8d6d1fde986af4131dab344f8181fffe75590824e0f4b037ed73
  webview "lib/Microsoft.Web.WebView2.Core.winmd")

# turns the metadata into c++ headers with the tool from the windows sdk
set(projection ${CMAKE_BINARY_DIR}/generated/winui)
if(NOT EXISTS ${projection}/ready)
  find_program(AFINO_CPPWINRT cppwinrt REQUIRED)
  string(REGEX REPLACE "[/\\\\]+$" "" sdk "$ENV{WindowsSDKVersion}")
  execute_process(COMMAND ${AFINO_CPPWINRT}
    -in ${foundation}/metadata -in ${experiences}/metadata/10.0.18362.0 -in ${winui}/metadata
    -in ${webview}/lib/Microsoft.Web.WebView2.Core.winmd -ref ${sdk} -out ${projection}
    COMMAND_ERROR_IS_FATAL ANY)
  file(TOUCH ${projection}/ready)
endif()

add_library(windows_app_sdk INTERFACE)
target_include_directories(windows_app_sdk SYSTEM INTERFACE ${projection} ${foundation}/include ${winui}/include)
target_link_libraries(windows_app_sdk INTERFACE ${foundation}/lib/native/x64/Microsoft.WindowsAppRuntime.Bootstrap.lib WindowsApp)
target_compile_definitions(windows_app_sdk INTERFACE
  AFINO_RUNTIME_MAJOR_MINOR=${AFINO_RUNTIME_MAJOR_MINOR} AFINO_RUNTIME_VERSION=${AFINO_RUNTIME_VERSION})
set(AFINO_BOOTSTRAP ${foundation}/runtimes/win-x64/native/Microsoft.WindowsAppRuntime.Bootstrap.dll)
