cmake_minimum_required(VERSION 3.24)
project(tumon VERSION 0.10.0 LANGUAGES CXX RC)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

# The source DLL is loaded into Windows service processes (Frame Server), so it links the C runtime
# statically: no dependency on a Visual C++ redistributable being installed.
set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")
# The app uses Qt, whose binaries use the dynamic C runtime: the engine and the programs that link it do too. The
# runtime's DLLs are copied beside the app (see below).
set(TUMON_DYNAMIC_CRT "MultiThreaded$<$<CONFIG:Debug>:Debug>DLL")

add_compile_definitions(UNICODE _UNICODE WIN32_LEAN_AND_MEAN NOMINMAX)
add_compile_options($<$<COMPILE_LANGUAGE:CXX>:/W4> $<$<COMPILE_LANGUAGE:CXX>:/permissive-> $<$<COMPILE_LANGUAGE:CXX>:/EHsc>
                    $<$<COMPILE_LANGUAGE:CXX>:/Zc:__cplusplus> $<$<COMPILE_LANGUAGE:CXX>:/utf-8>)

# --- FFmpeg for network (RTSP) cameras: optional ---------------------------------------------------
# Build it with packaging/ffmpeg (vcpkg), then pass -DTUMON_FFMPEG_DIR=<...>/installed/x64-windows-tumon.
set(TUMON_FFMPEG_DIR "$ENV{TUMON_FFMPEG_DIR}" CACHE PATH "FFmpeg (LGPL, DLLs) for RTSP cameras")
set(TUMON_RTSP OFF)
if(TUMON_FFMPEG_DIR AND EXISTS "${TUMON_FFMPEG_DIR}/include/libavformat/avformat.h")
    set(TUMON_RTSP ON)
    file(GLOB TUMON_FFMPEG_DLLS "${TUMON_FFMPEG_DIR}/bin/*.dll")
    message(STATUS "RTSP cameras: on (FFmpeg in ${TUMON_FFMPEG_DIR})")
else()
    message(STATUS "RTSP cameras: off (set TUMON_FFMPEG_DIR to build them)")
endif()

# --- the media source DLL (what the Frame Server loads) ---------------------------------------------
add_library(tumon_source SHARED
    src/channel/frame_channel.cpp
    src/source/activator.cpp
    src/source/dllmain.cpp
    src/source/frame_generator.cpp
    src/source/idle_loader.cpp
    src/source/idle_screen.cpp
    src/source/media_source.cpp
    src/source/media_stream.cpp
    src/source/yuy2_scaler.cpp
    src/source/tumon_source.def
    src/source/tumon_source.rc)
target_link_libraries(tumon_source PRIVATE mfplat mf mfuuid mfsensorgroup propsys ole32 uuid advapi32 windowscodecs)

# --- tools ------------------------------------------------------------------------------------------
add_executable(tumon_vcam_host tools/vcam_host.cpp)
target_link_libraries(tumon_vcam_host PRIVATE mfplat mf mfsensorgroup ole32)

add_executable(tumon_vcam_ctl tools/vcam_ctl.cpp)
target_link_libraries(tumon_vcam_ctl PRIVATE mfplat mf mfuuid mfsensorgroup ole32)

# The feeder engine, shared by the app and the console tool.
add_library(tumon_feeder_core STATIC src/feeder/camera_feeder.cpp src/feeder/screen_capture.cpp src/feeder/bgra_fit.cpp
            src/feeder/pip.cpp src/feeder/effects.cpp src/feeder/background.cpp src/feeder/segmenter.cpp
            src/feeder/rtsp_source.cpp src/feeder/rtsp_url.cpp src/feeder/framing.cpp src/feeder/face_finder.cpp
            src/feeder/ffmpeg_yuy2.cpp src/feeder/phone_source.cpp src/feeder/phone_protocol.cpp src/feeder/phone_finder.cpp src/feeder/phone_usb.cpp src/feeder/tls_client.cpp
            src/source/frame_generator.cpp src/channel/frame_channel.cpp)
