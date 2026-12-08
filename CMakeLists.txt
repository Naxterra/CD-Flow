cmake_minimum_required(VERSION 3.24)
cmake_policy(SET CMP0091 NEW)
project(NaxFlow LANGUAGES CXX ASM_MASM)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")

if(NOT MSVC)
    message(FATAL_ERROR "NaxFlow targets Windows x64 with MSVC.")
endif()

add_compile_options(
    $<$<COMPILE_LANGUAGE:CXX>:/W4>
    $<$<COMPILE_LANGUAGE:CXX>:/utf-8>
    $<$<COMPILE_LANGUAGE:CXX>:/permissive->
    $<$<COMPILE_LANGUAGE:CXX>:/EHsc>
)
add_compile_definitions(WIN32_LEAN_AND_MEAN NOMINMAX UNICODE _UNICODE)

# Lightweight System32 winmm.dll proxy + ASI loader
add_library(winmm SHARED
    src/loader/winmm_proxy.cpp
    src/loader/winmm_stubs.asm
    src/loader/winmm.def
)
target_link_options(winmm PRIVATE $<$<CONFIG:Release>:/DEBUG:NONE /OPT:REF /OPT:ICF>)

# Pure logic library shared between NaxFlow.asi and native unit tests
add_library(nax_flow_core STATIC
    src/common/aob_scanner.cpp
    src/common/logger.cpp
    src/common/ui_sound.cpp
    src/flow/flow_config.cpp
    src/flow/flow_model.cpp
    src/flow/flow_paz_art.cpp
)
target_link_libraries(nax_flow_core PUBLIC ole32 windowscodecs)
target_include_directories(nax_flow_core PUBLIC src/flow src/common)

# Standalone ASI plugin: NaxFlow.asi (zero-patch startup, transition, and dialogue accelerator)
add_library(NaxFlow SHARED
    src/flow/flow_game_api.cpp
    src/flow/flow_overlay.cpp
    src/flow/flow_dllmain.cpp
)
target_link_libraries(NaxFlow PRIVATE nax_flow_core user32 gdi32)
target_include_directories(NaxFlow PRIVATE src/flow src/common)
set_target_properties(NaxFlow PROPERTIES
    OUTPUT_NAME "NaxFlow"
    SUFFIX ".asi"
)
target_link_options(NaxFlow PRIVATE $<$<CONFIG:Release>:/DEBUG:NONE /OPT:REF /OPT:ICF>)

# Native C++ unit test executable (Nax-Flow)
add_executable(nax_flow_tests
    tests/test_flow.cpp
)
target_link_libraries(nax_flow_tests PRIVATE nax_flow_core)
target_include_directories(nax_flow_tests PRIVATE src/flow src/common)

# Zero-patch System32 mfplat.dll proxy for Nax-Flow startup cinematic skipping
add_library(mfplat SHARED
    src/flow_mfplat/mfplat_proxy.cpp
    src/flow_mfplat/mfplat_stubs.asm
    src/flow_mfplat/mfplat.def
)
target_link_libraries(mfplat PRIVATE ole32)
target_link_options(mfplat PRIVATE $<$<CONFIG:Release>:/DEBUG:NONE /OPT:REF /OPT:ICF>)
