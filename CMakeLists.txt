cmake_minimum_required(VERSION 3.24)

project(MacDows
    VERSION 0.2.0
    DESCRIPTION "Independent Apple Silicon macOS compatibility research for Windows"
    LANGUAGES C CXX
)

include(FetchContent)

set(BUILD_EXAMPLES OFF CACHE BOOL "" FORCE)
set(BUILD_FUZZERS OFF CACHE BOOL "" FORCE)
set(INSTALL_PROJECT OFF CACHE BOOL "" FORCE)
set(BUILD_SHARED_LIBS OFF CACHE BOOL "" FORCE)

FetchContent_Declare(
    miniz
    GIT_REPOSITORY https://github.com/richgel999/miniz.git
    GIT_TAG 3.0.2
    GIT_SHALLOW TRUE
)
FetchContent_MakeAvailable(miniz)

add_executable(MacDows WIN32
    src/main.cpp
    src/ipsw/ipsw_inspector.cpp
)

target_include_directories(MacDows PRIVATE include)
target_compile_features(MacDows PRIVATE cxx_std_20)
target_compile_definitions(MacDows PRIVATE
    UNICODE
    _UNICODE
    WIN32_LEAN_AND_MEAN
    NOMINMAX
)

target_link_libraries(MacDows PRIVATE
    miniz
    ole32
    shell32
)

if(MSVC)
    target_compile_options(MacDows PRIVATE /W4 /permissive- /EHsc)
else()
    target_compile_options(MacDows PRIVATE -Wall -Wextra -Wpedantic)
endif()