target_link_libraries(tumon_feeder_core PUBLIC mfplat mf mfuuid mfreadwrite ole32 advapi32 user32 d3d11 dwmapi windowsapp ws2_32 dnsapi secur32 crypt32 bcrypt)
# C++/WinRT headers include <experimental/coroutine> in C++17, which newer compilers reject unless this is defined.
# No coroutines are used here; revisit when moving to C++20.
set_source_files_properties(src/feeder/screen_capture.cpp src/feeder/face_finder.cpp app/text_scale.cpp
                            tests/test_face_finder.cpp PROPERTIES
                            COMPILE_DEFINITIONS _SILENCE_EXPERIMENTAL_COROUTINE_DEPRECATION_WARNINGS)
if(TUMON_RTSP)
    target_compile_definitions(tumon_feeder_core PUBLIC TUMON_WITH_RTSP)
    target_include_directories(tumon_feeder_core PRIVATE "${TUMON_FFMPEG_DIR}/include")
    foreach(lib avformat avcodec avutil swscale)
        target_link_libraries(tumon_feeder_core PUBLIC "${TUMON_FFMPEG_DIR}/lib/${lib}.lib")
    endforeach()
    # The programs need the FFmpeg DLLs beside them.
    add_custom_target(tumon_ffmpeg_dlls ALL
        COMMAND ${CMAKE_COMMAND} -E make_directory "${CMAKE_BINARY_DIR}/$<CONFIG>"
        COMMAND ${CMAKE_COMMAND} -E copy_if_different ${TUMON_FFMPEG_DLLS} "${CMAKE_BINARY_DIR}/$<CONFIG>"
        COMMAND ${CMAKE_COMMAND} -E copy_if_different "${TUMON_FFMPEG_DIR}/share/ffmpeg/copyright"
                "${CMAKE_BINARY_DIR}/$<CONFIG>/FFmpeg-LICENSE.txt"
        VERBATIM)
endif()

# Background effects: optional. Get the runtime and the model with packaging/ai/get-ai.ps1.
set(TUMON_AI_DIR "$ENV{TUMON_AI_DIR}" CACHE PATH "ONNX Runtime and the segmentation model")
set(TUMON_BACKGROUND OFF)
if(TUMON_AI_DIR AND EXISTS "${TUMON_AI_DIR}/include/onnxruntime_cxx_api.h"
   AND EXISTS "${TUMON_AI_DIR}/bin/selfie_segmentation_landscape.onnx")
    set(TUMON_BACKGROUND ON)
    file(TO_CMAKE_PATH "${TUMON_AI_DIR}" TUMON_AI)
    target_compile_definitions(tumon_feeder_core PUBLIC TUMON_WITH_BACKGROUND)
    target_include_directories(tumon_feeder_core SYSTEM PRIVATE "${TUMON_AI}/include")
    # The runtime is loaded by hand (segmenter.cpp), so it is only copied beside the programs, not linked.
    add_custom_target(tumon_ai_files ALL
        COMMAND ${CMAKE_COMMAND} -E make_directory "${CMAKE_BINARY_DIR}/$<CONFIG>"
        COMMAND ${CMAKE_COMMAND} -E copy_if_different "${TUMON_AI}/bin/onnxruntime.dll"
                "${TUMON_AI}/bin/selfie_segmentation_landscape.onnx" "${TUMON_AI}/licenses/ONNXRuntime-LICENSE.txt"
                "${TUMON_AI}/licenses/ONNXRuntime-ThirdPartyNotices.txt" "${CMAKE_BINARY_DIR}/$<CONFIG>"
        VERBATIM)
    message(STATUS "Background effects: on (${TUMON_AI})")
else()
    message(STATUS "Background effects: off (set TUMON_AI_DIR; see packaging/ai/get-ai.ps1)")
endif()

add_executable(tumon_feeder tools/feeder.cpp)
target_link_libraries(tumon_feeder PRIVATE tumon_feeder_core)

# Needs an interactive desktop, so it is run by hand and is not a CTest test.
add_executable(tumon_capture_test tools/capture_test.cpp)
target_link_libraries(tumon_capture_test PRIVATE tumon_feeder_core gdi32)

