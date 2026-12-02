cmake_minimum_required(VERSION 3.20)
project(SnowTale VERSION 1.6.1 LANGUAGES CXX RC)
if(NOT WIN32 OR NOT CMAKE_SIZEOF_VOID_P EQUAL 8 OR CMAKE_GENERATOR_PLATFORM MATCHES "ARM")
  message(FATAL_ERROR "Configure SnowTale for Windows x64 (-A x64).")
endif()

if(POLICY CMP0135)
  cmake_policy(SET CMP0135 NEW)
endif()
include(FetchContent)
FetchContent_Declare(webview2
  URL https://api.nuget.org/v3-flatcontainer/microsoft.web.webview2/1.0.2903.40/microsoft.web.webview2.1.0.2903.40.nupkg
  URL_HASH SHA256=ef128016dd1e51c59178c827ed5b8aa3322c57afa8675d930f8109505542ad74)
FetchContent_MakeAvailable(webview2)

add_executable(SnowTale WIN32 app.cpp settings.cpp settings_panel.cpp settings_web.cpp canvas.cpp scene.cpp
  buddy_art.cpp christmas_buddies.cpp season_buddies.cpp bird_flight.cpp koi_pond.cpp window_snow.cpp window_snow_test.cpp
  themes.cpp calendar.cpp season_art.cpp media.cpp video.cpp app.rc)
set_property(SOURCE app.rc PROPERTY OBJECT_DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/app.manifest;${CMAKE_CURRENT_SOURCE_DIR}/SnowTale.ico")
target_include_directories(SnowTale SYSTEM PRIVATE "${webview2_SOURCE_DIR}/build/native/include")
target_compile_features(SnowTale PRIVATE cxx_std_17)
target_compile_definitions(SnowTale PRIVATE UNICODE _UNICODE NOMINMAX WIN32_LEAN_AND_MEAN _WIN32_WINNT=0x0A00)
target_link_libraries(SnowTale PRIVATE crypt32 comctl32 user32 gdi32 msimg32 shell32 advapi32 dwmapi comdlg32 gdiplus winmm ole32 oleaut32 oleacc uuid)
if(MSVC)
  set_property(TARGET SnowTale PROPERTY MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")
  target_compile_options(SnowTale PRIVATE $<$<COMPILE_LANGUAGE:CXX>:/utf-8> $<$<COMPILE_LANGUAGE:CXX>:/W4>)
  target_link_options(SnowTale PRIVATE /MANIFEST:NO)
else()
  target_link_options(SnowTale PRIVATE -municode -static)
endif()

install(TARGETS SnowTale RUNTIME DESTINATION .)
install(FILES ../assets/screensaver_bg.jpg DESTINATION data)
install(DIRECTORY ../assets/music DESTINATION data)
install(DIRECTORY music/ DESTINATION data/music)
install(FILES ../LICENSE README.md IAccessible2-LICENSE.txt DESTINATION .)

install(DIRECTORY interface/ DESTINATION data/interface)
install(FILES "${webview2_SOURCE_DIR}/build/native/x64/WebView2Loader.dll" DESTINATION data)
install(FILES "${webview2_SOURCE_DIR}/LICENSE.txt" DESTINATION data RENAME WebView2-LICENSE.txt)
install(FILES "${webview2_SOURCE_DIR}/NOTICE.txt" DESTINATION data RENAME WebView2-NOTICE.txt)
