cmake_minimum_required(VERSION 4.1)
project(LogiNative VERSION 0.2.1 LANGUAGES CXX RC)

if(NOT WIN32)
    message(FATAL_ERROR "This candidate targets Windows only")
endif()
set(CMAKE_CXX_SCAN_FOR_MODULES OFF)
if(NOT EXISTS "${CMAKE_CURRENT_BINARY_DIR}/mappings.ini")
    configure_file(../default-windows.ini mappings.ini COPYONLY)
endif()
configure_file(../bridge.py bridge.py COPYONLY)
foreach(asset side.png front.png back.png loginative.ico firefox.png chrome.png wps.png)
    configure_file("../assets/${asset}" "assets/${asset}" COPYONLY)
endforeach()

add_library(logi-core STATIC hidpp.cpp mouse.cpp remap.cpp ring.cpp system_actions.cpp screen_capture.cpp notifications_hud.cpp flow.cpp pairing.cpp)
target_link_libraries(logi-core PUBLIC setupapi hid shell32 advapi32 ole32 oleaut32 uuid wbemuuid dxva2 powrprof gdiplus dwmapi ws2_32 bcrypt)

add_executable(logi-native WIN32 native.cpp smart_native.cpp main.cpp assets.rc)
target_sources(logi-native PRIVATE config_sync_transport.cpp config_sync_engine.cpp config_sync_webdav.cpp
    config_sync_drive.cpp config_sync_onedrive.cpp)
target_link_libraries(logi-native PRIVATE winhttp runtimeobject taskschd)
target_compile_definitions(logi-native PRIVATE NTDDI_VERSION=0x0A000003
    "$<$<COMPILE_LANGUAGE:CXX>:LOGI_VERSION=\"${PROJECT_VERSION}\">"
    LOGI_VERSION_MAJOR=${PROJECT_VERSION_MAJOR}
    LOGI_VERSION_MINOR=${PROJECT_VERSION_MINOR}
    LOGI_VERSION_PATCH=${PROJECT_VERSION_PATCH})
target_include_directories(logi-native PRIVATE "$<$<COMPILE_LANGUAGE:CXX>:${CMAKE_CURRENT_SOURCE_DIR}/..>")
target_link_libraries(logi-native PRIVATE logi-core ole32 dwmapi shlwapi)

foreach(target logi-core logi-native)
    set_target_properties(${target} PROPERTIES
        CXX_STANDARD 26
        CXX_STANDARD_REQUIRED YES
        CXX_EXTENSIONS NO)
    target_compile_definitions(${target} PRIVATE UNICODE _UNICODE WIN32_LEAN_AND_MEAN NOMINMAX
                               WINVER=0x0A00 _WIN32_WINNT=0x0A00)
    if(MINGW)
        target_compile_options(${target} PRIVATE "$<$<COMPILE_LANGUAGE:CXX>:-Wall;-Wextra;-Wpedantic>")
        target_link_options(${target} PRIVATE -municode -static $<$<CONFIG:Release>:-s>)
    endif()
endforeach()

include(CTest)
if(BUILD_TESTING)
    if(NOT MINGW)
        message(FATAL_ERROR "The isolated Windows tests currently require MinGW-w64; use BUILD_TESTING=OFF for other compilers")
    endif()
    add_subdirectory(tests)
endif()