# Reads an RTSP address and checks the pictures (used with tools/rtsp_test_server.py). Run by hand.
add_executable(tumon_rtsp_test tools/rtsp_test.cpp)
target_link_libraries(tumon_rtsp_test PRIVATE tumon_feeder_core)

set_target_properties(tumon_feeder_core tumon_feeder tumon_capture_test tumon_rtsp_test PROPERTIES
                      MSVC_RUNTIME_LIBRARY "${TUMON_DYNAMIC_CRT}")

# --- the app (Qt Widgets) ---------------------------------------------------------------------------
# Get Qt with packaging/qt/get-qt.ps1 and pass -DCMAKE_PREFIX_PATH=<that folder>. Without Qt everything else builds.
find_package(Qt6 6.8 QUIET COMPONENTS Widgets)
if(Qt6_FOUND)
    add_executable(tumon WIN32 app/main.cpp app/main_window.cpp app/theme.cpp app/widgets.cpp app/settings.cpp
                   app/text_scale.cpp app/update_check.cpp app/network_profiles.cpp
                   app/tumon.rc src/source/yuy2_scaler.cpp)
    target_link_libraries(tumon PRIVATE tumon_feeder_core Qt6::Widgets shell32 user32 crypt32 dwmapi winhttp)
    # The manifest is embedded by tumon.rc, so the linker must not add its own.
    set_target_properties(tumon PROPERTIES OUTPUT_NAME "Tumon" LINK_FLAGS "/MANIFEST:NO" AUTORCC ON
                          MSVC_RUNTIME_LIBRARY "${TUMON_DYNAMIC_CRT}")
    qt_add_resources(tumon art PREFIX "/art" BASE ${CMAKE_CURRENT_SOURCE_DIR}/src/source
                     FILES ${CMAKE_CURRENT_SOURCE_DIR}/src/source/idle.png)
    set_source_files_properties(${CMAKE_CURRENT_SOURCE_DIR}/../assets/logo/tumon-icon.png PROPERTIES
                                QT_RESOURCE_ALIAS logo.png)
    qt_add_resources(tumon logo PREFIX "/art" FILES ${CMAKE_CURRENT_SOURCE_DIR}/../assets/logo/tumon-icon.png)
    qt_add_resources(tumon arrows PREFIX "/art" BASE ${CMAKE_CURRENT_SOURCE_DIR}/app/art
                     FILES ${CMAKE_CURRENT_SOURCE_DIR}/app/art/chevron.png)

    # Qt's DLLs and plugins, and the Visual C++ runtime, beside Tumon.exe.
    add_custom_command(TARGET tumon POST_BUILD
        COMMAND Qt6::windeployqt $<IF:$<CONFIG:Debug>,--debug,--release> --no-translations --no-opengl-sw
                --no-system-d3d-compiler --no-system-dxc-compiler --no-compiler-runtime
                --skip-plugin-types generic,networkinformation,tls,iconengines
                $<TARGET_FILE:tumon>
        VERBATIM)
    set(CMAKE_INSTALL_SYSTEM_RUNTIME_LIBS_SKIP TRUE)
    include(InstallRequiredSystemLibraries)
    add_custom_command(TARGET tumon POST_BUILD
        COMMAND ${CMAKE_COMMAND} -E copy_if_different ${CMAKE_INSTALL_SYSTEM_RUNTIME_LIBS} $<TARGET_FILE_DIR:tumon>
        VERBATIM)
    # Qt's own list of the third-party parts inside it, with their notices; installed beside the app.
    add_custom_command(TARGET tumon POST_BUILD
        COMMAND ${CMAKE_COMMAND} -E copy_if_different "${Qt6_DIR}/../../../sbom/qtbase-${Qt6_VERSION}.spdx"
                "$<TARGET_FILE_DIR:tumon>/Qt-components.spdx"
        VERBATIM)
    message(STATUS "App: on (Qt ${Qt6_VERSION})")
else()
    message(STATUS "App: off (Qt 6.8 or newer not found; see packaging/qt/get-qt.ps1)")
endif()

