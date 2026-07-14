cmake_minimum_required(VERSION 3.16)
project(ApolloBridge VERSION 1.0.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

# --- Dependencies ---
# VST3 SDK
set(VST3_SDK_PATH "${CMAKE_CURRENT_SOURCE_DIR}/vst3sdk")
if(NOT EXISTS "${VST3_SDK_PATH}/CMakeLists.txt")
    message(FATAL_ERROR "VST3 SDK not found at ${VST3_SDK_PATH}. Run: git clone --recursive https://github.com/steinbergmedia/vst3sdk.git")
endif()

# PreSonus Extensions
set(PRESONUS_PATH "${CMAKE_CURRENT_SOURCE_DIR}/presonus-extensions")
if(NOT EXISTS "${PRESONUS_PATH}")
    message(FATAL_ERROR "PreSonus Extensions not found at ${PRESONUS_PATH}. Copy from the presonus-plugin-extensions repo.")
endif()

# --- Include VST3 SDK build ---
add_subdirectory("${VST3_SDK_PATH}" "${CMAKE_BINARY_DIR}/vst3sdk" EXCLUDE_FROM_ALL)

# Filter to only what we need
set(VST3_SDK_LIBS
    sdk
    pluginterfaces
    sdk_common
    base
)

# --- Plugin source ---
set(SOURCES
    source/processor.cpp
    source/controller.cpp
    source/factory.cpp
    source/tcp_server.cpp
)

set(HEADERS
    source/processor.h
    source/controller.h
    source/tcp_server.h
    source/ids.h
)

# --- Plugin target ---
add_library(ApolloBridge MODULE "${SOURCES}" "${HEADERS}")

target_include_directories(ApolloBridge PRIVATE
    "${CMAKE_CURRENT_SOURCE_DIR}/source"
    "${PRESONUS_PATH}"
)

target_link_libraries(ApolloBridge PRIVATE ${VST3_SDK_LIBS})

if(WIN32)
    target_link_libraries(ApolloBridge PRIVATE ws2_32)
endif()

# VST3 output specifics
set_target_properties(ApolloBridge PROPERTIES
    LIBRARY_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/VST3/ApolloBridge.vst3/Contents/x86_64-win"
    SUFFIX ".vst3"
)

# Windows-specific
if(MSVC)
    target_compile_options(ApolloBridge PRIVATE /W4)
    if(NOT MSVC_IDE)
        # NMake / command-line build
        set_target_properties(ApolloBridge PROPERTIES
            LIBRARY_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/VST3/ApolloBridge.vst3/Contents/x86_64-win"
            SUFFIX ".vst3"
        )
    endif()
endif()
