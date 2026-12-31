# brings the parts of the windows app sdk that the window needs, without nuget or visual studio projects.
# versions and hashes are fixed, and the runtime goes beside the window instead of being installed in windows

function(afino_package name version hash folder)
  set(dir ${CMAKE_BINARY_DIR}/packages/${name}.${version})
  set(${folder} ${dir} PARENT_SCOPE)
  set(ready "")
  if(EXISTS ${dir}/ready)
    file(READ ${dir}/ready ready)
  endif()
  if(ready STREQUAL "${ARGN}")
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
  file(WRITE ${dir}/ready "${ARGN}")
endfunction()

set(runtime "runtimes-framework/package.appxfragment" "runtimes-framework/win-x64/native/*")
afino_package(microsoft.windowsappsdk.foundation 2.3.12 ce04d01d68cb16b5dc85a5c9efb8162dba876bc2e5b766b5968979899d4efa9e
  foundation "metadata/*" "include/*" "lib/native/x64/*" ${runtime} "license.txt")
afino_package(microsoft.windowsappsdk.interactiveexperiences 2.1.9 f9159d73e3e46717f159606e43b4acf8336aaff5bdd4d395fe3a93fdb41437ac
  experiences "metadata/10.0.18362.0/*" ${runtime})
afino_package(microsoft.windowsappsdk.winui 2.3.9 d36145bd6c0f46fc04e07fb4af365d093fb42c39b625948d0ead07a0b26fce96
  winui "metadata/*" "include/*" ${runtime} "NOTICE.txt")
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
target_link_libraries(windows_app_sdk INTERFACE ${foundation}/lib/native/x64/Microsoft.WindowsAppRuntime.lib WindowsApp)

# ---- the runtime: the same files and manifest that visual studio puts together for a self-contained app
set(AFINO_WINDOW_PARTS ${CMAKE_BINARY_DIR}/window-parts)
set(AFINO_WINDOW_CABINET ${CMAKE_BINARY_DIR}/generated/janela.cab)
set(AFINO_WINDOW_CLASSES "")
set(sources "")
foreach(package ${foundation} ${experiences} ${winui})
  set(native ${package}/runtimes-framework/win-x64/native)
  file(GLOB_RECURSE files RELATIVE ${native} ${native}/*)
  foreach(file ${files})
    # programs and the notification service only work when the runtime is installed in windows
    if(file MATCHES "\\.exe$|^PushNotifications")
      continue()
    endif()
    # the app speaks portuguese, and windows falls back to english
    if(file MATCHES "\\.mui$" AND NOT file MATCHES "^(pt-BR|en-us)/")
      continue()
    endif()
    list(APPEND sources "${native}|${file}")
  endforeach()
  # tells windows which file has each class, which the installed runtime would do through the registry
  file(STRINGS ${package}/runtimes-framework/package.appxfragment lines REGEX "<(Path|ActivatableClass|/InProcessServer)[ >]")
  set(open FALSE)
  foreach(line ${lines})
    if(line MATCHES "<Path>(.+)</Path>")
      set(library ${CMAKE_MATCH_1})
    elseif(line MATCHES "ActivatableClassId=\"([^\"]+)\"" AND EXISTS ${native}/${library})
      if(NOT open)
        string(APPEND AFINO_WINDOW_CLASSES "  <asmv3:file name=\"${library}\">\n")
        set(open TRUE)
      endif()
      string(APPEND AFINO_WINDOW_CLASSES "    <winrtv1:activatableClass name=\"${CMAKE_MATCH_1}\" threadingModel=\"both\"/>\n")
    elseif(line MATCHES "</InProcessServer>" AND open)
      string(APPEND AFINO_WINDOW_CLASSES "  </asmv3:file>\n")
      set(open FALSE)
    endif()
  endforeach()
endforeach()
if(NOT AFINO_WINDOW_CLASSES MATCHES "Microsoft.UI.Xaml.Application\"")
  message(FATAL_ERROR "The Windows App SDK packages changed: the classes of the window were not found.")
endif()

string(SHA256 wanted "${sources}")
set(ready "")
if(EXISTS ${AFINO_WINDOW_PARTS}.ready)
  file(READ ${AFINO_WINDOW_PARTS}.ready ready)
endif()
if(NOT ready STREQUAL wanted)
  find_program(AFINO_MAKEPRI makepri REQUIRED)
  set(resources ${CMAKE_BINARY_DIR}/window-resources)
  file(REMOVE_RECURSE ${AFINO_WINDOW_PARTS} ${resources})
  file(MAKE_DIRECTORY ${resources})
  set(names "")
  foreach(source ${sources})
    string(REPLACE "|" ";" source "${source}")
    list(GET source 0 native)
    list(GET source 1 file)
    get_filename_component(folder ${file} DIRECTORY)
    # an app outside a package only reads one resource file, so the three become one
    if(file MATCHES "\\.pri$")
      file(COPY ${native}/${file} DESTINATION ${resources})
      string(APPEND names "${file}\n")
    else()
      file(COPY ${native}/${file} DESTINATION ${AFINO_WINDOW_PARTS}/${folder})
    endif()
  endforeach()
  file(WRITE ${resources}/list.resfiles "${names}")
  execute_process(COMMAND ${AFINO_MAKEPRI} new /pr ${resources} /cf ${CMAKE_CURRENT_LIST_DIR}/pri-config.xml /in Afino /of ${AFINO_WINDOW_PARTS}/resources.pri /o
    OUTPUT_QUIET COMMAND_ERROR_IS_FATAL ANY)
  configure_file(${foundation}/license.txt ${AFINO_WINDOW_PARTS}/licenca-microsoft.txt COPYONLY)
  configure_file(${winui}/NOTICE.txt ${AFINO_WINDOW_PARTS}/avisos-de-terceiros.txt COPYONLY)
  file(WRITE ${AFINO_WINDOW_PARTS}.ready ${wanted})
endif()

# one compressed file for the installer to carry
file(GLOB_RECURSE parts RELATIVE ${AFINO_WINDOW_PARTS} ${AFINO_WINDOW_PARTS}/*)
file(TO_NATIVE_PATH ${CMAKE_BINARY_DIR}/generated cabinet_folder)
set(directives ".Set CabinetNameTemplate=janela.cab\n.Set DiskDirectoryTemplate=\"${cabinet_folder}\"\n.Set MaxDiskSize=0\n.Set Cabinet=on\n.Set Compress=on\n.Set CompressionType=LZX\n.Set CompressionMemory=21\n.Set InfFileName=NUL\n.Set RptFileName=NUL\n")
foreach(part ${parts})
  file(TO_NATIVE_PATH ${AFINO_WINDOW_PARTS}/${part} from)
  file(TO_NATIVE_PATH ${part} to)
  string(APPEND directives "\"${from}\" \"${to}\"\n")
endforeach()
file(CONFIGURE OUTPUT ${CMAKE_BINARY_DIR}/generated/janela.ddf CONTENT "${directives}" @ONLY)
add_custom_command(OUTPUT ${AFINO_WINDOW_CABINET}
  COMMAND makecab /V0 /F ${CMAKE_BINARY_DIR}/generated/janela.ddf >NUL
  DEPENDS ${AFINO_WINDOW_PARTS}.ready ${CMAKE_BINARY_DIR}/generated/janela.ddf
  COMMENT "Compressing the files that go with the window")
add_custom_target(window_parts DEPENDS ${AFINO_WINDOW_CABINET})