add_executable(tumon_mfinfo tools/mf_info.cpp)
target_link_libraries(tumon_mfinfo PRIVATE mfplat mf mfuuid mfreadwrite ole32)

add_executable(tumon_selftest tools/selftest.cpp src/source/frame_generator.cpp src/channel/frame_channel.cpp)
target_link_libraries(tumon_selftest PRIVATE mfplat mf mfuuid mfreadwrite ole32 advapi32)
add_dependencies(tumon_selftest tumon_source)

# --- tests ------------------------------------------------------------------------------------------
enable_testing()
add_executable(test_frame_generator tests/test_frame_generator.cpp src/source/frame_generator.cpp)
add_test(NAME frame_generator COMMAND test_frame_generator)

add_executable(test_rtsp_url tests/test_rtsp_url.cpp src/feeder/rtsp_url.cpp)
add_test(NAME rtsp_url COMMAND test_rtsp_url)

add_executable(test_phone_protocol tests/test_phone_protocol.cpp src/feeder/phone_protocol.cpp)
add_test(NAME phone_protocol COMMAND test_phone_protocol)

# The phone source against a pretend phone on 127.0.0.1 (needs FFmpeg to decode; says so and passes without it).
add_executable(test_phone_source tests/test_phone_source.cpp)
target_link_libraries(test_phone_source PRIVATE tumon_feeder_core)
set_target_properties(test_phone_source PROPERTIES MSVC_RUNTIME_LIBRARY "${TUMON_DYNAMIC_CRT}")
add_test(NAME phone_source COMMAND test_phone_source)

add_executable(test_bgra_fit tests/test_bgra_fit.cpp src/feeder/bgra_fit.cpp)
add_test(NAME bgra_fit COMMAND test_bgra_fit)

add_executable(test_pip tests/test_pip.cpp src/feeder/pip.cpp)
add_test(NAME pip COMMAND test_pip)

add_executable(test_network_profiles tests/test_network_profiles.cpp app/network_profiles.cpp)
add_test(NAME network_profiles COMMAND test_network_profiles)

add_executable(test_mnemonics tests/test_mnemonics.cpp)
add_test(NAME mnemonics COMMAND test_mnemonics)

add_executable(test_version_compare tests/test_version_compare.cpp)
add_test(NAME version_compare COMMAND test_version_compare)

add_executable(test_effects tests/test_effects.cpp src/feeder/effects.cpp)
add_test(NAME effects COMMAND test_effects)

add_executable(test_framing tests/test_framing.cpp src/feeder/framing.cpp)
add_test(NAME framing COMMAND test_framing)

add_executable(test_face_finder tests/test_face_finder.cpp src/feeder/face_finder.cpp)
target_link_libraries(test_face_finder PRIVATE ole32 windowsapp)
add_test(NAME face_finder COMMAND test_face_finder)

add_executable(test_background tests/test_background.cpp src/feeder/background.cpp)
add_test(NAME background COMMAND test_background)

if(TUMON_BACKGROUND)
    add_executable(test_segmenter tests/test_segmenter.cpp src/feeder/segmenter.cpp)
    target_compile_definitions(test_segmenter PRIVATE TUMON_WITH_BACKGROUND)
    target_include_directories(test_segmenter SYSTEM PRIVATE "${TUMON_AI}/include")
    add_test(NAME segmenter COMMAND test_segmenter "${TUMON_AI}/bin")
endif()

add_executable(test_idle_screen tests/test_idle_screen.cpp src/source/idle_screen.cpp)
add_test(NAME idle_screen COMMAND test_idle_screen)

add_executable(test_yuy2_scaler tests/test_yuy2_scaler.cpp src/source/yuy2_scaler.cpp)
add_test(NAME yuy2_scaler COMMAND test_yuy2_scaler)

add_executable(test_frame_channel tests/test_frame_channel.cpp src/channel/frame_channel.cpp)
target_link_libraries(test_frame_channel PRIVATE advapi32)
add_test(NAME frame_channel COMMAND test_frame_channel)

# Loads the DLL straight from the build folder: no registration or administrator rights needed.
add_test(NAME source_selftest COMMAND tumon_selftest $<TARGET_FILE:tumon_source>)
