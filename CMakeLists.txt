cmake_minimum_required(VERSION 3.22)

if(NOT CMAKE_BUILD_TYPE AND NOT CMAKE_CONFIGURATION_TYPES)
    set(CMAKE_BUILD_TYPE Release CACHE STRING "" FORCE)
endif()
set(CMAKE_OSX_ARCHITECTURES "arm64" CACHE STRING "Apple Silicon only")
set(CMAKE_OSX_DEPLOYMENT_TARGET "12.0" CACHE STRING "")

project(MarkDSP VERSION 0.2.0 LANGUAGES C CXX)
set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

option(MARKDSP_APP "Build the app" ON)
option(MARKDSP_PLUGINS "Also build AU and VST3 plugins from the same processor" OFF)

add_library(markdsp_engine STATIC engine/Params.cpp engine/Amp.cpp engine/Cab.cpp engine/Engine.cpp)
target_include_directories(markdsp_engine SYSTEM PUBLIC engine)
target_compile_options(markdsp_engine PRIVATE -O3 -Wall -Wextra)
set_target_properties(markdsp_engine PROPERTIES POSITION_INDEPENDENT_CODE ON)

enable_testing()
add_executable(engine_tests tests/engine_tests.cpp)
target_link_libraries(engine_tests PRIVATE markdsp_engine)
foreach(part oversampler tonestack tuner levels character aliasing cabs wahbass switching abuse speed)
    add_test(NAME ${part} COMMAND engine_tests ${part})
endforeach()

if(MARKDSP_APP)
    include(FetchContent)
    FetchContent_Declare(JUCE
        GIT_REPOSITORY https://github.com/juce-framework/JUCE.git
        GIT_TAG 9.0.7
        GIT_SHALLOW ON)
    FetchContent_MakeAvailable(JUCE)
    add_subdirectory(app)
endif()
