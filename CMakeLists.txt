cmake_minimum_required(VERSION 3.24)

project(MacDows
    VERSION 0.2.1
    DESCRIPTION "Independent Apple Silicon macOS compatibility research for Windows"
    LANGUAGES C CXX
)

include(FetchContent)
include(CTest)

# miniz 3.0.2 declares CMake 3.0; CMake 4 requires a newer policy baseline.
set(CMAKE_POLICY_VERSION_MINIMUM 3.5)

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

add_library(macdows_ipsw STATIC
    src/ipsw/ipsw_inspector.cpp
)
target_include_directories(macdows_ipsw PUBLIC include)
target_compile_features(macdows_ipsw PUBLIC cxx_std_20)
target_link_libraries(macdows_ipsw PUBLIC miniz)

add_library(macdows_cpu STATIC
    src/cpu/arm64_decoder.cpp
    src/cpu/arm64_executor.cpp
)
target_include_directories(macdows_cpu PUBLIC include)
target_compile_features(macdows_cpu PUBLIC cxx_std_20)

if(WIN32)
    add_executable(MacDows WIN32
        src/main.cpp
    )

    target_compile_features(MacDows PRIVATE cxx_std_20)
    target_compile_definitions(MacDows PRIVATE
        UNICODE
        _UNICODE
        WIN32_LEAN_AND_MEAN
        NOMINMAX
    )

    target_link_libraries(MacDows PRIVATE
        macdows_ipsw
        macdows_cpu
        ole32
        shell32
    )

    if(MSVC)
        target_compile_options(MacDows PRIVATE /W4 /permissive- /EHsc)
    else()
        target_compile_options(MacDows PRIVATE -Wall -Wextra -Wpedantic)
    endif()
else()
    message(STATUS "The native Win32 desktop shell is only built on Windows.")
endif()

if(BUILD_TESTING)
    add_executable(macdows_ipsw_tests
        tests/ipsw_inspector_tests.cpp
    )
    target_compile_features(macdows_ipsw_tests PRIVATE cxx_std_20)
    target_link_libraries(macdows_ipsw_tests PRIVATE macdows_ipsw macdows_cpu miniz)
    add_test(NAME macdows_ipsw_tests COMMAND macdows_ipsw_tests)
endif()
